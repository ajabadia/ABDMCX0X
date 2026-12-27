import os
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Embebe caratulas cuadradas en los .abdbank ya generados.

Uso:
  python Scripts/add_bank_covers.py --check [--scope all|active|pending]
  python Scripts/add_bank_covers.py [--scope all|active|pending] [--force]

Solo reemplaza manifest.json; las muestras WAV se copian byte a byte y el ZIP
sigue siendo ZIP_STORED con manifest.json como primera entrada.
"""
from __future__ import annotations

import argparse
import json
import shutil
import zipfile
from pathlib import Path

from bank_covers import cover_ok, embed_cover, make_cover_data_url

PROJECT_ROOT = Path(__file__).resolve().parent.parent
BANK_DIR = PROJECT_ROOT / "WebUI" / "public" / "banks"
PENDING_DIR = Path(os.environ.get("ABDSYNTHS_BANKS_DIR") or (Path(__file__).resolve().parents[2] / "WORKING FOLDER")) / "_pending"


def banks_for(scope: str) -> list[Path]:
    if scope == "active":
        return sorted(BANK_DIR.glob("*.abdbank"))
    if scope == "pending":
        return sorted(PENDING_DIR.glob("*.abdbank"))
    return sorted(BANK_DIR.glob("*.abdbank")) + sorted(PENDING_DIR.glob("*.abdbank"))


def has_cover(manifest: dict) -> bool:
    if not cover_ok(manifest.get("coverWebpDataUrl")):
        return False
    return all(cover_ok(k.get("coverWebpDataUrl"))
               for k in manifest.get("drumKits", []) or [] if isinstance(k, dict))


def rewrite_bank(path: Path, force: bool = False) -> bool:
    with zipfile.ZipFile(path) as zf:
        infos = [(info, zf.read(info.filename)) for info in zf.infolist()]
    if not infos or infos[0][0].filename != "manifest.json":
        raise RuntimeError(f"manifest.json no es la primera entrada en {path.name}")
    manifest = json.loads(infos[0][1].decode("utf-8"))
    if has_cover(manifest) and not force:
        return False

    wav_blobs = [blob for info, blob in infos if info.filename.lower().endswith(".wav")]
    category = 9 if "fx" in str(manifest.get("bankId", "")).lower() or "hits" in str(manifest.get("bankId", "")).lower() else 8
    data_url = make_cover_data_url(wav_blobs, manifest.get("bankName", path.stem), category)
    if not cover_ok(data_url):
        raise RuntimeError(f"caratula no valida para {path.name}")
    embed_cover(manifest, data_url)
    new_manifest = json.dumps(manifest, ensure_ascii=False, separators=(",", ":")).encode("utf-8")

    tmp = path.with_suffix(".abdbank.tmp")
    with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_STORED) as zf:
        zf.writestr("manifest.json", new_manifest)
        for info, blob in infos[1:]:
            zf.writestr(info.filename, blob)
    try:
        tmp.replace(path)
    except PermissionError:
        # Algunos entornos Windows mantienen un handle sobre el destino y
        # rechazan os.replace; escribir el contenido inplace es equivalente.
        with tmp.open("rb") as src, path.open("wb") as dst:
            shutil.copyfileobj(src, dst)
        tmp.unlink()
    return True


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--scope", choices=("all", "active", "pending"), default="all")
    args = parser.parse_args()

    files = banks_for(args.scope)
    changed = 0
    for path in files:
        if args.check:
            with zipfile.ZipFile(path) as zf:
                manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
            if not has_cover(manifest):
                changed += 1
                print("sin caratula:", path.relative_to(BANK_DIR))
        else:
            if rewrite_bank(path, force=args.force):
                changed += 1
                print("caratula anadida:", path.relative_to(BANK_DIR))
    verb = "sin caratula" if args.check else "caratula anadida"
    print(f"{verb}: {changed}/{len(files)}")


if __name__ == "__main__":
    main()
