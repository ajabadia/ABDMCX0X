#!/usr/bin/env python3
"""Gate de limites de lineas del repo (ver DOCS/AUDITORIA_LIMITES_LINEAS.md).

Regla: C++ (.h/.hpp/.cpp) < 300 lineas; web (.ts/.tsx/.js/.jsx/.mjs/.cjs/.css/.html) < 200.
Llegar al limite ya falla. Un fichero sobre el limite solo pasa de una de estas dos formas:

  1. Banner documentado en sus 10 primeras lineas (waiver visible en el propio fichero):
       C++:  // LIMITE < 300 superado (AAAA-MM-DD). EXCEPCION|DEUDA: ...
       web:  * Line limit: < 200 (exception|debt AAAA-MM-DD - ...)
     EXCEPCION pasa siempre; DEUDA pasa salvo con --strict.
  2. Entrada en Scripts/line_limits_allowlist.txt (ruta<TAB>lineas) para ficheros con cambios en
     curso. El tope debe ser IGUAL a las lineas actuales: no hay holgura, asi que crecer o encoger
     obliga a editar el numero (un diff visible) o a dividir el fichero.

Salida: 0 = OK, 1 = violaciones. --list lista cada fichero sobre el limite y su estado.
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

CPP_EXTS = {".h", ".hpp", ".cpp"}
WEB_EXTS = {".ts", ".tsx", ".js", ".jsx", ".mjs", ".cjs", ".css", ".html"}
LIMITS = {"cpp": 300, "web": 200}

# Mismas exclusiones que DOCS/AUDITORIA_LIMITES_LINEAS.md (seccion 1).
SKIP_DIRS = {".git", ".codebase-memory", ".freebuff", "node_modules", "__pycache__"}
# Solo en esa ruta, no en cualquier punto. `WebUI/abdbank` es una copia vendorizada de una app de
# terceros (dexie, jszip, file-saver y su src/): no es codigo escrito a mano aqui, no esta rastreada por
# git (.gitignore:22) y sus 33 ficheros sobre el limite no son deuda de este repo.
SKIP_PATHS = ("WebUI/public/banks", "WebUI/dist", "WebUI/abdbank")
SKIP_ROOT_PREFIXES = ("build",)  # build/, build_headless/, build_* de la raiz

BANNER_WINDOW = 10  # el banner debe estar entre las primeras N lineas
CPP_BANNER = re.compile(
    r"//\s*L[IÍ]MITE\s*<\s*300\s+superado\s*\(\d{4}-\d{2}-\d{2}\)\.\s*"
    r"(?P<waiver>EXCEPCI[OÓ]N|DEUDA)"
)
WEB_BANNER = re.compile(r"Line limit:\s*<\s*200\s*\((?P<waiver>exception|debt)\b", re.IGNORECASE)

ALLOWLIST = ("Scripts", "line_limits_allowlist.txt")

EXCEPTION, DEBT, PINNED, FAIL = "excepcion", "deuda", "allowlist", "error"


def kind_of(path: Path) -> str | None:
    suffix = path.suffix.lower()
    if suffix in CPP_EXTS:
        return "cpp"
    if suffix in WEB_EXTS:
        return "web"
    return None


def read_lines(path: Path) -> list[str]:
    return path.read_text(encoding="utf-8", errors="replace").splitlines()


def iter_sources(root: Path):
    """Recorre el repo podando los directorios excluidos, sin descender en ellos."""
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = Path(dirpath).relative_to(root).as_posix()
        keep = []
        for name in sorted(dirnames):
            rel = name if rel_dir == "." else f"{rel_dir}/{name}"
            if name in SKIP_DIRS or rel_dir == "." and name.startswith(SKIP_ROOT_PREFIXES):
                continue
            if any(rel == skip or rel.startswith(f"{skip}/") for skip in SKIP_PATHS):
                continue
            keep.append(name)
        dirnames[:] = keep
        for name in sorted(filenames):
            if name.endswith(".gen.ts"):  # generado por Scripts/registry_generator.js
                continue
            path = Path(dirpath) / name
            if kind_of(path):
                yield path.relative_to(root).as_posix(), path


def banner_waiver(head: list[str], kind: str) -> str | None:
    """EXCEPTION/DEBT si la cabecera lleva el banner documentado, None si no."""
    match = (CPP_BANNER if kind == "cpp" else WEB_BANNER).search("\n".join(head))
    if not match:
        return None
    return DEBT if match.group("waiver").lower() in {"debt", "deuda"} else EXCEPTION


def load_allowlist(path: Path) -> dict[str, int]:
    entries: dict[str, int] = {}
    if not path.exists():
        return entries
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split()
        if len(fields) != 2 or not fields[1].isdigit():
            raise SystemExit(f"{path.name}:{number}: esperado '<ruta><TAB><lineas>', leido {raw!r}")
        if fields[0] in entries:
            raise SystemExit(f"{path.name}:{number}: entrada duplicada para {fields[0]}")
        entries[fields[0]] = int(fields[1])
    return entries


def classify(rel: str, content: list[str], allowlist: dict[str, int], strict: bool):
    """Estado del fichero (ya se sabe que llega al limite) y detalle si falla."""
    kind = kind_of(Path(rel))
    assert kind is not None
    waiver = banner_waiver(content[:BANNER_WINDOW], kind)
    if waiver == EXCEPTION:
        return EXCEPTION, ""
    if waiver == DEBT:
        if strict:
            return FAIL, "banner DEUDA y se ejecuta con --strict"
        return DEBT, ""
    if rel not in allowlist:
        return FAIL, "sin banner documentado ni entrada en el allowlist"
    cap = allowlist[rel]
    if len(content) == cap:
        return PINNED, ""
    return FAIL, (
        f"allowlist con tope {cap} y el fichero tiene {len(content)} lineas "
        f"({len(content) - cap:+d}); divide el fichero o ajusta el tope a proposito"
    )


def stale_entries(root: Path, allowlist: dict[str, int], scanned: set[str]) -> list[str]:
    """Entradas del allowlist que ya no justifican nada: se exigen todas validas."""
    problems = []
    for rel in sorted(allowlist):
        path = root / rel
        kind = kind_of(path)
        if not path.is_file():
            problems.append(f"allowlist: {rel} ya no existe; elimina la entrada")
        elif kind is None:
            problems.append(f"allowlist: {rel} no es un fuente que el gate analice; elimina la entrada")
        elif rel not in scanned:
            problems.append(f"allowlist: {rel} queda fuera del alcance del gate; elimina la entrada")
        else:
            content = read_lines(path)
            if len(content) < LIMITS[kind]:
                problems.append(f"allowlist: {rel} ya cumple el limite; elimina la entrada")
            elif banner_waiver(content[:BANNER_WINDOW], kind):
                problems.append(f"allowlist: {rel} ya tiene banner propio; elimina la entrada")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description="Gate de limites de lineas.")
    parser.add_argument("--strict", action="store_true",
                        help="tratar los banners DEUDA como errores")
    parser.add_argument("--list", action="store_true",
                        help="listar cada fichero sobre el limite y su estado")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[1]
    allowlist = load_allowlist(root.joinpath(*ALLOWLIST))

    rows: list[tuple[str, int, str, str]] = []  # (ruta, lineas, estado, detalle)
    scanned: set[str] = set()
    for rel, path in iter_sources(root):
        scanned.add(rel)
        content = read_lines(path)
        if len(content) < LIMITS[kind_of(path)]:
            continue
        state, detail = classify(rel, content, allowlist, args.strict)
        rows.append((rel, len(content), state, detail))

    problems = stale_entries(root, allowlist, scanned)
    counts = {state: sum(1 for row in rows if row[2] == state)
              for state in (FAIL, EXCEPTION, DEBT, PINNED)}

    print(f"Limites de lineas (C++ < {LIMITS['cpp']}, web < {LIMITS['web']})")
    print(f"  por encima: {len(rows)} | excepciones: {counts[EXCEPTION]} | "
          f"deuda anotada: {counts[DEBT]} | allowlist: {counts[PINNED]} | "
          f"errores: {counts[FAIL] + len(problems)}")

    if args.list:
        for rel, lines, state, _ in sorted(rows, key=lambda row: -row[1]):
            print(f"  {state:<9} {rel} ({lines})")

    for rel, lines, state, detail in rows:
        if state == FAIL:
            print(f"ERROR {rel} ({lines} lineas): {detail}", file=sys.stderr)
    for problem in problems:
        print(f"ERROR {problem}", file=sys.stderr)

    if counts[FAIL] or problems:
        print("Falla el gate de limites de lineas. Ver DOCS/AUDITORIA_LIMITES_LINEAS.md",
              file=sys.stderr)
        return 1

    if counts[DEBT]:
        print(f"  {counts[DEBT]} con banner DEUDA pasan; usa --strict para tratarlos como errores.")
    if counts[PINNED]:
        print(f"  {counts[PINNED]} ficheros bloqueados pasan con tope exacto en el allowlist.")
    print("OK  Sin violaciones.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
