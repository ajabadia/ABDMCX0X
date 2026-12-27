#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Normaliza el manifest.json de .abdbank ya generados (activos y PENDING).

No regenera ni reescribe el audio: solo actualiza manifest.json dentro del ZIP,
manteniendo ZIP_STORED y el resto de entradas byte a byte.

Uso:
    python Scripts/normalize_abdbanks.py --check          # solo informa
    python Scripts/normalize_abdbanks.py                  # reescribe todos
    python Scripts/normalize_abdbanks.py --scope active   # solo activos
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import tempfile
import zipfile
from pathlib import Path

from abdbank_contract import contract_problems, normalize_manifest_text

PROJECT_ROOT = Path(__file__).resolve().parent.parent
BANK_DIR = PROJECT_ROOT / "WebUI" / "public" / "banks"


def bank_files(scope: str) -> list[Path]:
    active = sorted(BANK_DIR.glob("*.abdbank"))
    pending = sorted((Path(os.environ.get("ABDSYNTHS_BANKS_DIR") or (Path(__file__).resolve().parents[2] / "WORKING FOLDER")) / "_pending").glob("*.abdbank"))
    if scope == "active":
        return active
    if scope == "pending":
        return pending
    return active + pending


def process(path: Path, check_only: bool) -> tuple[bool, list[str]]:
    with zipfile.ZipFile(path) as zf:
        infos = zf.infolist()
        if "manifest.json" not in [i.filename for i in infos]:
            return False, ["sin manifest.json"]
        entries = [(i, zf.read(i.filename)) for i in infos]

    manifest_raw = next(data for info, data in entries if info.filename == "manifest.json")
    manifest = json.loads(manifest_raw.decode("utf-8"))
    wav_names = [info.filename for info, _ in entries if info.filename.lower().endswith(".wav")]

    before = contract_problems(manifest)
    normalized_text = normalize_manifest_text(
        manifest_raw.decode("utf-8"),
        filename=path.name,
        wav_names=wav_names,
    )
    after_manifest = json.loads(normalized_text)
    after = contract_problems(after_manifest)
    if after:
        return False, before + ["post-normalizacion: " + "; ".join(after)]

    if check_only:
        return bool(before), before

    if normalized_text.encode("utf-8") == manifest_raw:
        return False, before

    fd, tmp_name = tempfile.mkstemp(prefix=path.stem + "_", suffix=".abdbank", dir=str(path.parent))
    os.close(fd)
    tmp = Path(tmp_name)
    try:
        with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_STORED) as zf:
            for info, data in entries:
                out = normalized_text.encode("utf-8") if info.filename == "manifest.json" else data
                zf.writestr(info.filename, out)
        os.replace(tmp, path)
    finally:
        if tmp.exists():
            tmp.unlink()
    return bool(before), before


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="no escribe, solo informa")
    parser.add_argument("--scope", choices=("all", "active", "pending"), default="all")
    args = parser.parse_args()

    files = bank_files(args.scope)
    changed = 0
    failed = []
    for path in files:
        did_change, problems = process(path, args.check)
        if did_change:
            changed += 1
            verb = "DESVIACIONES" if args.check else "normalizado"
            print(f"{verb} {path.relative_to(BANK_DIR)}: {'; '.join(problems[:6])}")
        if problems and not did_change:
            failed.append((path.name, problems))

    print(f"{'chequeados' if args.check else 'normalizados'}: {changed}/{len(files)}")
    for name, problems in failed:
        print(f"  FALLO {name}: {problems[:6]}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
