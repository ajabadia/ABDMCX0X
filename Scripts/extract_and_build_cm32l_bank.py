#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenera las ondas del banco CM-32L v1.02 desde sus ROMs originales.

CM-32L comparte el hardware de decodificacion log-PCM del D-110: se reutilizan
`d110_log_samples` y `d110_decode_wave` de `la_rom_common.py`.  La unica
diferencia es la posicion de la tabla de muestras en la ROM de control:

  * Control `cm32l_ctrl_1_02.rom`: 256 entradas de 4 bytes en `0x8100`
    (`{pos, len/loop, pitchLo, pitchHi}`), frente a `0x900` del D-110.
  * PCM `cm32l_pcm.rom`: 1 MB (524288 muestras log-PCM a 32 kHz).

Los 256 `mt32PcmIndex` del banco curado coinciden uno a uno con la ROM y sus
pitches (`mt32RomPitch`) son byte-idénticos.  El audio reconstruido difiere como
mucho 4 LSB del WAV curado (redondeo del escalado 32528), el mismo margen
inaudible documentado para el D-110.

La estructura de tonos/kits se hereda del banco validado en `PENDING`; el audio
siempre se regenera desde las ROMs.  Solo se escribe en `PENDING/*.fromrom`.

Uso:
  python extract_and_build_cm32l_bank.py --check
  python extract_and_build_cm32l_bank.py --limit 16
  python extract_and_build_cm32l_bank.py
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
    load_template,
    read_wav,
    write_bank,
    write_wav,
)

ZIP_ROMS = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mt32"
    r"\MT-32_and_CM-32L_MAME-Versioned_ROM_files..zip"
)
CTRL = "cm32l_ctrl_1_02.rom"
PCM = "cm32l_pcm.rom"
TABLE_BASE = 0x8100
TEMPLATE = PENDING / "Roland_CM32L_V102.abdbank"
OUT = PENDING / "Roland_CM32L_V102.fromrom.abdbank"


def load_roms() -> tuple[np.ndarray, bytes]:
    with zipfile.ZipFile(ZIP_ROMS) as z:
        ctrl = z.read(CTRL)
        pcm = np.frombuffer(z.read(PCM), dtype=np.uint8)
    return d110_log_samples(pcm), ctrl


def cm32l_table(ctrl: bytes, index: int) -> dict:
    base = TABLE_BASE + 4 * index
    pos = int(ctrl[base])
    len_byte = int(ctrl[base + 1])
    pitch = int(ctrl[base + 2]) | (int(ctrl[base + 3]) << 8)
    return {
        "start": pos * 0x800,
        "length": 0x800 << ((len_byte >> 4) & 7),
        "loop": bool(len_byte & 0x80),
        "pitch": pitch,
    }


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

    print(f"ROM CM-32L: {len(log_values)} muestras log   Ondas a reconstruir: {len(waves)}")
    wavs: dict[str, bytes] = {}
    exact = 0
    max_abs_diff = 0
    mismatch = 0
    for wave in waves:
        idx = int(wave["mt32PcmIndex"])
        entry = cm32l_table(ctrl, idx)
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
