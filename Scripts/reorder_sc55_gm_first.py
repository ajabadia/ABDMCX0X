import os
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Reordena los tonos de los bancos SC-55 activos para que los 128 GM queden
primeros (requisito "128 GM first"), sin tocar ningun WAV ni ningun tono.

Escribe candidatos en WORKING FOLDER/_pending/*.gmfirst.abdbank para QA;
no promociona ni modifica los bancos activos. Uso:
  python Scripts/reorder_sc55_gm_first.py
"""
from __future__ import annotations

import json
import pathlib
import sys
import zipfile

BANK_DIR = pathlib.Path(__file__).resolve().parent.parent / "WebUI" / "public" / "banks"
PENDING = Path(os.environ.get("ABDSYNTHS_BANKS_DIR") or (Path(__file__).resolve().parents[2] / "WORKING FOLDER")) / "_pending"
BANKS = ("Roland_SC55_GM.abdbank", "Roland_SC55_MKII_GM.abdbank")
GM_SUBBANK = "GM Capital"


def build(src: pathlib.Path, dst: pathlib.Path) -> dict:
    with zipfile.ZipFile(str(src)) as zin:
        entries = [(info, zin.read(info.filename)) for info in zin.infolist()]

    manifest_entry = next((info, data) for info, data in entries
                          if info.filename == "manifest.json")
    manifest = json.loads(manifest_entry[1].decode("utf-8"))
    tones = manifest.get("tones", [])
    gm = [t for t in tones if t.get("subBank") == GM_SUBBANK]
    rest = [t for t in tones if t.get("subBank") != GM_SUBBANK]
    if len(gm) != 128:
        raise RuntimeError(f"{src.name}: {len(gm)} tonos GM, se esperan 128")
    manifest["tones"] = gm + rest
    new_manifest = json.dumps(
        manifest, ensure_ascii=False, separators=(",", ":")).encode("utf-8")

    PENDING.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(str(dst), "w", compression=zipfile.ZIP_STORED) as zout:
        for info, data in entries:
            if info.filename == "manifest.json":
                data = new_manifest
            zout.writestr(info, data)

    return {
        "tonos": len(tones),
        "GM primeros": sum(
            1 for t in manifest["tones"][:128]
            if t.get("subBank") == GM_SUBBANK),
        "kits": len(manifest.get("drumKits", [])),
        "partiales2": all(len(t.get("partials", [])) == 2
                          for t in manifest["tones"]),
    }


def main() -> int:
    for name in BANKS:
        src = BANK_DIR / name
        dst = PENDING / name.replace(".abdbank", ".gmfirst.abdbank")
        if not src.exists():
            print(f"ERROR: falta {src}", file=sys.stderr)
            return 2
        stats = build(src, dst)
        print(f"{dst.name}: {stats}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
