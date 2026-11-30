#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Extrae las 100 formas de onda PCM del Roland D-50 y construye
`Roland_D50.abdbank` (ZIP sin comprimir) + entrada en `index.json`.

===============================================================================
QUE ROMS SE USAN Y POR QUE
===============================================================================
Fuente unica de audio:
  D:\\desarrollos\\ABDSynths\\_RESOURCES\\roland\\mc jv xv\\Roland D50 PCM ROMs.zip
    Roland-D50-PCM-ROM-A-IC30.bin  (TC532000P-7469, 128K palabras)
    Roland-D50-PCM-ROM-B-IC29.bin  (TC532000P-7470, 128K palabras)

Los volcados locales son de 512 KB pero contienen dos copias identicas de
256 KB; se pliegan (fold) antes de validar por CRC32:
  A = 1461C0FB   B = E50599BF   A+B = E2AED2D9

El esquema de decodificacion es el del hardware LA del D-50: palabras de
16 bits big-endian con los bits permutados por el cableado de la placa y un
modulo logaritmico de 15 bits mas signo. Se reimplementa aqui con stdlib
python puro; no se invoca ningun conversor externo en tiempo de ejecucion.

La tabla de 100 regiones (congelada mas abajo) procede de la tabla de nombres
del EPROM IC22 y de las tablas de atributos 0xFF00/0xFF80 del firmware:
  - PCM 1..47   : ataques one-shot
  - PCM 48..76  : ciclos de sostenido (loops primarios del ROM)
  - PCM 77..100 : loops compuestos que el firmware construye a partir de los
                  mismos datos de ciclo; se exportan como WAV lógicos
                  independientes para no perder ninguna de las 100 entradas
                  del instrumento.

No se usan imagenes sinteticas (p. ej. `synth_ic3.bin`): solo ROMs reales
identificadas por CRC.

NOTA SOBRE LOS 64 PATCHES DE PN-D50-00
--------------------------------------
Este generador NO construye parches LA de 4 particiones: exporta unicamente
las 100 ondas PCM reales de las ROMs.  Los 64 parches de PN-D50-00 (incluido
Fantasia) se entregan como blobs SysEx autoritativos de 448 bytes en
`WebUI/public/banks/d50/PND50-00.syx`, generados por
`build_d50_full_sysex_catalog.py` y decodificados por el motor LA50.  No hay
una plantilla fija de PCM +12/-12 st: cualquier reconstruccion de parches que
no use esos blobs debe considerarse PROVISIONAL.

Uso:
  python extract_and_build_d50_bank.py [--archive ZIP] [--bank ABDBANK]
                                       [--index INDEX] [--dry-run]
