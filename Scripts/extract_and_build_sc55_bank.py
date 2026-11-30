#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Extrae las muestras reales de Roland SC-55 / SCB-55 MKII y construye
`Roland_SC55_GM.abdbank` (ZIP sin comprimir) + entrada en `index.json`.

===============================================================================
POR QUE ESTE SCRIPT YA NO USA `synth_ic3.bin`
===============================================================================
`analysis/roms/synth_ic3.bin` (4 MB) es una imagen SINTETICA generada por
`analysis/synth_ic3.py`: cuatro tablas de exponentes 0xAA, un triangulo de 8192
deltas en 0x070000 y el resto a 0x00. Ninguno de los 918 descriptores del
MC-303 apunta a esa zona (el menor es 0x0C7020, donde el archivo vale 0x00):
"extraer instrumentos" de ahi daria 918 WAV mudos. Ademas el codec del MC-303
es DPCM integrado a 33103 Hz, no PCM lineal a 32 kHz.

Las ROMs con AUDIO REAL estan en:
  D:\\desarrollos\\ABDSynths\\_RESOURCES\\roland\\mc jv xv\\
    Roland sc55 v 1.21.zip      (SC-55 MKI, 3 chips de 1 MB + control 256 KB)
    Roland SCB55_MKII.zip       (SCB-55 MKII, 2+1 MB + control 256 KB)

El formato fue verificado contra el convertidor de referencia de la comunidad
(Kitrinx & NewRisingSun, github.com/Kitrinx/SC55_Soundfont): offsets de tablas,
estructuras de 16/48/204 bytes, permutacion de pines AA/DD y codigo de
descomposicion de muestras. El decodificador de este script reproduce
muestra a muestra `make_sample()` de ese proyecto.

Datos reales que se extraen del control ROM:
  * 448 instrumentos (nombres GS reales: "Piano 1", "Detuned EP 1", ...)
  * 288 particiones con 16 zonas de nota cada una
  * 1064 descriptores de onda (direccion 20 bit, longitud, loop, root key,
    afinacion, modo de loop)
  * 128 bancos de variaciones (el banco 0 es el mapa GM de 128 programas)
  * 14 kits de bateria ("STANDARD", "ROOM", "TR-808", ...)

Codigo de audio: 8 bits de mantisa por muestra + exponente de 4 bits cada
16 muestras (8.25 bits/muestra). Frecuencia: 32000 Hz, confirmada por el
convertidor de referencia y por la documentacion del motor SC-55.

NOTA DE COMPATIBILIDAD: el manifiesto usa `playMode: "forward"` para las ondas
con loop y `"oneshot"` para las que no lo tienen. `forward` es el valor que
RomplerBankLoader compara en ABDShared/Code/SynthEngines/StructuredRompler/
RomplerBankLoader.cpp (linea 77) para activar `isLooping`.

Uso (Windows, rutas por defecto ya apuntan a los archivos del encargo):

  python extract_and_build_sc55_bank.py --dry-run
  python extract_and_build_sc55_bank.py --limit 8 --bank test.abdbank --index test_index.json
  python extract_and_build_sc55_bank.py                       # banco completo
  python extract_and_build_sc55_bank.py --mkii                # ROMs SCB-55 MKII

