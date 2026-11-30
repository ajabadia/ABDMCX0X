#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Verifica que los bancos SC-55 activos esten completos:
  * todos los instrumentos con nombre de la control ROM (los slots sin nombre
    son ranuras no usadas: part0 == part1 == 0)
  * 128 primeros tonos GM, 2 partiales por tono y 14 kits de bateria
  * ningun WAV mudo y ROM de ondas desenscramblada completa (3 bloques de 1 MB)

Solo lectura: no regenera ni modifica bancos. Uso:
  python Scripts/audit_sc55_coverage.py
"""
from __future__ import annotations

import collections
import io
import json
import pathlib
import sys
import wave
import zipfile

import extract_and_build_sc55_bank as sc

ROOT = pathlib.Path(__file__).resolve().parent.parent
BANK_DIR = ROOT / "WebUI" / "public" / "banks"
BANKS = (
    ("Roland_SC55_GM.abdbank", sc.ZIP_MKI, sc.MKI_WAVES, sc.MKI_CONTROL),
    ("Roland_SC55_MKII_GM.abdbank", sc.ZIP_MKII, sc.MKII_WAVES, sc.MKII_CONTROL),
)


def check_bank(bank_name, archive, wave_names, control_name):
    errors = []
    bank_path = BANK_DIR / bank_name
    if not bank_path.exists():
        return [f"falta {bank_path}"], {}

    with zipfile.ZipFile(str(archive)) as z:
        control = sc.parse_control_rom(z.read(control_name))
        chips = [z.read(n) for n in wave_names]

    expected_blocks = sum(len(c) // sc.CHIP_SIZE for c in chips)
    rom = sc.unscramble_wave_rom(chips)
    if len(rom) != expected_blocks * sc.CHIP_SIZE:
        errors.append(
            f"ROM de ondas: {len(rom)} B, esperados "
            f"{expected_blocks * sc.CHIP_SIZE} B ({expected_blocks} bloques)")

    with zipfile.ZipFile(str(bank_path)) as z:
        manifest = json.loads(z.read("manifest.json"))
        silent = []
        n_wav = 0
        for info in z.infolist():
            if not info.filename.endswith(".wav"):
                continue
            n_wav += 1
            with wave.open(io.BytesIO(z.read(info.filename))) as wf:
                pcm = wf.readframes(wf.getnframes())
            if not any(pcm):
                silent.append(info.filename)
    if silent:
        errors.append(f"{len(silent)} WAV mudos: {silent[:5]}")

    named = collections.Counter(
        i["name"].strip().lower()
        for i in control["instruments"] if i["name"].strip())
    tones = collections.Counter(
        t["name"].strip().lower() for t in manifest["tones"])
    if named != tones:
        missing = list((named - tones).elements())[:8]
        extra = list((tones - named).elements())[:8]
        errors.append(f"instrumentos: faltan {missing}, sobran {extra}")

    if len(manifest["tones"]) < 128:
        errors.append(f"solo {len(manifest['tones'])} tonos, se esperan >= 128")
    bad_gm = [t.get("name") for t in manifest["tones"][:128]
              if t.get("subBank") != "GM Capital"]
    if bad_gm:
        errors.append(f"{len(bad_gm)} de los 128 primeros tonos no son GM")

    bad_partials = sum(1 for t in manifest["tones"]
                       if len(t.get("partials", [])) != 2)
    if bad_partials:
        errors.append(f"{bad_partials} tonos sin 2 partiales")

    kits = len(manifest.get("drumKits", []))
    if kits != 14:
        errors.append(f"{kits} kits de bateria, se esperan 14")

    stats = {
        "instrumentos ROM con nombre": sum(
            1 for i in control["instruments"] if i["name"].strip()),
        "slots ROM vacios": sum(
            1 for i in control["instruments"] if not i["name"].strip()),
        "tonos": len(manifest["tones"]),
        "ondas": n_wav,
        "kits": kits,
        "bloques ROM": expected_blocks,
    }
    return errors, stats


def main():
    failed = False
    for bank_name, archive, wave_names, control_name in BANKS:
        errors, stats = check_bank(
            bank_name, archive, wave_names, control_name)
        print(f"=== {bank_name}")
        for key, value in stats.items():
            print(f"  {key}: {value}")
        if errors:
            failed = True
            for err in errors:
                print(f"  ERROR: {err}")
        else:
            print("  OK: cobertura completa, sin WAV mudos")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
