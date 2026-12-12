#!/usr/bin/env python3
"""Offline extractor of Access Virus B (4.9) & C (6.6) factory ROM banks to standard .syx."""

from pathlib import Path

BANK_OFFSETS = [
    ("C", 0x50000, 2),
    ("D", 0x58000, 3),
    ("E", 0x60000, 4),
    ("F", 0x68000, 5),
    ("G", 0x70000, 6),
    ("H", 0x78000, 7),
]

ROMS = [
    (
        "VirusB_4v9",
        "VirusB",
        Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\Access Virus B (am29f040b_4v9)\Access Virus B (am29f040b_4v9)\Access Virus B (am29f040b_4v9).BIN"),
    ),
    (
        "VirusC_6v6",
        "VirusC",
        Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\Access Virus C (am29f040b_6v6)\Access Virus C (am29f040b_6v6)\Access Virus C (am29f040b_6v6).BIN"),
    ),
]

OUT_ROOT = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\access\ExtractedBanks")


def encode_single_syx(patch256: bytes, bank_id: int, prog: int, device_id: int = 0x10) -> bytes:
    body = bytes(b & 0x7F for b in patch256)
    header = bytes([0xF0, 0x00, 0x20, 0x33, 0x01, device_id & 0x7F, 0x10, bank_id & 0x7F, prog & 0x7F])
    cksum = (sum(header[5:]) + sum(body)) & 0x7F
    return header + body + bytes([cksum, 0xF7])


def extract_rom(folder: str, prefix: str, rom_path: Path) -> None:
    data = rom_path.read_bytes()
    out_dir = OUT_ROOT / folder
    out_dir.mkdir(parents=True, exist_ok=True)
    for letter, off, bank_id in BANK_OFFSETS:
        bank_blob = bytearray()
        first_names = []
        for prog in range(128):
            p_off = off + prog * 256
            patch = data[p_off : p_off + 256]
            bank_blob.extend(encode_single_syx(patch, bank_id, prog))
            if prog < 3:
                nm = bytes(c if 32 <= c <= 126 else 32 for c in patch[240:250]).decode("ascii").strip()
                first_names.append(nm)
        out_file = out_dir / f"{prefix}_Bank_{letter}.syx"
        out_file.write_bytes(bank_blob)
        print(f"Wrote {out_file} ({len(bank_blob)} B) -> {first_names}")


def main() -> None:
    for folder, prefix, rom_path in ROMS:
        if not rom_path.exists():
            raise FileNotFoundError(f"Missing ROM: {rom_path}")
        extract_rom(folder, prefix, rom_path)


if __name__ == "__main__":
    main()