"""

from __future__ import annotations

import io
import json
import math
import os
import struct
import sys
import wave
import zipfile
import zlib
from pathlib import Path

# ---------------------------------------------------------------------------
# Rutas y constantes
# ---------------------------------------------------------------------------
PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BANK = PROJECT_ROOT / "WebUI" / "public" / "banks" / "Roland_D50.abdbank"
DEFAULT_INDEX = PROJECT_ROOT / "WebUI" / "public" / "banks" / "index.json"
DEFAULT_ARCHIVE = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\Roland D50 PCM ROMs.zip"
)

# EPROM del programa: solo se usan (si estan disponibles) para verificar los
# nombres; el audio y la tabla congelada no dependen de ellos.
PROM_SOURCES = (
    (Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\Roland D50 (1.06).zip"),
     "D50-v1.06.bin"),
    (Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\Roland_D50_EPROM (v.2.10).zip"),
     "D50 - v.2.10 - IC22 - 27C512.bin"),
)

SAMPLE_RATE = 32000
PCM_A_CRC = 0x1461C0FB
PCM_B_CRC = 0xE50599BF
PCM_COMBINED_CRC = 0xE2AED2D9

BANK_NAME = "Roland_D50"
AUTHOR = "Roland / ABDSynths"
INDEX_ENTRY = {
    "id": "roland_d50",
    "name": "Roland D-50 Linear Synthesizer",
    "filename": DEFAULT_BANK.name,
    "author": "Roland / ABDSynths",
    "description": (
        "Las 100 muestras PCM clásicas de ataque y sostenido del mítico "
        "sintetizador Roland D-50 (1987)"
    ),
}

# ---------------------------------------------------------------------------
# Tabla congelada de las 100 regiones PCM (palabras, `end` exclusivo)
# ---------------------------------------------------------------------------
SAMPLES = (
    # pcm, name, start, end, looped
    (  1, "Marmba",      0,   4096, False),
    (  2, "Vibes",    4096,   8192, False),
    (  3, "Xylo1",    8192,  12288, False),
    (  4, "Xylo2",   12288,  16384, False),
    (  5, "Log_Bs",  16384,  24576, False),
    (  6, "Hammer",  24576,  26624, False),
    (  7, "JpnDrm",  26624,  28672, False),
    (  8, "Kalmba",  28672,  30720, False),
    (  9, "Pluck",   30720,  32768, False),
    ( 10, "Chink",   32768,  34816, False),
    ( 11, "Agogo",   34816,  36864, False),
    ( 12, "3angle",  36864,  40960, False),
    ( 13, "Bells",   40960,  45056, False),
    ( 14, "Nails",   45056,  47104, False),
    ( 15, "Pick",    47104,  49152, False),
    ( 16, "Lpiano",  49152,  57344, False),
    ( 17, "Mpiano",  57344,  65536, False),
    ( 18, "Hpiano",  65536,  73728, False),
    ( 19, "Harpsi",  73728,  81920, False),
    ( 20, "Harp",    81920,  86016, False),
    ( 21, "OrgPrc",  86016,  90112, False),
    ( 22, "Steel",   90112,  94208, False),
    ( 23, "Nylon",   94208,  98304, False),
    ( 24, "Eguit1",  98304, 102400, False),
    ( 25, "Eguit2", 102400, 106496, False),
    ( 26, "Dirt",   106496, 110592, False),
    ( 27, "P_Bass", 110592, 114688, False),
    ( 28, "Pop",    114688, 118784, False),
    ( 29, "Thump",  118784, 122880, False),
    ( 30, "Uprite", 122880, 126976, False),
    ( 31, "Clarnt", 126976, 131072, False),
    ( 32, "Breath", 131072, 135168, False),
    ( 33, "Steam",  135168, 139264, False),
    ( 34, "FluteH", 139264, 143360, False),
    ( 35, "FluteL", 143360, 147456, False),
    ( 36, "Guiro",  147456, 149504, False),
    ( 37, "IndFlt", 149504, 151552, False),
    ( 38, "Harmo",  151552, 155648, False),
    ( 39, "Lips1",  155648, 157696, False),
    ( 40, "Lips2",  157696, 159744, False),
    ( 41, "Trumpt", 159744, 163840, False),
    ( 42, "Bones",  163840, 167936, False),
    ( 43, "Contra", 167936, 172032, False),
    ( 44, "Cello",  172032, 176128, False),
    ( 45, "VioBow", 176128, 180224, False),
    ( 46, "Violns", 180224, 184320, False),
    ( 47, "Pizz",   184320, 188416, False),
    ( 48, "Drawbr", 188416, 188928, True),
    ( 49, "Horgan", 190464, 190592, True),
    ( 50, "Lorgan", 192512, 192768, True),
    ( 51, "EP_lp1", 194560, 194816, True),
    ( 52, "EP_lp2", 196608, 196864, True),
    ( 53, "CLAVlp", 198656, 199168, True),
    ( 54, "HC_lp",  200704, 201216, True),
    ( 55, "EB_lp1", 202752, 203264, True),
    ( 56, "AB_lp",  204800, 205056, True),
    ( 57, "EB_lp2", 206848, 207360, True),
    ( 58, "EB_lp3", 208896, 209408, True),
    ( 59, "EG_lp",  210944, 211200, True),
    ( 60, "CELLlp", 212992, 213504, True),
    ( 61, "VIOLlp", 215040, 215168, True),
    ( 62, "Reedlp", 217088, 217600, True),
    ( 63, "SAXlp1", 219136, 219392, True),
    ( 64, "SAXlp2", 221184, 221440, True),
    ( 65, "Aah_lp", 223232, 223360, True),
    ( 66, "Ooh_lp", 225280, 226304, True),
    ( 67, "Manlp1", 227328, 227584, True),
    ( 68, "Spect1", 229376, 231424, True),
    ( 69, "Spect2", 231424, 233472, True),
    ( 70, "Spect3", 233472, 235520, True),
    ( 71, "Spect4", 235520, 237568, True),
    ( 72, "Spect5", 237568, 239616, True),
    ( 73, "Spect6", 239616, 241664, True),
    ( 74, "Spect7", 241664, 243712, True),
    ( 75, "Manlp2", 243712, 243968, True),
    ( 76, "Noise",  245760, 262144, True),
    ( 77, "Loop01", 200704, 204800, True),
    ( 78, "Loop02", 208896, 212992, True),
    ( 79, "Loop03", 212992, 217088, True),
    ( 80, "Loop04", 217088, 221184, True),
    ( 81, "Loop05", 225280, 229376, True),
    ( 82, "Loop06", 241664, 245760, True),
    ( 83, "Loop07", 212992, 229376, True),
    ( 84, "Loop08", 229376, 245760, True),
    ( 85, "Loop09",  49152,  65536, True),
    ( 86, "Loop10",  32768,  49152, True),
    ( 87, "Loop11", 131072, 139264, True),
    ( 88, "Loop12", 139264, 147456, True),
    ( 89, "Loop13", 147456, 151552, True),
    ( 90, "Loop14", 131072, 147456, True),
    ( 91, "Loop15", 155648, 163840, True),
    ( 92, "Loop16", 180224, 196608, True),
    ( 93, "Loop17", 188416, 196608, True),
    ( 94, "Loop18", 114688, 122880, True),
    ( 95, "Loop19",   4096,  36864, True),
    ( 96, "Loop20", 163840, 196608, True),
    ( 97, "Loop21", 196608, 229376, True),
    ( 98, "Loop22",  65536, 131072, True),
    ( 99, "Loop23", 131072, 196608, True),
    (100, "Loop24", 196608, 262144, True),
)


# ---------------------------------------------------------------------------
# Decodificacion de las ROMs
# ---------------------------------------------------------------------------
def fold_dump(data):
    """Pliega un volcado duplicado (dos mitades identicas) a una sola copia."""
    while len(data) >= 2 and len(data) % 2 == 0:
        half = len(data) // 2
        if data[:half] != data[half:]:
            break
        data = data[:half]
    return data


def reorder_bits(raw):
    """Permutacion de bits del bus de las ROM de muestra del D-50."""
    out = raw & 0x8000
    out |= (raw << 8) & 0x4000
    out |= (raw >> 1) & 0x3F80
    out |= (raw << 1) & 0x007E
    out |= (raw >> 7) & 0x0001
    return out


def build_decode_lut():
    lut = [0.0] * 65536
    for raw in range(65536):
        ordered = reorder_bits(raw)
        magnitude = ordered & 0x7FFF
        amplitude = math.pow(2.0, (magnitude - 32767.0) / 2048.0)
        lut[raw] = -amplitude if ordered & 0x8000 else amplitude
    return lut


_DECODE_LUT = None


def decode_pcm(data):
    """Convierte bytes big-endian de la ROM a muestras float en [-1, 1]."""
    global _DECODE_LUT
    if _DECODE_LUT is None:
        _DECODE_LUT = build_decode_lut()
    lut = _DECODE_LUT
    return [lut[data[i] << 8 | data[i + 1]] for i in range(0, len(data) - 1, 2)]


def load_pcm_space(archive):
    """Lee el ZIP, identifica los chips por CRC y devuelve A+B (524288 bytes)."""
    if not archive.exists():
        raise FileNotFoundError(f"No existe el archivo de ROMs: {archive}")

    with zipfile.ZipFile(str(archive)) as z:
        members = [n for n in z.namelist() if n.lower().endswith(".bin")]
        blobs = [(n, z.read(n)) for n in members]

    if not blobs:
        raise ValueError(f"No hay imagenes .bin en {archive}")

    candidates = []
    for name, blob in blobs:
        for data in dict.fromkeys((blob, fold_dump(blob))):
            candidates.append((name, data, zlib.crc32(data) & 0xFFFFFFFF))

    def find(crc):
        return next((data for _name, data, c in candidates if c == crc), None)

    a = find(PCM_A_CRC)
    b = find(PCM_B_CRC)
    combined = find(PCM_COMBINED_CRC)

    if a is None or b is None:
        if combined is None:
            found = ", ".join(f"{n}={c:08X}" for n, _d, c in candidates)
            raise ValueError(f"ROMs PCM del D-50 no identificadas: {found}")
        half = len(combined) // 2
        a, b = combined[:half], combined[half:]

    for label, data, crc in (("A (IC30)", a, PCM_A_CRC), ("B (IC29)", b, PCM_B_CRC)):
        actual = zlib.crc32(data) & 0xFFFFFFFF
        if actual != crc:
            raise ValueError(f"CRC incorrecto en ROM {label}: {actual:08X} != {crc:08X}")

    pcm = a + b
    actual = zlib.crc32(pcm) & 0xFFFFFFFF
    if actual != PCM_COMBINED_CRC:
        raise ValueError(f"CRC incorrecto en PCM combinado: {actual:08X}")

    print(f"ROMs: {archive}")
    print(f"  PCM A (IC30): {len(a):,} bytes  CRC {PCM_A_CRC:08X}")
    print(f"  PCM B (IC29): {len(b):,} bytes  CRC {PCM_B_CRC:08X}")
    return pcm


def check_prom_names():
    """Verifica opcionalmente los nombres contra un EPROM del programa."""
    frozen = [name for _pcm, name, _s, _e, _l in SAMPLES]
    for path, member in PROM_SOURCES:
        if not path.exists():
            continue
        try:
            with zipfile.ZipFile(str(path)) as z:
                if member not in z.namelist():
                    continue
                prom = z.read(member)
        except (OSError, zipfile.BadZipFile):
            continue
        off = prom.find(b"Marmba")
        if off < 0:
            continue
        names = [prom[off + 6 * i:off + 6 * i + 6].decode("ascii").strip()
                 for i in range(100)]
        if names == frozen:
            print(f"  EPROM {path.name}: 100 nombres confirmados")
            return True
        print(f"  AVISO: los nombres de {path.name} no coinciden con la tabla",
              file=sys.stderr)
    print("  EPROM del programa no disponible; se usan los nombres de la tabla")
    return False


# ---------------------------------------------------------------------------
# Construccion del banco
# ---------------------------------------------------------------------------
def wav_bytes(samples):
    """WAV mono PCM16 little-endian a 32000 Hz."""
    values = [max(-32768, min(32767, int(v * 32767))) for v in samples]
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        frames = bytearray()
        for i in range(0, len(values), 4096):
            chunk = values[i:i + 4096]
            frames += struct.pack(f"<{len(chunk)}h", *chunk)
        wf.writeframes(bytes(frames))
    return buf.getvalue()


INTERNAL_KEYS = ("pcm", "program")


def compact(obj):
    """Un objeto por linea, sin campos internos, como espera el loader."""
    if isinstance(obj, dict):
        obj = {k: v for k, v in obj.items() if k not in INTERNAL_KEYS}
    return json.dumps(obj, ensure_ascii=True)


def manifest_text(waves, tones):
    def array(items):
        if not items:
            return "[]"
        return "[\n    " + ",\n    ".join(compact(o) for o in items) + "\n  ]"

    return (
        "{\n"
        '  "schemaVersion": "1.0.0",\n'
        '  "formatId": "abd_structured_rompler",\n'
        f'  "bankName": {compact(BANK_NAME)},\n'
        f'  "author": {compact(AUTHOR)},\n'
        f'  "wavePool": {array(waves)},\n'
        f'  "tones": {array(tones)},\n'
        '  "drumKits": []\n'
        "}\n"
    )


def build_bank(pcm_bytes):
    audio = decode_pcm(pcm_bytes)
    if len(audio) != 262144:
        raise ValueError(f"Espacio PCM inesperado: {len(audio)} palabras")

    waves, tones, wavs = [], [], []
    silent = []

    for pcm, name, start, end, looped in SAMPLES:
        if not 0 <= start < end <= len(audio):
            raise ValueError(f"Region PCM {pcm} fuera de rango: {start}..{end}")
        segment = audio[start:end]
        peak = max((abs(v) for v in segment), default=0.0)
        if peak < 1e-6:
            silent.append(pcm)

        wid = f"w_{pcm:04d}"
        length = end - start
        waves.append({
            "id": wid,
            "name": name,
            "rootKey": 60,
            "fineTuneCents": 0.0,
            # El WAV contiene exactamente la region, asi que el loop cubre
            # toda la muestra. El loader exige `forward` para que loopee.
            "loopStartFrame": 0,
            "loopEndFrame": length if looped else 0,
            "playMode": "forward" if looped else "oneshot",
            "pcm": pcm,
        })
        tones.append({
            "id": f"tone_{pcm:03d}",
            "name": name,
            "waveId": wid,
            "structureMode": 0,
            "outputCharacter": 1,
            "program": pcm - 1,
        })
        wavs.append((f"samples/{wid}.wav", wav_bytes(segment)))

    if silent:
        raise ValueError(f"Se generaron ondas mudas: {silent}")

    n_attack = sum(1 for s in SAMPLES if not s[4])
    n_loop = sum(1 for s in SAMPLES if s[4] and s[0] <= 76)
    n_combo = sum(1 for s in SAMPLES if s[0] >= 77)
    print(f"Ondas: {len(wavs)} ({n_attack} ataques, {n_loop} loops, "
          f"{n_combo} loops compuestos)")
    return waves, tones, wavs


def write_bank(path, manifest, wavs):
    from abdbank_contract import normalize_manifest_text

    path.parent.mkdir(parents=True, exist_ok=True)
    manifest = normalize_manifest_text(
        manifest.decode("utf-8") if isinstance(manifest, bytes) else manifest,
        filename=path.name,
        wav_names=[arcname for arcname, _ in wavs],
    )
    with zipfile.ZipFile(str(path), "w", zipfile.ZIP_STORED) as z:
        z.writestr("manifest.json", manifest)
        for arcname, data in wavs:
            z.writestr(arcname, data)


def update_index(index_path, entry):
    """Aniade/reemplaza la entrada conservando el formato del JSON existente."""
    if index_path.exists():
        raw = index_path.read_bytes()
        text = raw.decode("utf-8-sig")
        newline = "\r\n" if "\r\n" in text else "\n"
        had_trailing = text.endswith(("\n", "\r"))
        entries = json.loads(text)
        if not isinstance(entries, list):
            raise ValueError(f"{index_path} no contiene una lista JSON")
    else:
        newline, had_trailing = "\n", True
        entries = []

    entries = [e for e in entries if not (
        isinstance(e, dict) and (e.get("id") == entry["id"]
                                 or e.get("filename") == entry["filename"]))]
    entries.append(entry)

    out = json.dumps(entries, ensure_ascii=False, indent=2).replace("\n", newline)
    if had_trailing:
        out += newline
    tmp = index_path.with_suffix(index_path.suffix + ".tmp")
    tmp.write_bytes(out.encode("utf-8"))
    os.replace(str(tmp), str(index_path))


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
def main(argv):
    archive, bank_path, index_path = DEFAULT_ARCHIVE, DEFAULT_BANK, DEFAULT_INDEX
    dry_run = False

    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--archive" and args:
            archive = Path(args.pop(0))
        elif a == "--bank" and args:
            bank_path = Path(args.pop(0))
        elif a == "--index" and args:
            index_path = Path(args.pop(0))
        elif a == "--dry-run":
            dry_run = True
        elif a in ("-h", "--help"):
            print(__doc__)
            return 0
        else:
            print(f"Opcion desconocida: {a}", file=sys.stderr)
            return 2

    pcm_bytes = load_pcm_space(archive)
    check_prom_names()
    waves, tones, wavs = build_bank(pcm_bytes)
    manifest = manifest_text(waves, tones)
    print(f"Manifiesto: {len(manifest)} bytes; WAV: {len(wavs)}")

    if dry_run:
        print("--dry-run: no se escribe nada.")
        print(manifest[:1200] + ("..." if len(manifest) > 1200 else ""))
        return 0

    write_bank(bank_path, manifest, wavs)
    print(f"Escrito {bank_path} ({bank_path.stat().st_size:,} bytes)")
    update_index(index_path, INDEX_ENTRY)
    print(f"Actualizado {index_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
