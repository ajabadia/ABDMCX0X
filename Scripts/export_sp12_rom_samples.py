"""Exporta los sonidos de fabrica del E-mu SP-12 desde sus seis EPROM a WAV.

Formato verificado con el paquete original "E-mu SP12 Sound ROM Tools v0.1":
  PCM lineal con signo de 12 bits a 27.500 Hz. Cada byte MS aporta los 8 bits
  altos y un byte LS los 4 bajos de dos muestras (nibble bajo para la primera,
  alto para la segunda; ratio MS:LS 2:1). Silencio = 0x800.

Tabla de metadatos al final de MS2 (19 entradas) y MS4 (5 entradas), 19 bytes
por entrada:
  0..3   ff fd 00 00   cabecera
  4..5   0xFFFF - longitud de la muestra (big-endian)
  6..7   inicio dentro del espacio de 64K del par MS/LS (big-endian)
  8      pitch: 0x80 = unisonio, 8 unidades = 1 semitono (ver patrones abajo)
  9      canal de salida (el encoder original parchea este byte en 0x7FBB/0x7FCE)
  10..17 nombre en orden inverso
  18     indice de instrumento (0..23)

La escala de pitch sale del propio encoder original: parchea 0x80 como
"unison" y 0x78 como "minor 2nd down" en los claps, es decir 8 unidades por
semitono. Los registros de fabrica confirman pasos enteros (Tom 1..4:
+12/+9/+5/+2; HiHat 1..3: -16/-9/0; E Tom 1..4: +7/+4/+1/-4).

Las longitudes calculadas coinciden con la tabla de 11 sonidos unicos de las
instrucciones originales. La unica excepcion es el snare acustico: la ROM de
fabrica guarda 7004 muestras y el encoder parchea la entrada a 7930 porque
"custom ROMs ... acoustic snare sample can be 0.035 seconds longer".
"""
import csv
import math
import re
import sys
import wave
import zipfile
from pathlib import Path

import numpy as np

ROM_ZIP = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\E-mu SP12 Factory Sound ROMs.zip")
OUT_DIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\sp12_exports")
RATE = 27500
UNISON = 0x80
UNITS_PER_SEMITONE = 8
# Longitud publicada en las instrucciones del tools v0.1 para los 11 sonidos unicos.
TOOL_LENGTHS = {
    "e_snare": 10757, "rimshot": 3333, "cowbell": 3333, "tom": 15343,
    "kick": 3918, "e_tom": 10495, "hihats": 13736, "clap": 4092,
    "ride": 24838, "snare": 7930, "crash": 32257,
}
# El snare de fabrica usa la longitud sin parchear de la ROM.
FACTORY_SNARE_LENGTH = 7004
CHECKSUMS = {
    "SP12MS1": 0xE918, "SP12MS2": 0xE4F6,
    "SP12MS3": 0x91FD, "SP12MS4": 0x0850,
    "SP12LS12": 0xD48C, "SP12LS34": 0xCCC7,
}
PAIRS = (
    ("SP12MS1", "SP12MS2", "SP12LS12"),
    ("SP12MS3", "SP12MS4", "SP12LS34"),
)
# region -> (familia, inicio, longitud de la ROM)
REGIONS = {
    ("SP12MS2", 0): ("e_snare", 0, 10757),
    ("SP12MS2", 10757): ("rimshot", 10757, 3333),
    ("SP12MS2", 14090): ("cowbell", 14090, 3333),
    ("SP12MS2", 17423): ("tom", 17423, 15343),
    ("SP12MS2", 32768): ("kick", 32768, 3918),
    ("SP12MS2", 36686): ("e_tom", 36686, 10495),
    ("SP12MS2", 47188): ("hihats", 47188, 13736),
    ("SP12MS2", 60924): ("clap", 60924, 4092),
    ("SP12MS4", 0): ("ride", 0, 24838),
    ("SP12MS4", 24838): ("snare", 24838, FACTORY_SNARE_LENGTH),
    ("SP12MS4", 32768): ("crash", 32768, 32257),
}


def load_roms():
    with zipfile.ZipFile(ROM_ZIP) as z:
        roms = {Path(n).stem: np.frombuffer(z.read(n), dtype=np.uint8) for n in z.namelist()}
    for name, expected in CHECKSUMS.items():
        got = int(roms[name].astype(np.uint32).sum() & 0xFFFF)
        if got != expected:
            raise ValueError(f"checksum de {name}: {got:04X} != {expected:04X}")
    return roms


