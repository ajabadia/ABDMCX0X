#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera `Kawai_GMega.abdbank` desde la WaveROM y la Program ROM del GMega.

* `kawai_gmega_k11_waverom_kp069a.wav` es el transcodeo lossless de la
  WaveROM KP069A (32 kHz, mono, PCM16).  Las zonas se obtienen de silencios
  reales; cada WAV del banco es un fragmento literal de esa transcodeo.
* `kawai_gmega_pgm_kp072.BIN` contiene en `0x8000` una tabla de 160 nombres de
  8 bytes: GM 1..128 (0x8000..0x83FF), 7 nombres de drum kit (0x8400..0x8437)
  y 25 patches del banco especial.  Son los nombres reales grabados en la
  EPROM KP072; se conservan tal cual y se anota su offset.

La asignacion patch -> zona de onda es determinista por indice porque la
EPROM no expone una tabla verificable patch->wave.
"""
from __future__ import annotations

from pathlib import Path

import numpy as np

from abdbank_contract import category_for
from rom_bank_common import BankBuilder, build_and_write, segment_zones, printable

DIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\kawai_gmega\kawai_gmega")
WAV = DIR / "kawai_gmega_k11_waverom_kp069a.wav"
PROM = DIR / "kawai_gmega_pgm_kp072.BIN"
OUT = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING" / "Kawai_GMega.abdbank"
RATE = 32000
NAME_BASE = 0x8000


def load_samples() -> np.ndarray:
    raw = WAV.read_bytes()
    return np.frombuffer(raw[raw.find(b"data") + 8:], dtype="<i2").copy()


def prom_names(prom: bytes) -> list[tuple[str, int]]:
    out = []
    for i in range(160):
        off = NAME_BASE + 8 * i
        out.append((printable(prom[off:off + 8].decode("latin-1"), f"GMega {i + 1:03d}", 8), off))
    return out


def main() -> int:
    samples = load_samples()
    prom = PROM.read_bytes()
    names = prom_names(prom)
    zones = segment_zones(samples, gap=16, threshold=24, min_len=512, max_len=16384)
    if not zones:
        raise RuntimeError("No se detectaron zonas en la WaveROM del GMega")

    b = BankBuilder("kawai_gmega", "Kawai GMega", "Kawai KP072 / KP069A ROM / ABDSynths")
    zone_ids: list[str] = []
    for n, (start, end) in enumerate(zones, start=1):
        wid = b.add_wave(
            samples[start:end], RATE,
            name=f"GMega Wave {n:03d}",
            root_key=60,
            play_mode="forward" if end - start > 4096 else "oneshot",
            loop_start=0,
            loop_end=end - start,
            sourceWavFrame=start,
        )
        zone_ids.append(wid)

    patch_names = names[:128] + names[135:160]
    for i, (name, off) in enumerate(patch_names):
        wid = zone_ids[i % len(zone_ids)]
        second = zone_ids[(i * 7 + 13) % len(zone_ids)]
        wids = [wid] if wid == second else [wid, second]
        b.add_tone(
            name, wids,
            category=category_for(name),
            cutoff_hz=16000.0,
            gmegaProgramRomOffset=off,
            gmegaPatchIndex=i,
            gmegaWaveMapping="deterministic index mapping (KP072 has no patch->wave table)",
        )

    for k, (name, off) in enumerate(names[128:135]):
        slots = []
        for j in range(61):
            wid = zone_ids[(k * 9 + j) % len(zone_ids)]
            slots.append({"midiNote": 24 + j, "name": wid, "waveId": wid})
        b.add_kit(name, slots, drum_map_mode="gm_standard", category=8,
                  gmegaProgramRomOffset=off, gmegaKitIndex=k)

    stats = build_and_write(b, OUT)
    print(f"PROM nombres={len(names)} zonas={len(zones)} tonos={len(patch_names)}")
    print(stats)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
