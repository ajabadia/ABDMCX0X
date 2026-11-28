#!/usr/bin/env python3
"""Gate de limites de lineas del repo (ver DOCS/AUDITORIA_LIMITES_LINEAS.md).

Regla: C++ (.h/.hpp/.cpp) < 300 lineas; web (.ts/.tsx/.js/.jsx/.mjs/.cjs/.css/.html) < 200.
Un fichero por encima solo pasa si esta justificado de una de estas dos formas:

  1. Banner documentado en sus primeras lineas:
       C++:  // LIMITE < 300 superado (AAAA-MM-DD). EXCEPCION|DEUDA: ...
       web:  * Line limit: < 200 (exception|debt AAAA-MM-DD - ...)
  2. Entrada en Scripts/line_limits_allowlist.txt con su tope actual, para ficheros con cambios
     en curso que aun no se pueden anotar. Si el fichero crece por encima del tope, el gate falla:
     hay que dividir o actualizar el tope (visible en el diff).

Salida: 0 = OK, 1 = violaciones. `--strict` tambien falla con los banners DEUDA (solo pasan las
excepciones). `--list` imprime todos los ficheros por encima del limite.
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

CPP_EXTS = {".h", ".hpp", ".cpp"}
WEB_EXTS = {".ts", ".tsx", ".js", ".jsx", ".mjs", ".cjs", ".css", ".html"}
LIMIT_CPP = 300
LIMIT_WEB = 200

# Mismas exclusiones que DOCS/AUDITORIA_LIMITES_LINEAS.md (seccion 1 y comando de la seccion 2).
SKIP_DIRS = {
    ".git", ".codebase-memory", ".freebuff", "node_modules", "__pycache__",
}
# Directorios ignorados solo en una ruta concreta (no en cualquier punto del arbol).
SKIP_RELATIVE_PREFIXES = ("WebUI/public/banks", "WebUI/dist")
# Directorios de build en la raiz del repo (build/, build_headless/, build_*...).
SKIP_ROOT_DIR_PREFIXES = ("build",)

BANNER_WINDOW = 10  # el banner debe estar en las primeras N lineas
CPP_BANNER = re.compile(
    r"^\s*//\s*L[IÍ]MITE\s*<\s*300\s+superado\s*\(\d{4}-\d{2}-\d{2}\)\.\s*(EXCEPCI[OÓ]N|DEUDA)",
    re.MULTILINE,
)
WEB_BANNER = re.compile(r"Line limit:\s*<\s*200\s*\((exception|debt)\b", re.IGNORECASE)

EXCEPTION = "EXCEPTION"
DEBT = "DEBT"


def kind_of(path: Path) -> str | None:
    suffix = path.suffix.lower()
    if suffix in CPP_EXTS:
        return "cpp"
    if suffix in WEB_EXTS:
        return "web"
    return None


def limit_of(kind: str) -> int:
    return LIMIT_CPP if kind == "cpp" else LIMIT_WEB


def read_text(path: Path) -> str:
    return path.read_bytes().decode("utf-8", errors="replace")


def banner_status(path: Path, kind: str) -> str | None:
    head = "\n".join(read_text(path).splitlines()[:BANNER_WINDOW])
    if kind == "cpp":
        match = CPP_BANNER.search(head)
        if not match:
            return None
        return EXCEPTION if match.group(1).startswith("EXCEPCI") else DEBT
    match = WEB_BANNER.search(head)
    if not match:
        return None
    return EXCEPTION if match.group(1).lower() == "exception" else DEBT


def iter_sources(root: Path):
    """Recorre el repo podando directorios ignorados (node_modules, build... sin descender)."""
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = Path(dirpath).relative_to(root).as_posix()
        keep = []
        for name in sorted(dirnames):
            if name in SKIP_DIRS:
                continue
            rel = name if rel_dir == "." else rel_dir + "/" + name
            if any(rel == prefix or rel.startswith(prefix + "/")
                   for prefix in SKIP_RELATIVE_PREFIXES):
                continue
            if rel_dir == "." and name.startswith(SKIP_ROOT_DIR_PREFIXES):
                continue
            keep.append(name)
        dirnames[:] = keep
        for name in sorted(filenames):
            path = Path(dirpath) / name
            rel_posix = path.relative_to(root).as_posix()
            if name.endswith(".gen.ts"):
                continue  # generado por Scripts/registry_generator.js
            if kind_of(path):
                yield rel_posix, path


def load_allowlist(allowlist_path: Path) -> dict[str, int]:
    entries: dict[str, int] = {}
    if not allowlist_path.exists():
        return entries
    for raw in read_text(allowlist_path).splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split()
        if len(fields) < 2 or not fields[1].isdigit():
            raise SystemExit(f"allowlist invalida (esperado: ruta<TAB>tope): {raw!r}")
        entries[fields[0]] = int(fields[1])
    return entries


def main() -> int:
    parser = argparse.ArgumentParser(description="Gate de limites de lineas.")
    parser.add_argument("--root", default=str(Path(__file__).resolve().parent.parent),
                        help="raiz del repo (por defecto, el padre de Scripts/)")
    parser.add_argument("--allowlist", default=None,
                        help="ruta del allowlist (por defecto, <root>/Scripts/line_limits_allowlist.txt)")
    parser.add_argument("--strict", action="store_true",
                        help="tratar los banners DEUDA como errores")
    parser.add_argument("--list", action="store_true",
                        help="listar todos los ficheros por encima del limite")
    args = parser.parse_args()

    root = Path(args.root).resolve()
    allowlist_path = Path(args.allowlist) if args.allowlist else root / "Scripts/line_limits_allowlist.txt"
    allowlist = load_allowlist(allowlist_path)

    errors: list[str] = []
    exceptions: list[str] = []
    debts: list[str] = []
    pinned: list[str] = []
    over: list[tuple[str, int, int]] = []

    for rel, path in iter_sources(root):
        kind = kind_of(path)
        assert kind is not None
        limit = limit_of(kind)
        lines = len(read_text(path).splitlines())
        if lines < limit:
            continue
        over.append((rel, lines, limit))

        status = banner_status(path, kind)
        if status == EXCEPTION:
            exceptions.append(f"{rel} ({lines})")
            continue
        if status == DEBT:
            if args.strict:
                errors.append(f"{rel} ({lines} lineas): banner DEUDA y se ejecuta con --strict")
            else:
                debts.append(f"{rel} ({lines})")
            continue

        if rel in allowlist:
            max_lines = allowlist[rel]
            if lines <= max_lines:
                pinned.append(f"{rel} ({lines} <= {max_lines})")
            else:
                errors.append(
                    f"{rel} ({lines} lineas): supera su tope de allowlist ({max_lines}); "
                    "divide el fichero o actualiza el tope a proposito"
                )
            continue

        errors.append(
            f"{rel} ({lines} lineas, limite {limit}): sin banner documentado "
            "ni entrada en Scripts/line_limits_allowlist.txt"
        )

    for rel in sorted(allowlist):
        path = root / rel
        if not path.exists():
            errors.append(f"allowlist: la ruta ya no existe ({rel}); elimina la entrada")
            continue
        kind = kind_of(path)
        if kind is None:
            continue
        if len(read_text(path).splitlines()) < limit_of(kind):
            errors.append(
                f"allowlist: {rel} ya cumple el limite; elimina la entrada del allowlist"
            )

    print(f"Limites de lineas (C++ < {LIMIT_CPP}, web < {LIMIT_WEB})")
    print(f"  por encima: {len(over)} | excepciones: {len(exceptions)} | "
          f"deuda anotada: {len(debts)} | allowlist: {len(pinned)} | errores: {len(errors)}")

    if args.list:
        for rel, lines, limit in over:
            print(f"  - {rel} ({lines}/{limit})")
        for rel in exceptions:
            print(f"  E {rel}")
        for rel in debts:
            print(f"  D {rel}")
        for rel in pinned:
            print(f"  A {rel}")

    if errors:
        for message in errors:
            print(f"ERROR {message}", file=sys.stderr)
        print("Falla el gate de limites de lineas. Ver DOCS/AUDITORIA_LIMITES_LINEAS.md", file=sys.stderr)
        return 1

    if debts and not args.strict:
        print(f"  {len(debts)} con banner DEUDA pasan; usa --strict para tratarlos como errores.")
    if pinned:
        print(f"  {len(pinned)} ficheros bloqueados pasan con tope fijado en el allowlist.")
    print("OK  Sin violaciones.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
