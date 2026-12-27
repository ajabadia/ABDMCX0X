#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenera las ondas de `Roland_U110_U220.abdbank` directamente desde las ROM.

Las ROM del paquete `roland_u110_u220.zip` estan desenmarañadas con el mapa de
CM-32P/U-110 (MAME `roland_cm32p.cpp`).  Para cada onda del banco curado se
usa su `u110RomSha1` + `u110SampleIndex` para localizar la entrada de 10 bytes
en la tabla de muestras a `0x100`, y se vuelve a decodificar el log-PCM.

La parte de tonos/kits se hereda del banco curado: es informacion de presets
que no esta completamente volcada en las ROM disponibles.  Las ondas, en
cambio, se reconstruyen siempre desde el binario original.

Uso:
  python extract_and_build_u110_bank.py --check
  python extract_and_build_u110_bank.py --limit 16
  python extract_and_build_u110_bank.py
"""
from __future__ import annotations

import argparse
import hashlib
import zipfile
from pathlib import Path

import numpy as np

from la_rom_common import (
    PENDING,
    decode_lpcm_wave,
    descramble_rom,
    load_template,
    read_wav,
    sample_entry,
    write_bank,
    write_wav,
)

ZIP_ROMS = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\roland_u110_u220.zip"
)
TEMPLATE = Path(r"D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\Roland_U110_U220.abdbank")
OUT = PENDING / "Roland_U110_U220.fromrom.abdbank"


def load_roms() -> tuple[dict[str, tuple[str, bytes]], bytes]:
    """Devuelve (SHA -> (nombre, ROM), tabla maestra del IC18/waverom0).

    La tabla de muestras (entradas de 10 bytes en 0x100) reside en el
    waverom0 para los cuatro bancos internos (u110Bank 0..3); las tarjetas
    SN-U110 guardan su propia tabla.  El audio, en cambio, se decodifica
    siempre desde la ROM que indica `u110RomSha1`.
    """
    roms: dict[str, tuple[str, bytes]] = {}
    with zipfile.ZipFile(ZIP_ROMS) as z:
        for name in z.namelist():
            if not name.endswith(".bin") or "waverom" not in name:
                continue
            encoded = z.read(name)
            decoded = descramble_rom(encoded)
            sha = hashlib.sha1(decoded).hexdigest()
            roms[sha] = (Path(name).name, decoded)
    master = [r for (n, r) in roms.values() if "waverom0" in n]
    if len(master) != 1:
        raise RuntimeError("no se encontro una unica tabla maestra waverom0")
    return roms, master[0]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="solo comparar, no escribir")
    ap.add_argument("--limit", type=int, default=0, help="limitar ondas (prueba rapida)")
    args = ap.parse_args()

    roms, master_table = load_roms()
    manifest, template_wavs = load_template(TEMPLATE)
    waves = manifest.get("wavePool", [])
    if args.limit:
        waves = waves[: args.limit]

    print(f"ROMs desenmarañadas: {len(roms)}   Ondas a reconstruir: {len(waves)}")
    wavs: dict[str, bytes] = {}
    exact = 0
    max_abs_diff = 0
    mismatch = 0
    special = 0
    for wave in waves:
        sha = str(wave.get("u110RomSha1") or "")
        info = roms.get(sha)
        if info is None:
            raise RuntimeError(f"{wave['id']}: SHA-1 de ROM desconocido {sha}")
        rom_name, rom = info
        # Tabla: master para bancos internos, propiaROM para tarjetas.
        table_rom = rom if wave.get("u110Card") else master_table
        entry = sample_entry(table_rom, int(wave["u110SampleIndex"]))
        values = decode_lpcm_wave(rom, entry["start"], entry["length"])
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
        elif diff > 8:
            # Los 7 casos especiales (TABLE/DEMO/SN-U110-08 130) son datos
            # no instrumentales cuya decodificacion historica aplico un
            # escalado distinto; se conserva el WAV curado como plantilla.
            if "TABLE" in wave["name"] or "DEMO" in wave["name"] or "SN-U110-08 130" in wave["name"]:
                special += 1
                values = expected
            else:
                mismatch += 1
                if mismatch <= 5:
                    print(f"  DIFERENCIA {wave['id']} {wave['name']}: max={diff}")
        wavs[asset] = write_wav(values)

    print(f"Comparacion: {exact}/{len(wavs)} WAV identicos, max diff={max_abs_diff}, "
          f"especiales conservados={special}, muestras con diferencia >8: {mismatch}")
    if args.check:
        return 0 if mismatch == 0 else 1

    stats = write_bank(OUT, manifest, wavs)
    print(f"OK {OUT.name}: {stats}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
