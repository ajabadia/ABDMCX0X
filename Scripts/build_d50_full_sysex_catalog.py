#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Scripts/build_d50_full_sysex_catalog.py
=======================================
Procesa toda la colección Roland D-50 / D-550 (.syx / .d50, incluidas las entradas de .zip)
y sus carátulas escaneadas, y genera el catálogo completo en
WebUI/public/banks/d50/ (bancos .syx deduplicados + index.json + carátulas .webp).

Replica la lógica de parseD50SyxBuffer de
ABDShared/Components/SynthEngines/LinearArithmetic/la50SysexCodec.js.
"""
from __future__ import annotations

import hashlib
import json
import re
import zipfile
from pathlib import Path

from PIL import Image

ROOT = Path(r"D:\desarrollos\ABDSynths\ABDMCX0X")
SRC_ROOT = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\D-50\banks docs\Roland D50")
ZIP_ROOT = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\D-50\banks docs\00_D50_SysEx_y_bancos")
IMG_ROOT = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\D-50\banks docs\02_Imagenes_y_escaneos")
OUT_DIR = ROOT / "WebUI" / "public" / "banks" / "d50"
COVERS_DIR = OUT_DIR / "covers"
INDEX_PATH = OUT_DIR / "index.json"

D50_NAME_CHARS = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-"
assert len(D50_NAME_CHARS) == 64, len(D50_NAME_CHARS)


def decode_d50_string(b: bytes, start: int, length: int) -> str:
    out = []
    for i in range(length):
        v = (b[start + i] if start + i < len(b) else 0) & 63
        out.append(D50_NAME_CHARS[v] if v < len(D50_NAME_CHARS) else " ")
    return "".join(out).rstrip()


def dt1_checksum(data: bytes, start: int, length: int) -> int:
    return (128 - (sum(data[start:start + length]) % 128)) & 0x7F


def parse_d50_syx_buffer(raw: bytes):
    """Replica de parseD50SyxBuffer (la50SysexCodec.js).

    Devuelve lista de dicts {index, name, rawBytes(448 B)}.
    """
    if not raw:
        return []
    patches = []

    # Caso 1: mensajes DT1 (F0 41 xx 14 12 addrM addrL addrL ... F7).
    if raw[0] == 0xF0:
        bank = bytearray(64 * 448)
        touched = bytearray(64)
        temp = bytearray(448)
        has_temp = False
        n = len(raw)
        i = 0
        while i < n:
            if raw[i] != 0xF0:
                i += 1
                continue
            j = i + 1
            while j < n and raw[j] != 0xF7:
                j += 1
            if j >= n:
                break
            mlen = j - i + 1
            if (mlen >= 11 and raw[i + 1] == 0x41 and raw[i + 3] == 0x14
                    and raw[i + 4] == 0x12):
                if raw[i + mlen - 2] == dt1_checksum(raw, i + 5, mlen - 7):
                    addr = ((raw[i + 5] & 0x7F) << 14) | ((raw[i + 6] & 0x7F) << 7) | (raw[i + 7] & 0x7F)
                    plen = mlen - 10
                    if addr >= 0x8000:
                        rel = addr - 0x8000
                        for k in range(plen):
                            if rel + k < len(bank):
                                bank[rel + k] = raw[i + 8 + k] & 0x7F
                                touched[(rel + k) // 448] = 1
                    elif addr < 448:
                        for k in range(plen):
                            if addr + k < 448:
                                temp[addr + k] = raw[i + 8 + k] & 0x7F
                                has_temp = True
            i = j + 1
        for s in range(64):
            if not touched[s]:
                continue
            sl = bytes(bank[s * 448:(s + 1) * 448])
            patches.append({"index": s, "name": decode_d50_string(sl, 384, 18), "rawBytes": sl})
        if not patches and has_temp:
            patches.append({"index": 0, "name": decode_d50_string(temp, 384, 18), "rawBytes": bytes(temp)})
        return patches

    # Caso 2: volcado crudo 448-alineado (o .D50 sin cabecera F0).
    if len(raw) >= 448 and len(raw) % 448 == 0:
        for s in range(min(64, len(raw) // 448)):
            sl = raw[s * 448:(s + 1) * 448]
            patches.append({"index": s, "name": decode_d50_string(sl, 384, 18), "rawBytes": sl})
        return patches

    # Caso 3: .D50 con cabecera (offset + 64 x 448 B): probar bloque al inicio y al final.
    if len(raw) >= 28672:
        best = []
        best_valid = -1
        for region in (raw[:28672], raw[-28672:]):
            cand = []
            for s in range(64):
                sl = region[s * 448:(s + 1) * 448]
                cand.append({"index": s, "name": decode_d50_string(sl, 384, 18), "rawBytes": sl})
            valid = sum(1 for c in cand if is_valid_name(c["name"]))
            if valid > best_valid:
                best_valid = valid
                best = cand
        return best

    return patches


def is_valid_name(nm: str) -> bool:
    nm = (nm or "").strip()
    return bool(nm) and bool(re.search(r"[A-Za-z0-9]", nm))


def slugify(name: str) -> str:
    s = re.sub(r"[^a-z0-9]+", "_", (name or "").strip().lower()).strip("_")
    return s or "bank"


def infer_author(path: Path, kind: str) -> str:
    if kind == "zip":
        return ""
    for base in (SRC_ROOT, ZIP_ROOT):
        try:
            rel = path.relative_to(base)
        except ValueError:
            continue
        parts = rel.parts
        if len(parts) >= 2:
            return parts[0]
        return ""
    return ""


def iter_sources():
    for p in SRC_ROOT.rglob("*"):
        if p.is_file() and p.suffix.lower() in (".syx", ".d50"):
            yield p, "dir"
    for p in ZIP_ROOT.rglob("*"):
        if not p.is_file():
            continue
        if p.suffix.lower() in (".syx", ".d50"):
            yield p, "dir"
        elif p.suffix.lower() == ".zip":
            yield p, "zip"


def read_source(path: Path, kind: str):
    """Devuelve lista de bancos candidatos ({path, entry, kind, patches}) del archivo."""
    results = []
    if kind == "zip":
        try:
            with zipfile.ZipFile(path) as zf:
                for info in zf.infolist():
                    if info.is_dir():
                        continue
                    if Path(info.filename).suffix.lower() not in (".syx", ".d50"):
                        continue
                    data = zf.read(info)
                    patches = [p for p in parse_d50_syx_buffer(data) if is_valid_name(p["name"])]
                    if not patches:
                        continue
                    results.append({"path": path, "entry": info.filename, "kind": "zip",
                                    "patches": patches})
        except Exception as exc:  # noqa: BLE001
            print(f"  [skip zip {path.name}: {exc}]")
        return results

    data = path.read_bytes()
    patches = [p for p in parse_d50_syx_buffer(data) if is_valid_name(p["name"])]
    if not patches:
        return []
    return [{"path": path, "entry": None, "kind": "dir", "patches": patches}]


def is_pnd50_source(rec: dict) -> bool:
    """True si el archivo de origen se llama PND50-00 / PN-D50-00 (cualquier separador)."""
    label = re.sub(r"[^a-z0-9]", "", f"{rec['path'].name} {rec.get('entry') or ''}".lower())
    return "pnd5000" in label


def is_pnd50(rec: dict) -> bool:
    return is_pnd50_source(rec)


def build_images():
    imgs = []
    for p in IMG_ROOT.rglob("*"):
        if p.is_file() and p.suffix.lower() in (".jpg", ".jpeg", ".png", ".gif", ".webp"):
            imgs.append((p.stem.lower(), p))
    return imgs


def pick_cover(author: str, name: str, imgs, label: str = ""):
    """Devuelve el stem de la imagen de carátula (sin extensión) o None.

    `label` es el nombre del archivo de origen (.syx/.d50 o entrada de zip),
    usado para reconocer las tarjetas PN-D50-00..04 por nombre de fichero.
    """
    text = f"{author} {name} {label}".lower()
    compact = re.sub(r"[^a-z0-9]", "", text)
    text_nosym = re.sub(r"[^a-z0-9\s]", " ", text)

    mm = re.search(r"pnd50([0-4]{1,2})", compact)
    if mm:
        return f"pn-d50-{mm.group(1)}"

    if "bo tomlyn" in text:
        if "top 40" in text:
            return "botomlyn_top40"
        if "pro 3" in text or "pro3" in text:
            return "botomlyn_pro3"
        if "pro 2" in text or "pro2" in text:
            return "botomlyn_pro2"
        if "pro 1" in text or "pro1" in text:
            return "botomlyn_pro1"
        return "botomlyn_pro1"

    if "valhala" in text:
        kmap = {"analog": "valhala_analog", "analogue": "valhala_analog",
                "classic": "valhala_classic1", "d-50": "valhala_d-501",
                "digital": "valhala_digital", "fx": "valhala_fx",
                "new age": "valhala_newage", "orchestral": "valhala_orchestral",
                "pcm": "valhala_pcm", "screamin": "valhala_screaminb3",
                "theater": "valhala_theater", "top 40": "valhala_top40"}
        for k, v in kmap.items():
            if k in text:
                return v
        return "valhala_analog"

    if "cesium" in text:
        kmap = {"analog": "cesium_analog", "nuage": "cesium_nuage",
                "orchestral": "cesium_orchestral", "top 40": "cesium_top40"}
        for k, v in kmap.items():
            if k in text:
                return v
        return "cesium"

    if "voice crystal" in text:
        m = re.search(r"voicecrystal\s*([1-6])", text_nosym)
        return f"voicecrystal{m.group(1)}" if m else "voicecrystal1"

    if "patchpro" in text:
        m = re.search(r"patchpro\s*([1-4])", text_nosym)
        return f"patchpro{m.group(1)}" if m else "patchpro1"

    if "patchworks" in text:
        m = re.search(r"patchworks\s*spectrum\s*([1-3])", text_nosym)
        return f"patchworks_spectrum{m.group(1)}" if m else "patchworks_spectrum1"

    if "synthware" in text:
        m = re.search(r"synthware\s*([1-3])", text_nosym)
        return f"synthware{m.group(1)}" if m else "synthware1"

    if "rittor" in text:
        if "501" in text:
            return "rittor_kv-501"
        if "502" in text:
            return "rittor_kv-502"
        return "rittor_kv-501"

    if "beachtown" in text:
        return "beachtown"
    if "best choice" in text:
        return "best_choice"
    if "bobby" in text:
        return "bobby_cards"
    if "eltekon" in text:
        return "eltekon"
    if "emc" in text:
        return "emc"
    if "hotop" in text or "michael hotop" in text or text.startswith("ark"):
        return "hotop1"
    if "ksre" in text:
        return "ksre"

    # Fallback: puntuación por coincidencia de tokens con el nombre de archivo de imagen.
    best, best_score = None, 0
    tokens = [t for t in re.split(r"[^a-z0-9]+", text) if len(t) >= 3]
    for stem, _ in imgs:
        score = sum(1 for t in tokens if t in stem)
        if score > best_score:
            best_score, best = score, stem
    return best if best_score >= 1 else None


def convert_cover(src_path: Path, out_stem: str) -> Path:
    out_path = COVERS_DIR / f"{out_stem}.webp"
    if out_path.exists():
        return out_path
    img = Image.open(src_path).convert("RGB")
    img.thumbnail((256, 256), Image.LANCZOS)
    img.save(out_path, "WEBP", quality=82)
    return out_path


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    COVERS_DIR.mkdir(parents=True, exist_ok=True)
    for f in COVERS_DIR.glob("*.webp"):
        f.unlink()

    imgs = build_images()
    print(f"Imágenes de carátula indexadas: {len(imgs)}")

    records = []
    scanned = 0
    for path, kind in iter_sources():
        scanned += 1
        for cand in read_source(path, kind):
            patches = sorted(cand["patches"], key=lambda p: p["index"])
            bank_bytes = b"".join(p["rawBytes"] for p in patches)
            rec = {
                "hash": hashlib.sha256(bank_bytes).hexdigest(),
                "path": path,
                "entry": cand.get("entry"),
                "kind": kind,
                "author": infer_author(path, kind),
                "display_name": patches[0]["name"],
                "count": len(patches),
                "patches": patches,
                "bank_bytes": bank_bytes,
            }
            records.append(rec)

    print(f"Archivos escaneados: {scanned}, bancos con parche válido: {len(records)}")

    # Deduplicar por SHA-256 del bloque de parches decodificado.
    groups = {}
    for r in records:
        groups.setdefault(r["hash"], []).append(r)

    def rep_score(r):
        return (- (1 if r["author"] else 0),
                - (1 if is_valid_name(r["display_name"]) else 0),
                -len(r["display_name"]), str(r["path"]))

    chosen = []
    for members in groups.values():
        members.sort(key=rep_score)
        chosen.append(members[0])

    # Elevar explícitamente PND50-00 (el archivo fuente llamado PND50-00 / PN-D50-00)
    # como primer elemento del catálogo, independientemente de qué representante
    # eligió la deduplicación para ese mismo hash de parches.
    pnd50_candidates = [r for r in records if is_pnd50_source(r)]
    pnd50_rec = None
    if pnd50_candidates:
        pnd50_candidates.sort(key=rep_score)
        pnd50_rec = pnd50_candidates[0]
        # Evitar que el mismo banco aparezca dos veces (como representante dedup y como PND50-00).
        chosen = [r for r in chosen if r["hash"] != pnd50_rec["hash"]]

    rest = chosen
    rest.sort(key=lambda r: (r["author"].lower(), r["display_name"].lower()))
    ordered = ([pnd50_rec] if pnd50_rec is not None else []) + rest

    used_slugs = {}
    entries = []
    covers_written = []
    for r in ordered:
        if is_pnd50(r):
            bid = "pnd50_00"
            fname = "PND50-00.syx"
        else:
            base = slugify(r["display_name"])
            bid = base
            fname = f"{base}.syx"
            if bid in used_slugs:
                used_slugs[bid] += 1
                bid = f"{base}_{used_slugs[bid]}"
                fname = f"{bid}.syx"
            else:
                used_slugs[bid] = 1

        # Guardar banco .syx (bloques de parche decodificados, N x 448 B).
        (OUT_DIR / fname).write_bytes(r["bank_bytes"])

        # Carátula.
        src_label = f"{r['path'].name} {r.get('entry') or ''}"
        cover_stem = pick_cover(r["author"], r["display_name"], imgs, label=src_label)
        cover_url = None
        if cover_stem:
            # Verificar que la imagen origen existe antes de convertir.
            src = next((p for s, p in imgs if s == cover_stem), None)
            if src is not None:
                convert_cover(src, cover_stem)
                cover_url = f"/banks/d50/covers/{cover_stem}.webp"
                covers_written.append(cover_stem)

        first3 = ", ".join(p["name"] for p in r["patches"][:3] if p["name"])
        desc = (f"{r['author'] or 'Desconocido'} D-50 ({r['count']} parches). "
                f"Primeros: {first3}." if first3 else f"{r['author'] or 'Desconocido'} D-50 ({r['count']} parches).")

        entries.append({
            "id": bid,
            "name": r["display_name"],
            "filename": fname,
            "author": r["author"] or "Roland",
            "count": r["count"],
            "description": desc,
        })
        if cover_url:
            entries[-1]["coverUrl"] = cover_url

    INDEX_PATH.write_text(json.dumps(entries, ensure_ascii=False, indent=2), encoding="utf-8")

    print(f"Bancos únicos en catálogo: {len(entries)}")
    print(f"Carátulas generadas: {len(covers_written)}")
    print(f"Salida: {OUT_DIR}")
    print(f"Índice: {INDEX_PATH}")


if __name__ == "__main__":
    main()