Solo biblioteca estandar: os, struct, wave, zipfile, json, math, io, pathlib, sys.
"""

import io
import json
import math
import os
import struct
import sys
import wave
import zipfile
from pathlib import Path

# ---------------------------------------------------------------------------
# Rutas por defecto
# ---------------------------------------------------------------------------
RESOURCES = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv")
ZIP_MKI = RESOURCES / "Roland sc55 v 1.21.zip"
ZIP_MKII = RESOURCES / "Roland SCB55_MKII.zip"

DEFAULT_BANK = Path(
    r"D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\Roland_SC55_GM.abdbank"
)
DEFAULT_INDEX = Path(
    r"D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\index.json"
)

# ---------------------------------------------------------------------------
# Constantes del formato (SC55_Soundfont/main.c)
# ---------------------------------------------------------------------------
AA = (2, 0, 3, 4, 1, 9, 13, 10, 18, 17, 6, 15, 11, 16, 8, 5, 12, 7, 14, 19)
DD = (2, 0, 4, 5, 7, 6, 3, 1)
CHIP_SIZE = 0x100000
BANKS = (0x10000, 0x1BD00, 0x1DEC0, 0x20000, 0x2BD00, 0x2DEC0, 0x30000, 0x38080)
SZ_INSTRUMENT, SZ_PART, SZ_SAMPLE, SZ_VAR, SZ_KIT = 0xD8, 0x3C, 0x10, 0x100, 0x48C
NUM_INST, NUM_PARTS, NUM_SAMPLES = 448, 288, 1064
NUM_VARIATIONS, NUM_DRUMS = 128, 14
RATE = 32000

MKI_WAVES = (
    "roland-gss.a_r15209276.ic28",
    "roland-gss.b_r15209277.ic27",
    "roland-gss.c_r15209281.ic26",
)
MKI_CONTROL = "roland_r15209363.ic23"
MKII_WAVES = ("R15209359_(samples1).BIN", "R15279813_(samples2).BIN")
MKII_CONTROL = "SCB-55_R15279828_(program).BIN"


# ---------------------------------------------------------------------------
# Desenscramble de los chips de onda (pines ASIC <-> ROM)
# ---------------------------------------------------------------------------
def unscramble_wave_rom(chips):
    """Devuelve la ROM logica continua a partir de los chips en orden de pines.

    Equivale a `dec_buf[unscramble_address(i)] = unscramble_byte(enc[i])` del
    convertidor de referencia.  Cada chip fisico puede contener varios bloques
    logicos de 1 MB (0x100000 B): el MKII trae samples1 de 2 MB mas samples2 de
    1 MB, es decir 3 bloques logicos que deben dar 3 MB continuos.  Tratar cada
    chip como un unico bloque truncaba la segunda mitad de samples1.
    """
    if not chips:
        raise ValueError("no se han proporcionado chips de onda")
    addr_map = [sum(1 << AA[j] for j in range(20) if i & (1 << j))
                for i in range(CHIP_SIZE)]
    byte_map = [sum(1 << j for j in range(8) if v & (1 << DD[j]))
                for v in range(256)]

    blocks = []
    for chip_idx, enc in enumerate(chips):
        if len(enc) % CHIP_SIZE:
            raise ValueError(
                f"chip {chip_idx}: {len(enc)} bytes, multiplo de {CHIP_SIZE} esperado")
        for base in range(0, len(enc), CHIP_SIZE):
            blocks.append(enc[base:base + CHIP_SIZE])

    out = bytearray(CHIP_SIZE * len(blocks))
    for block_idx, enc in enumerate(blocks):
        base = block_idx * CHIP_SIZE
        for i in range(CHIP_SIZE):
            out[base + i] = byte_map[enc[addr_map[i]]]
    return bytes(out)


# ---------------------------------------------------------------------------
# Parseo del control ROM
# ---------------------------------------------------------------------------
def u16(data, offset):
    return struct.unpack_from(">H", data, offset)[0]


def clean_name(raw):
    return raw.decode("latin1").rstrip(" \x00").strip()


def parse_control_rom(fw):
    """Extrae instrumentos, particiones, muestras, variaciones y kits."""
    instruments, parts, samples = [], [], []
    step = SZ_INSTRUMENT
    x = BANKS[0]
    while x < BANKS[6]:
        low = x & 0xFFFF
        if low == (BANKS[0] & 0xFFFF):
            step = SZ_INSTRUMENT
        elif low == (BANKS[1] & 0xFFFF):
            step = SZ_PART
        elif low == (BANKS[2] & 0xFFFF):
            step = SZ_SAMPLE
        rec = fw[x:x + step]
        if len(rec) < step:
            break

        if step == SZ_SAMPLE:
            samples.append({
                "index": len(samples),
                "volume": rec[0],
                "addr": int.from_bytes(rec[1:4], "big"),
                "attack": u16(rec, 4),
                "length": u16(rec, 6) + 1,          # el ROM guarda length-1
                "loop_len": u16(rec, 8),
                "mode": rec[10],                    # 0 = loop, 1 = pingpong, 2 = oneshot
                "root_key": rec[11],
                "pitch": u16(rec, 12),              # 0x400 = centro
                "fine_volume": u16(rec, 14),
            })
        elif step == SZ_INSTRUMENT:
            instruments.append({
                "index": len(instruments),
                "name": clean_name(rec[:12]),
                "part0": u16(rec, 34),
                "part1": u16(rec, 126),
            })
        else:
            parts.append({
                "index": len(parts),
                "name": clean_name(rec[:12]),
                "breaks": list(rec[12:28]),
                "waves": [u16(rec, 28 + 2 * i) for i in range(16)],
            })
        x += step

    variations = []
    for b in range(NUM_VARIATIONS):
        base = BANKS[6] + b * SZ_VAR
        variations.append([u16(fw, base + p * 2) for p in range(128)])

    drums = []
    for k in range(NUM_DRUMS):
        off = BANKS[7] + k * SZ_KIT
        rec = fw[off:off + SZ_KIT]
        if len(rec) < SZ_KIT:
            break
        drums.append({
            "index": k,
            "name": clean_name(rec[SZ_KIT - 12:SZ_KIT]),
            "preset": [u16(rec, i * 2) for i in range(128)],
            "volume": list(rec[0x100:0x180]),
            "key": list(rec[0x180:0x200]),
            "mute_group": list(rec[0x200:0x280]),
            "flags": list(rec[0x380:0x400]),
        })

    return {
        "instruments": instruments,
        "parts": parts,
        "samples": samples,
        "variations": variations,
        "drums": drums,
    }


def bank_base(addr):
    """Convierte el banco de 3 bits del descriptor en offset de ROM logica."""
    sel = (addr >> 20) & 7
    return {0: 0x000000, 1: 0x100000, 2: 0x100000, 4: 0x200000}.get(sel)


def physical_addr(sample):
    """Direccion dentro de la ROM de 3 MB, o None si el banco es desconocido."""
    base = bank_base(sample["addr"])
    if base is None:
        return None
    return (sample["addr"] & 0xFFFFF) | base


# ---------------------------------------------------------------------------
# Decodificador de muestras (Makefile SC55_Soundfont / make_sample)
# ---------------------------------------------------------------------------
def decode_sample(rom, sample):
    """Devuelve la muestra en 24 bit como `mantisa << (exponente + 6)`.

    La tabla de exponentes ocupa los primeros 0x8000 bytes de cada banco de
    1 MB: un byte por cada 32 deltas, nibble bajo para los primeros 16 y alto
    para los siguientes (lo decide el bit 4 de la direccion).
    """
    addr = physical_addr(sample)
    if addr is None:
        return []
    length = sample["length"]
    end = min(addr + length, len(rom))
    out = []
    for a in range(addr, end):
        table = (a & 0xF00000) | ((a & 0xFFFFF) >> 5)
        raw = rom[table]
        exponent = (raw >> 4) if (a & 0x10) else (raw & 0x0F)
        b = rom[a]
        mantissa = b - 256 if b > 127 else b
        out.append(mantissa << (exponent + 6))
    return out


def loop_points(sample):
    """(inicio, fin, es_loop) relativos al inicio de la muestra."""
    length = sample["length"]
    if sample["mode"] == 2 or sample["loop_len"] <= 0:
        return 0, 0, False
    start = length - 2 - sample["loop_len"]
    end = length - 1
    if start < 0 or end <= start or end > length:
        return 0, 0, False
    return start, end, True


# ---------------------------------------------------------------------------
# Seleccion de contenido: GM (banco 0) + kit de bateria STANDARD
# ---------------------------------------------------------------------------
def part_wave_indices(control, ins, part_index):
    """Zonas de nota de una particion. 0 es un indice de muestra valido;
    0xFFFF marca el final de la lista."""
    if part_index >= len(control["parts"]):
        return
    samples = control["samples"]
    for w in control["parts"][part_index]["waves"]:
        if w >= len(samples):
            break
        if samples[w]["length"] > 1 and physical_addr(samples[w]) is not None:
            yield w


def collect_content(control, limit=0):
    """Devuelve (entradas de onda, entradas de tono, slots de bateria).

    Cada entrada de onda: (sample_index, nombre, root_key, fine_cents, ...)
    Se conservan los nombres reales del firmware, sin inventarlos.
    """
    instruments = control["instruments"]
    samples = control["samples"]
    waves, tones, kit_slots = [], [], []
    seen = {}
    gm = control["variations"][0]

    def add_wave(sample_index, suffix=""):
        s = samples[sample_index]
        if physical_addr(s) is None:
            return None
        if sample_index not in seen:
            start, end, looping = loop_points(s)
            wid = f"w_{len(waves) + 1:04d}"
            seen[sample_index] = wid
            waves.append({
                "id": wid,
                "name": f"SC55 {sample_index:04d}{suffix}",
                "rootKey": s["root_key"] if s["root_key"] <= 127 else 60,
                "fineTuneCents": round((s["pitch"] - 0x400) / 10.0, 1),
                "loopStartFrame": start,
                "loopEndFrame": end,
                "playMode": "forward" if looping else "oneshot",
                "sampleIndex": sample_index,
            })
        return seen[sample_index]

    # 128 programas GM del banco 0
    for program in range(128):
        if limit and len(tones) >= limit:
            break
        idx = gm[program]
        if idx >= len(instruments):
            continue
        ins = instruments[idx]
        primary = None
        for part_key in ("part0", "part1"):
            for w in part_wave_indices(control, ins, ins[part_key]):
                if primary is None:
                    primary = add_wave(w, f" - {ins['name']}")
                else:
                    add_wave(w, f" - {ins['name']}")
        if primary is None:
            continue
        tones.append({
            "id": f"tone_{len(tones) + 1:03d}",
            "name": ins["name"],
            "waveId": primary,
            "structureMode": 0,
            "outputCharacter": 1,
            "program": program,
        })

    # Kit de bateria GM estandar (notas 27..108)
    kit = control["drums"][0]
    for note in range(27, 109):
        ins_idx = kit["preset"][note]
        if ins_idx >= len(instruments):
            continue
        ins = instruments[ins_idx]
        first = None
        for part_key in ("part0", "part1"):
            for w in part_wave_indices(control, ins, ins[part_key]):
                first = add_wave(w, f" - {ins['name']} (drum)")
                break
            if first:
                break
        if first is None:
            continue
        kit_slots.append({
            "midiNote": note,
            "name": ins["name"],
            "toneId": first,
            "muteGroup": kit["mute_group"][note],
            "cutoffHzOverride": 16000.0,
            "triggerMode": "gated" if (kit["flags"][note] & 0x01) else "one_shot",
        })

    return waves, tones, kit_slots, kit["name"]


# ---------------------------------------------------------------------------
# WAV / ZIP / indice
# ---------------------------------------------------------------------------
def wav_bytes(pcm, rate, scale):
    """PCM16 mono. `scale` es comun a todas las ondas para conservar niveles."""
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        values = [max(-32768, min(32767, int(v * scale))) for v in pcm]
        frames = bytearray()
        for i in range(0, len(values), 4096):
            chunk = values[i:i + 4096]
            frames += struct.pack(f"<{len(chunk)}h", *chunk)
        wf.writeframes(bytes(frames))
    return buf.getvalue()


INTERNAL_KEYS = ("sampleIndex", "program")


def compact(obj):
    """Un objeto por linea, sin campos internos, como espera el loader."""
    if isinstance(obj, dict):
        obj = {k: v for k, v in obj.items() if k not in INTERNAL_KEYS}
    return json.dumps(obj, ensure_ascii=True)


def manifest_text(bank_name, author, waves, tones, kit_name, kit_slots):
    def array(items):
        if not items:
            return "[]"
        return "[\n    " + ",\n    ".join(compact(o) for o in items) + "\n  ]"

    kit = []
    if kit_slots:
        kit.append({
            "id": "kit_sc55_standard",
            "name": f"SC55 {kit_name} (GM)",
            "slots": kit_slots,
        })
    return (
        "{\n"
        '  "schemaVersion": "1.0.0",\n'
        '  "formatId": "abd_structured_rompler",\n'
        f'  "bankName": {compact(bank_name)},\n'
        f'  "author": {compact(author)},\n'
        f'  "wavePool": {array(waves)},\n'
        f'  "tones": {array(tones)},\n'
        f'  "drumKits": {array(kit)}\n'
        "}\n"
    )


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


def update_index(index_path, bank_path, entry):
    entries = []
    if index_path.exists():
        text = index_path.read_text(encoding="utf-8-sig")
        if text.strip():
            entries = json.loads(text)
        if not isinstance(entries, list):
            raise ValueError(f"{index_path} no contiene una lista JSON")
    entries = [e for e in entries
               if not (isinstance(e, dict) and e.get("filename") == bank_path.name)]
    entries.append(entry)
    tmp = index_path.with_suffix(index_path.suffix + ".tmp")
    tmp.write_text(json.dumps(entries, ensure_ascii=False, indent=2) + "\n",
                   encoding="utf-8")
    os.replace(str(tmp), str(index_path))


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
def main(argv):
    bank_path, index_path = DEFAULT_BANK, DEFAULT_INDEX
    archive, limit = ZIP_MKI, 0
    dry_run = use_mkii = False

    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--bank" and args:
            bank_path = Path(args.pop(0))
        elif a == "--index" and args:
            index_path = Path(args.pop(0))
        elif a == "--archive" and args:
            archive = Path(args.pop(0))
        elif a == "--mkii":
            use_mkii = True
            archive = ZIP_MKII
        elif a == "--limit" and args:
            limit = int(args.pop(0))
        elif a == "--dry-run":
            dry_run = True
        elif a in ("-h", "--help"):
            print(__doc__)
            return 0
        else:
            print(f"Opcion desconocida: {a}", file=sys.stderr)
            return 2

    if use_mkii:
        wave_names, control_name = MKII_WAVES, MKII_CONTROL
    else:
        wave_names, control_name = MKI_WAVES, MKI_CONTROL

    if not archive.exists():
        print(f"ERROR: no existe {archive}", file=sys.stderr)
        return 2
    with zipfile.ZipFile(str(archive)) as z:
        missing = [n for n in wave_names + (control_name,) if n not in z.namelist()]
        if missing:
            print(f"ERROR: faltan ROMs en {archive}: {missing}", file=sys.stderr)
            return 2
        chips = [z.read(n) for n in wave_names]
        fw = z.read(control_name)

    print(f"ROMs: {archive} ({len(chips)} chips de onda + control)")
    rom = unscramble_wave_rom(chips)
    control = parse_control_rom(fw)
    print(f"Control: {len(control['instruments'])} instrumentos, "
          f"{len(control['samples'])} muestras, "
          f"{len(control['drums'])} kits")

    waves, tones, kit_slots, kit_name = collect_content(control, limit)
    print(f"Contenido: {len(waves)} ondas, {len(tones)} tonos GM, "
          f"{len(kit_slots)} slots en kit '{kit_name}'")

    # Escala comun: se estima el pico global con una pasada ligera.
    global_peak = 1
    for w in waves:
        s = decode_sample(rom, control["samples"][w["sampleIndex"]])
        if s:
            global_peak = max(global_peak, max(abs(v) for v in s[::17]))
    scale = (32767.0 * 0.92) / global_peak
    print(f"Pico global estimado: {global_peak} -> escala {scale:.6g}")

    wavs = []
    silent = []
    for w in waves:
        s = decode_sample(rom, control["samples"][w["sampleIndex"]])
        if not s or not any(v != 0 for v in s):
            silent.append(w["id"])
        wavs.append((f"samples/{w['id']}.wav", wav_bytes(s, RATE, scale)))
    if silent:
        raise RuntimeError(
            f"{len(silent)} ondas mudas tras desenscramblar la ROM: {silent[:12]}")

    bank_name = f"Roland_SC55_{'SCB55_MKII' if use_mkii else 'GM'}"
    manifest = manifest_text(bank_name, "Roland / ABDSynths (Nuked-SC55 format)",
                             waves, tones, kit_name, kit_slots)
    print(f"Manifiesto: {len(manifest)} bytes; WAV: {len(wavs)}")

    if dry_run:
        print("--dry-run: no se escribe nada.")
        print(manifest[:1200] + ("..." if len(manifest) > 1200 else ""))
        return 0

    write_bank(bank_path, manifest, wavs)
    print(f"Escrito {bank_path} ({bank_path.stat().st_size:,} bytes)")

    update_index(index_path, bank_path, {
        "id": "roland_sc55_gm" if not use_mkii else "roland_scb55_mkii",
        "name": "Roland SC-55 General MIDI" if not use_mkii else "Roland SCB-55 MKII",
        "filename": bank_path.name,
        "author": "Roland / ABDSynths",
        "description": (
            ("Los 128 instrumentos General MIDI y Standard Drum Kit extraídos "
             "de las ROMs originales del Roland SC-55")
            if not use_mkii else
            ("Muestras extraídas de las ROMs originales del Roland SCB-55 MKII")
        ),
    })
    print(f"Actualizado {index_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