def decode_pair(ms1, ms2, ls):
    ms = np.concatenate([ms1, ms2]).astype(np.int32)
    low = ls[:len(ms) // 2]
    nib = np.empty(len(ms), dtype=np.int32)
    nib[0::2] = low & 0x0F
    nib[1::2] = (low >> 4) & 0x0F
    return ((ms << 4) | nib) - 2048


def parse_metadata(blob):
    out = []
    for match in re.finditer(rb"\xff\xfd\x00\x00.{15}", blob, re.S):
        rec = match.group(0)
        name = rec[10:18][::-1].decode("latin1")
        name = "".join(ch if 32 <= ord(ch) < 127 else "" for ch in name).strip()
        start = int.from_bytes(rec[6:8], "big")
        length = 0xFFFF - int.from_bytes(rec[4:6], "big")
        pitch = rec[8]
        semis = (pitch - UNISON) / UNITS_PER_SEMITONE
        out.append({
            "idx": rec[18], "name": name, "start": start, "length": length,
            "pitch": pitch, "semitones": semis, "ratio": 2.0 ** (semis / 12.0),
            "out_ch": rec[9], "metadata": rec.hex(),
        })
    return sorted(out, key=lambda r: r["idx"])


def lanczos(d, lobes):
    if abs(d) >= lobes:
        return 0.0
    if abs(d) < 1e-9:
        return 1.0
    x = math.pi * d
    return (math.sin(x) / x) * (math.sin(x / lobes) / (x / lobes))


def resample(samples, ratio, lobes=8):
    """Remuestrea a la nueva altura; la duracion escala con 1/ratio, igual que el SP12."""
    if abs(ratio - 1.0) < 1e-9:
        return samples.copy()
    out_len = int(math.ceil(len(samples) / ratio))
    out = np.empty(out_len, dtype=np.float64)
    for first in range(0, out_len, 4096):
        pos = np.arange(first, min(first + 4096, out_len), dtype=np.float64) * ratio
        base = np.floor(pos).astype(np.int64)
        frac = pos - base
        acc = np.zeros(len(pos), dtype=np.float64)
        for k in range(-lobes + 1, lobes + 1):
            weight = np.array([lanczos(f - k, lobes) for f in frac])
            idx = base + k
            valid = (idx >= 0) & (idx < len(samples))
            acc += np.where(valid, samples[np.clip(idx, 0, len(samples) - 1)] * weight, 0.0)
        out[first:first + len(pos)] = acc
    return out


def write_wav(path, samples):
    pcm = np.clip(np.rint(samples).astype(np.int32), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())


def describe(samples):
    n = min(4096, len(samples))
    x = samples[:n].astype(np.float64)
    if n < 256 or np.max(np.abs(x)) < 20:
        return 0.0, 0.0
    spec = np.abs(np.fft.rfft(x * np.hanning(n)))
    freqs = np.fft.rfftfreq(n, 1 / RATE)
    band = (freqs >= 30) & (freqs <= 12000)
    centroid = float(np.sum(freqs[band] * spec[band]) / (np.sum(spec[band]) + 1e-9))
    dominant = float(freqs[band][np.argmax(spec[band])])
    return centroid, dominant


def clean_output():
    for pattern in ("MS2_*.wav", "MS4_*.wav", "REGION_*.wav", "SP12_*.wav", "sp12_rom_map.csv"):
        for path in OUT_DIR.glob(pattern):
            path.unlink()


def main():
    roms = load_roms()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    clean_output()
    mapping = []
    regions_exported = 0

    for ms1_name, ms2_name, ls_name in PAIRS:
        samples = decode_pair(roms[ms1_name], roms[ms2_name], roms[ls_name])
        records = parse_metadata(roms[ms2_name])
        print(f"== {ms2_name}: {len(records)} instrumentos")
        for record in records:
            key = (ms2_name, record["start"])
            if key not in REGIONS:
                raise ValueError(f"region desconocida: {key}")
            family, start, rom_length = REGIONS[key]
            if record["length"] != rom_length:
                raise ValueError(f"longitud incoherente para {record['name']}: "
                                 f"{record['length']} != {rom_length}")
            expected = FACTORY_SNARE_LENGTH if family == "snare" else TOOL_LENGTHS[family]
            if expected != rom_length:
                raise ValueError(f"longitud de fabrica incorrecta para {family}")
            record["family"] = family
            record["rom"] = ms2_name
            mapping.append(record)

        exported = set()
        for family in sorted({r["family"] for r in records}):
            rec = next(r for r in records if r["family"] == family)
            region_wav = f"REGION_{ms2_name[-3:]}_{rec['start']:05d}_{family}.wav"
            raw = samples[rec["start"]:rec["start"] + rec["length"]]
            write_wav(OUT_DIR / region_wav, raw)
            centroid, dominant = describe(raw)
            print(f"  region {family:8s} {rec['length']:5d} muestras "
                  f"cent={centroid:5.0f} dom={dominant:5.0f} -> {region_wav}")
            exported.add(family)
            regions_exported += 1

        for record in records:
            family = record["family"]
            region_wav = f"REGION_{ms2_name[-3:]}_{record['start']:05d}_{family}.wav"
            path = OUT_DIR / f"SP12_{record['idx']:02d}_{family}_{record['name'].replace(' ', '')}.wav"
            raw = samples[record["start"]:record["start"] + record["length"]]
            pitched = resample(raw, record["ratio"])
            write_wav(path, pitched)
            record["region_wav"] = region_wav
            record["instrument_wav"] = path.name
            centroid, dominant = describe(pitched)
            print(f"    {record['idx']:2d} {record['name']:10s} pitch=0x{record['pitch']:02X} "
                  f"semis={record['semitones']:+5.2f} ratio={record['ratio']:.4f} "
                  f"cent={centroid:5.0f} dom={dominant:5.0f} -> {path.name}")

    fields = ["idx", "name", "rom", "family", "region_wav", "instrument_wav", "start",
              "length", "pitch", "semitones", "ratio", "out_ch", "metadata"]
    with (OUT_DIR / "sp12_rom_map.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(sorted(mapping, key=lambda r: r["idx"]))

    print(f"\n{regions_exported} regiones y {len(mapping)} instrumentos exportados en {OUT_DIR}")
    print("0x80 = unisonio; 8 unidades = 1 semitono; ratio = 2^(semitones/12)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
