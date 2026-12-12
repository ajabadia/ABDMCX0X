#!/usr/bin/env python3
"""Copy a WebUI dist/ tree to a destination, excluding any `banks/` directory.

The banks/ subtree holds ~8.7 GB of .abdbank assets that must never be
embedded into EmbeddedWebResources.gen.cpp. Banks are served from disk at
runtime via the McxLibraryService / McxBankManagerBridge RPC instead.
"""
import os
import sys
import shutil


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <src_dist_dir> <dst_embed_dir>", file=sys.stderr)
        return 2
    src = os.path.abspath(sys.argv[1])
    dst = os.path.abspath(sys.argv[2])
    if not os.path.isdir(src):
        print(f"source not found: {src}", file=sys.stderr)
        return 2

    skipped_banks = 0
    copied_files = 0
    for root, dirs, files in os.walk(src):
        # Drop any `banks` directory from traversal so its ~8.7 GB is never copied.
        dirs[:] = [d for d in dirs if d != "banks"]
        rel_root = os.path.relpath(root, src)
        dst_root = os.path.join(dst, rel_root) if rel_root != "." else dst
        os.makedirs(dst_root, exist_ok=True)
        for name in files:
            src_file = os.path.join(root, name)
            dst_file = os.path.join(dst_root, name)
            if os.path.abspath(src_file) == os.path.abspath(dst_file):
                continue
            if not os.path.exists(dst_file) or \
               os.path.getmtime(src_file) > os.path.getmtime(dst_file) or \
               os.path.getsize(src_file) != os.path.getsize(dst_file):
                shutil.copy2(src_file, dst_file)
                copied_files += 1

    print(f"[copy_webui_minus_banks] copied {copied_files} files, skipped banks/ "
          f"(embedded payload excludes banks/)", file=sys.stdout)
    return 0


if __name__ == "__main__":
    sys.exit(main())
