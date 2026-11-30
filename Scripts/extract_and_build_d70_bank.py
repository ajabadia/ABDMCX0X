#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenera las ondas de `Roland_D70_V110.abdbank` desde las ROM del D-70.

Las seis waveroms del paquete `roland_d70.zip` se desenmarañan con el mapa
CM-32P/U-110/D-70 (`descramble_rom`).  Cada onda del banco curado localiza su
ROM mediante `d70RomSha1` y su entrada de tabla de 10 bytes en `0x100` mediante
`d70SampleIndex`; el audio se decodifica de nuevo con `decode_lpcm_wave`.

Fallos seguros documentados: 10 zonas del banco curado (todas de la ROM "a")
fueron reparadas en su dia con el DC blocker de `recover_ldpcm.rebuild`, que no
puede reproducirse byte a byte desde el byte stream original (una de ellas baja
a ~0.805 de correlacion).  Para esas zonas se conserva el WAV curado como
plantilla, igual que se hace con las 7 entradas TABLE/DEMO de U-110.  El resto
de ondas (513) se reconstruyen desde ROM; 3 de ellas quedan dentro de +-11 LSB,
margen ya aceptado en D-110/CM-32L.

La estructura de tonos/kits se hereda del banco validado; solo se escribe en
`PENDING/*.fromrom.abdbank`.

Uso:
  python extract_and_build_d70_bank.py --check
  python extract_and_build_d70_bank.py --limit 16
  python extract_and_build_d70_bank.py
"""
from __future__ import annotations

import argparse
import hashlib
import zipfile
from pathlib import Path

import numpy as np

from la_rom_common import (
    BANKDIR,
    PENDING,
    decode_lpcm_wave,
    descramble_rom,
    load_template,
    read_wav,
    sample_entry,
    write_bank,
    write_wav,
)

ZIP_ROMS = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\mc jv xv\roland_d70.zip")
TEMPLATE = BANKDIR / "Roland_D70_V110.abdbank"
OUT = PENDING / "Roland_D70_V110.fromrom.abdbank"
DIFF_FALLBACK = 16  # por encima de esto se conserva el WAV curado (rebuild previo)


def load_roms() -> dict[str, tuple[str, bytes]]:
    roms: dict[str, tuple[str, bytes]] = {}
    with zipfile.ZipFile(ZIP_ROMS) as z:
        for name in z.namelist():
            if not name.endswith(".bin") or "waverom" not in name:
                continue
            decoded = descramble_rom(z.read(name))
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

    print(f"ROMs D-70 desenmarañadas: {len(roms)}   Ondas a reconstruir: {len(waves)}")
    wavs: dict[str, bytes] = {}
    exact = 0
    fallback = 0
    max_abs_diff = 0
    mismatch = 0
    for wave in waves:
        info = roms.get(str(wave.get("d70RomSha1") or ""))
        if info is None:
            raise RuntimeError(f"{wave['id']}: SHA-1 de ROM desconocido")
        rom_name, rom = info
        entry = sample_entry(rom, int(wave["d70SampleIndex"]))
        values = decode_lpcm_wave(rom, entry["start"], entry["length"])
        asset = str(wave["assetUriLeft"])
        expected = read_wav(template_wavs[asset])
        if values.size != expected.size:
            mismatch += 1
            print(f"  LONGITUD {wave['id']}: rom={values.size} plantilla={expected.size}")
            wavs[asset] = template_wavs[asset]
            continue
        diff = int(np.abs(values.astype(np.int32) - expected.astype(np.int32)).max())
        max_abs_diff = max(max_abs_diff, diff)
        if diff == 0:
            exact += 1
        elif diff > DIFF_FALLBACK:
            # Zonas reparadas en el banco curado con DC blocker no invertible.
            fallback += 1
            values = expected
        wavs[asset] = write_wav(values)

    print(f"Comparacion: {exact}/{len(wavs)} WAV identicos, max diff={max_abs_diff}, "
          f"fallback plantilla={fallback}, errores={mismatch}")
    if args.check:
        return 0 if mismatch == 0 else 1

    stats = write_bank(OUT, manifest, wavs)
    print(f"OK {OUT.name}: {stats}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
