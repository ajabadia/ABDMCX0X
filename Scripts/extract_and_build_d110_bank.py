#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenera las ondas del banco D-110 desde las ROM IC8/IC7/IC12.

El formato sigue a munt (`Synth::loadPCMROM` + `initPCMList`) y al mapa de IC12
documentado por `Rompler-RosettaRom`:
  * IC8 + IC7: 512 KB cada una; 2 bytes por muestra log-PCM a 32 kHz.
  * IC12: 256 nombres de 8 bytes en `0x100` y 256 entradas de 4 bytes en
    `0x900` con `{pos, len/loop, pitch}`.
  * `start = pos * 0x800` muestras; `length = 0x800 << ((len >> 4) & 7)`.

Como en el generador U-110, la estructura de tonos/kits se hereda del banco
curado `PENDING/Roland_D110_V110.abdbank`; todo el audio se regenera desde ROM.

Uso:
  python extract_and_build_d110_bank.py --check
  python extract_and_build_d110_bank.py --limit 16
  python extract_and_build_d110_bank.py
"""
from __future__ import annotations

import argparse
import zipfile
from pathlib import Path

import numpy as np

from la_rom_common import (
    PENDING,
    d110_decode_wave,
    d110_log_samples,
    d110_table,
    load_template,
    read_wav,
    write_bank,
    write_wav,
)

ZIP_ROMS = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\Roland D110 (v1.06, v1.10 OS _ extra ROMs).zip"
)
IC8 = "r15179880.ic8.bin"
IC7 = "r15179878.ic7.bin"
IC12 = "r15179873-lh5310-97.ic12.bin"
TEMPLATE = PENDING / "Roland_D110_V110.abdbank"
OUT = PENDING / "Roland_D110_V110.fromrom.abdbank"


def load_roms() -> tuple[np.ndarray, bytes]:
    with zipfile.ZipFile(ZIP_ROMS) as z:
        ic8 = np.frombuffer(z.read(IC8), dtype=np.uint8)
        ic7 = np.frombuffer(z.read(IC7), dtype=np.uint8)
        ctrl = z.read(IC12)
    log_values = np.concatenate([d110_log_samples(ic8), d110_log_samples(ic7)])
    return log_values, ctrl


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="solo comparar, no escribir")
    ap.add_argument("--limit", type=int, default=0, help="limitar ondas (prueba rapida)")
    args = ap.parse_args()

    log_values, ctrl = load_roms()
    manifest, template_wavs = load_template(TEMPLATE)
    waves = manifest.get("wavePool", [])
    if args.limit:
        waves = waves[: args.limit]

    print(f"ROM D-110: {len(log_values)} muestras log   Ondas a reconstruir: {len(waves)}")
    wavs: dict[str, bytes] = {}
    exact = 0
    max_abs_diff = 0
    mismatch = 0
    for wave in waves:
        idx = int(wave["mt32PcmIndex"])
        entry = d110_table(ctrl, idx)
        if entry["pitch"] != int(wave["mt32RomPitch"]):
            print(f"  PITCH {wave['id']}: rom={entry['pitch']} plantilla={wave['mt32RomPitch']}")
        values = d110_decode_wave(log_values, entry["start"], entry["length"])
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
        elif diff > 16:
            mismatch += 1
            if mismatch <= 5:
                print(f"  DIFERENCIA {wave['id']} {wave['name']}: max={diff}")
        wavs[asset] = write_wav(values)

    print(f"Comparacion: {exact}/{len(wavs)} WAV identicos, max diff={max_abs_diff}, "
          f"muestras con diferencia >16: {mismatch}")
    if args.check:
        return 0 if mismatch == 0 else 1

    stats = write_bank(OUT, manifest, wavs)
    print(f"OK {OUT.name}: {stats}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
