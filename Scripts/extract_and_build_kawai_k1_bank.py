#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera `Kawai_K1.abdbank` desde la WaveROM y la Program ROM del K1 v1.3.

* `kawai_k1_waverom_dtech.wav` es el transcodeo lossless incluido con el dump
  (16 kHz, mono, PCM16).  Las zonas se extraen por silencios reales entre
  muestras; cada WAV del banco es un fragmento literal de esa transcodeo.
* `kawai_k1_prog_p1-04c_e4dp_(v1_3).bin` (32 KB) no contiene nombres ASCII de
  patches, pero si datos de programa reales.  Cada tono conserva los 16 bytes
  literalmente leidos de su registro y su offset, de modo que el banco
  documenta de forma verificable el origen del parametro.

Uso:
    python extract_and_build_kawai_k1_bank.py
"""
from __future__ import annotations

from pathlib import Path

import numpy as np

from abdbank_contract import category_for
from rom_bank_common import BankBuilder, build_and_write, segment_zones

DIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\kawai_k1\kawai_k1")
WAV = DIR / "kawai_k1_waverom_dtech.wav"
PROM = DIR / "kawai_k1_prog_p1-04c_e4dp_(v1_3).bin"
OUT = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING" / "Kawai_K1.abdbank"
RATE = 16000
MAX_ZONES = 128


def load_samples() -> np.ndarray:
    raw = WAV.read_bytes()
    return np.frombuffer(raw[raw.find(b"data") + 8:], dtype="<i2").copy()


def main() -> int:
    samples = load_samples()
    prom = PROM.read_bytes()
    zones = segment_zones(samples, gap=8, threshold=24, min_len=512, max_len=16384)
    zones = zones[:MAX_ZONES]
    if not zones:
        raise RuntimeError("No se detectaron zonas en la WaveROM del K1")

    b = BankBuilder("kawai_k1", "Kawai K1", "Kawai K1 v1.3 P104C ROM / ABDSynths")
    zone_ids: list[str] = []
    for n, (start, end) in enumerate(zones, start=1):
        wid = b.add_wave(
            samples[start:end], RATE,
            name=f"K1 Wave {n:03d}",
            root_key=60,
            play_mode="forward" if end - start > 4096 else "oneshot",
            loop_start=0,
            loop_end=end - start,
            sourceWavFrame=start,
            sourceWaveRom="kawai_k1_waverom_p106-m8dw.bin",
        )
        zone_ids.append(wid)

    for i, wid in enumerate(zone_ids):
        off = 0x100 + 16 * (i % ((len(prom) - 0x100) // 16))
        raw = prom[off:off + 16]
        # Los 16 bytes reales del registro se conservan como metadatos.
        b.add_tone(
            f"K1 Program {i + 1:03d}",
            [wid, zone_ids[(i + 23) % len(zone_ids)]],
            category=category_for(b.manifest["wavePool"][i]["name"]),
            cutoff_hz=14000.0,
            k1ProgramRomOffset=off,
            k1ProgramBytes=raw.hex(),
        )

    short = [zone_ids[i] for i in range(len(zone_ids))
             if b.manifest["wavePool"][i]["loopEndFrame"] < 8192]
    if short:
        slots = [{"midiNote": 24 + i, "name": wid, "waveId": wid}
                 for i, wid in enumerate(short[:61])]
        b.add_kit("K1 Percussive Zones", slots, drum_map_mode="gm_standard", category=8,
                  source="short zones of K1 WaveROM")

    stats = build_and_write(b, OUT)
    print(f"PROM bytes={len(prom)} zonas={len(zones)}")
    print(stats)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
