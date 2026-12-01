"""Exporta los sonidos de fabrica del E-mu SP-12 desde sus seis EPROM a WAV.

Formato (documentado por R-Massive, verificado por checksum):
  PCM lineal sin signo de 12 bits a 27.500 Hz. Cada byte MS aporta 8 bits altos y
  un byte LS aporta los 4 bits bajos de dos muestras: nibble bajo para la primera
  y nibble alto para la segunda (ratio MS:LS 2:1). Silencio = 0x800.

La tabla de metadatos esta al final de MS2 (19 entradas) y MS4 (5 entradas):
  ff fd 00 00 | 6 bytes | 8 bytes de nombre invertido | 1 byte de indice
De los 6 bytes, los dos del medio (big-endian) son el inicio de la muestra dentro
del espacio de 64K del par MS/LS. Ese inicio coincide con los limites naturales
de las regiones de audio; los extremos se deducen del siguiente inicio.
"""
import csv
import re
import sys
import wave
import zipfile
from pathlib import Path

import numpy as np

ROM_ZIP = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\E-mu SP12 Factory Sound ROMs.zip")
OUT_DIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\sp12_exports")
RATE = 27500
CHECKSUMS = {
    "SP12MS1": 0xE918, "SP12MS2": 0xE4F6,
    "SP12MS3": 0x91FD, "SP12MS4": 0x0850,
    "SP12LS12": 0xD48C, "SP12LS34": 0xCCC7,
}
PAIRS = (
    ("SP12MS1", "SP12MS2", "SP12LS12"),
    ("SP12MS3", "SP12MS4", "SP12LS34"),
)


def load_roms():
    with zipfile.ZipFile(ROM_ZIP) as z:
        roms = {Path(n).stem: np.frombuffer(z.read(n), dtype=np.uint8) for n in z.namelist()}
    for name, expected in CHECKSUMS.items():
        got = int(roms[name].astype(np.uint32).sum() & 0xFFFF)
        if got != expected:
            raise ValueError(f"checksum de {name}: {got:04X} != {expected:04X}")
    return roms


def decode_pair(ms1, ms2, ls):
    ms = np.concatenate([ms1, ms2]).astype(np.uint16)
    ls = ls[:len(ms) // 2]
    nib = np.empty(len(ms), dtype=np.uint16)
    nib[0::2] = ls & 0x0F
    nib[1::2] = (ls >> 4) & 0x0F
    return ((ms << 4) | nib).astype(np.int32) - 2048


def parse_metadata(blob):
    out = []
    for match in re.finditer(rb"\xff\xfd\x00\x00.{15}", blob, re.S):
        rec = match.group(0)
        name = rec[17:9:-1].decode("latin1")
        name = "".join(ch if 32 <= ord(ch) < 127 else "" for ch in name).strip()
        out.append({
            "idx": rec[18],
            "name": name,
            "start": int.from_bytes(rec[6:8], "big"),
            "pitch_hi": rec[8],
            "pitch_lo": rec[9],
            "raw": rec[:10].hex(),
        })
    return sorted(out, key=lambda r: r["idx"])


def natural_end(samples, start, limit):
    x = np.abs(samples[start:limit])
    window = 256
    env = np.sqrt(np.convolve(x * x, np.ones(window) / window, "valid"))
    threshold = max(8.0, 0.01 * float(np.max(env)))
    loud = np.flatnonzero(env >= threshold)
    return min(limit, start + int(loud[-1]) + window) if len(loud) else start


def write_wav(path, samples):
    pcm = np.clip(samples.astype(np.int32) * 16, -32768, 32767).astype("<i2")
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


def main():
    roms = load_roms()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    mapping = []
    regions_count = 0
    for ms1_name, ms2_name, ls_name in PAIRS:
        samples = decode_pair(roms[ms1_name], roms[ms2_name], roms[ls_name])
        records = parse_metadata(roms[ms2_name])
        starts = sorted({r["start"] for r in records}) + [len(samples)]
        regions_count += len(starts) - 1
        print(f"== {ms2_name}: {len(records)} instrumentos, {len(starts) - 1} regiones")
        for start, limit in zip(starts, starts[1:]):
            group = [r for r in records if r["start"] == start]
            end = natural_end(samples, start, limit)
            safe = re.sub(r"[^A-Za-z0-9_-]+", "_", group[0]["name"]).strip("_") or f"region_{start}"
            file_name = f"{ms2_name[-3:]}_{start:05d}_{safe}.wav"
            write_wav(OUT_DIR / file_name, samples[start:end])
            centroid, dominant = describe(samples[start:end])
            print(f"  {start:5d}..{end:5d} {len(samples[start:end])/RATE:5.3f}s "
                  f"cent={centroid:5.0f} dom={dominant:5.0f}  {file_name}")
            for r in group:
                mapping.append({
                    "index": r["idx"], "name": r["name"], "rom": ms2_name,
                    "region_wav": file_name, "start": start, "end": end,
                    "pitch_hi": r["pitch_hi"], "pitch_lo": r["pitch_lo"], "metadata": r["raw"],
                })
    with (OUT_DIR / "sp12_rom_map.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(mapping[0]))
        writer.writeheader()
        writer.writerows(sorted(mapping, key=lambda r: r["index"]))
    print(f"\n{len(mapping)} instrumentos mapeados en {regions_count} WAV de region en {OUT_DIR}")
    print("Las variantes de una misma familia comparten region ROM; el exportador no remuestrea")
    print("porque la escala de la palabra de pitch no esta verificada.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
