"""Migra los metadatos de los bancos en WORKING FOLDER/_pending al nuevo estandar.
Asigna bankProfile ('drum_kit' | 'pcm_multisample' | 'rompler_patch') y compatibleEngines.
Conserva el formato ZIP_STORED (sin compresion) para compatibilidad con streaming y memory mapping de PCM.
"""
from __future__ import annotations

import glob
import json
import os
import shutil
import tempfile
import time
import zipfile
from pathlib import Path

PENDING_DIR = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING"

PCM_MULTISAMPLE_STEMS = {
    "roland_d50",
    "roland_u110_u220",
    "emu_proteus1_xr",
    "kawai_gmega",
    "kawai_k1",
}


def classify_bank(fname: str, manifest: dict) -> tuple[str, list[str]]:
    stem = fname.lower().replace(".abdbank", "")
    base_stem = stem.split(".")[0]
    tones = len(manifest.get("tones", []))
    kits = len(manifest.get("drumKits", []))

    if "ry30" in stem:
        return "drum_kit", ["structured_rompler"]
    if tones == 0 and kits > 0:
        return "drum_kit", ["structured_rompler"]
    if base_stem in PCM_MULTISAMPLE_STEMS:
        return "pcm_multisample", ["structured_rompler", "emax_synth"]
    return "rompler_patch", ["structured_rompler"]


def migrate_all():
    files = sorted(glob.glob(str(PENDING_DIR / "*.abdbank")))
    print(f"Encontrados {len(files)} archivos .abdbank en {PENDING_DIR}")

    t0 = time.time()
    updated_count = 0
    stats = {}

    for path_str in files:
        p = Path(path_str)
        fname = p.name

        with zipfile.ZipFile(p, "r") as zin:
            if "manifest.json" not in zin.namelist():
                print(f"AVISO: {fname} no contiene manifest.json")
                continue

            manifest = json.loads(zin.read("manifest.json").decode("utf-8"))
            profile, compat = classify_bank(fname, manifest)
            manifest["bankProfile"] = profile
            manifest["compatibleEngines"] = compat
            stats[profile] = stats.get(profile, 0) + 1

            # Escribir a un archivo temporal preservando ZIP_STORED
            fd, tmp = tempfile.mkstemp(suffix=".abdbank", dir=p.parent)
            os.close(fd)
            try:
                with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_STORED) as zout:
                    for info in zin.infolist():
                        if info.filename == "manifest.json":
                            data = json.dumps(manifest, ensure_ascii=False, indent=2).encode("utf-8")
                        else:
                            data = zin.read(info.filename)
                        zout.writestr(info.filename, data, compress_type=zipfile.ZIP_STORED)
                shutil.move(tmp, p)
                updated_count += 1
            except Exception as e:
                if os.path.exists(tmp):
                    os.remove(tmp)
                print(f"Error actualizando {fname}: {e}")
                raise

        if updated_count % 50 == 0:
            print(f"  Procesados {updated_count}/{len(files)} bancos...")

    elapsed = time.time() - t0
    print(f"\nFinalizado con exito en {elapsed:.2f}s:")
    print(f"Total bancos actualizados: {updated_count}")
    for k, v in stats.items():
        print(f"  - {k}: {v}")


if __name__ == "__main__":
    migrate_all()
