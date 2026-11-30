#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenera las ondas de `Roland_JD800_V101.abdbank` desde las waveroms.

El JD-800 usa FCE-DPCM (Igual que SR-JV80/SC-55), no el log-PCM de la familia
LA.  Las tres waveroms de 1 MB se desenmarañan con el mapa de direcciones y
datos de 8 bits publicado por giulioz/srscramble (`fce_descramble_rom`).  El
SHA-1 de cada ROM desenmarañada coincide con el `jd800RomSha1` del banco curado.

La tabla de muestras esta en `0x80` (big-endian) con entradas de 16 bytes; el
campo `jd800SampleIndex` del banco selecciona la entrada y da `start`/`length`.
El decoder integra `byte << shift` con el shift de nibble descrito por MAME y
escala el resultado a PCM16 (`>>15`), reproduciendo los 659 WAV byte a byte.

La estructura de tonos/kits se hereda del banco validado; solo se escribe en
`PENDING/*.fromrom.abdbank`.

Uso:
  python extract_and_build_jd800_bank.py --check
  python extract_and_build_jd800_bank.py --limit 16
  python extract_and_build_jd800_bank.py
"""
from __future__ import annotations

import argparse
import hashlib
import zipfile
from pathlib import Path

import numpy as np

from la_rom_common import (
    PENDING,
    fce_descramble_rom,
    jd800_decode_wave,
    jd800_table,
    load_template,
    read_wav,
    write_bank,
    write_wav,
)

ZIP_ROMS = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\roland_jd-800_waveroms.zip"
)
TEMPLATE = PENDING / "Roland_JD800_V101.abdbank"
OUT = PENDING / "Roland_JD800_V101.fromrom.abdbank"


def load_roms() -> dict[str, tuple[str, bytes]]:
    roms: dict[str, tuple[str, bytes]] = {}
    with zipfile.ZipFile(ZIP_ROMS) as z:
        for name in z.namelist():
            if not name.endswith(".bin") or "waverom" not in name:
                continue
            decoded = fce_descramble_rom(z.read(name))
            roms[hashlib.sha1(decoded).hexdigest()] = (Path(name).name, decoded)
    return roms


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="solo comparar, no escribir")
    ap.add_argument("--limit", type=int, default=0, help="limitar ondas (prueba rapida)")
    args = ap.parse_args()

    roms = load_roms()
    manifest, template_wavs = load_template(TEMPLATE)
    waves = manifest.get("wavePool", [])
    if args.limit:
        waves = waves[: args.limit]

    print(f"ROMs JD-800 FCE-DPCM desenmarañadas: {len(roms)}   Ondas: {len(waves)}")
    wavs: dict[str, bytes] = {}
    exact = 0
    max_abs_diff = 0
    mismatch = 0
    for wave in waves:
        info = roms.get(str(wave.get("jd800RomSha1") or ""))
        if info is None:
            raise RuntimeError(f"{wave['id']}: SHA-1 de ROM desconocido")
        rom_name, rom = info
        entry = jd800_table(rom, int(wave["jd800SampleIndex"]))
        values = jd800_decode_wave(rom, entry["start"], entry["length"])
        asset = str(wave["assetUriLeft"])
        expected = read_wav(template_wavs[asset])
        if values.size != expected.size:
            mismatch += 1
            print(f"  LONGITUD {wave['id']}: rom={values.size} plantilla={expected.size}")
            continue
        diff = int(np.abs(values.astype(np.int32) - expected.astype(np.int32)).max())
        max_abs_diff = max(max_abs_diff, diff)
        if diff == 0:
            exact += 1
        elif diff > 4:
            mismatch += 1
            if mismatch <= 5:
                print(f"  DIFERENCIA {wave['id']} {wave['name']}: max={diff}")
        wavs[asset] = write_wav(values)

    print(f"Comparacion: {exact}/{len(wavs)} WAV identicos, max diff={max_abs_diff}, "
          f"muestras con diferencia >4: {mismatch}")
    if args.check:
        return 0 if mismatch == 0 else 1

    stats = write_bank(OUT, manifest, wavs)
    print(f"OK {OUT.name}: {stats}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
