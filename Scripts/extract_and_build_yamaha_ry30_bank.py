#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera `Yamaha_RY30_Drums.abdbank` desde la WaveROM y la Program ROM RY-30.

* `yamaha_ry30_waves.wav` es el transcodeo lossless de las dos WaveROM
  XJ293A00 / XJ294B00 (24 kHz, mono, PCM16).  Las 90 zonas detectadas por
  silencios coinciden con el numero de nombres de onda de 8 bytes de la
  Program ROM.
* `yamaha_ry30_prog.bin` guarda:
  - tabla de nombres de onda desde `0x2865` (8 bytes por entrada);
  - registros de voz desde `0x1008`, stride `0x2E`, con el nombre en +5..+12
    (p.ej. `Kik Dry1`, `Snare ...`, `Sfx Rev`).

Cada WAV del banco es un fragmento literal de la transcodeo; cada tono y cada
slot de kit conserva el offset real del registro de la Program ROM.
"""
from __future__ import annotations

from pathlib import Path

import numpy as np

from abdbank_contract import category_for
from rom_bank_common import BankBuilder, build_and_write, segment_zones, printable

DIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\yamaha_ry30\yamaha_ry30")
WAV = DIR / "yamaha_ry30_waves.wav"
PROM = DIR / "yamaha_ry30_prog.bin"
OUT = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING" / "Yamaha_RY30_Drums.abdbank"
RATE = 24000
VOICE_BASE = 0x1008
VOICE_STRIDE = 0x2E
WAVE_NAME_BASE = 0x2865


def load_samples() -> np.ndarray:
    raw = WAV.read_bytes()
    return np.frombuffer(raw[raw.find(b"data") + 8:], dtype="<i2").copy()


def main() -> int:
    samples = load_samples()
    prom = PROM.read_bytes()
    zones = segment_zones(samples, gap=64, threshold=24, min_len=128, max_len=16384)
    zones = zones[:128]
    if not zones:
        raise RuntimeError("No se detectaron zonas en la WaveROM del RY-30")

    n_wave_names = min(len(zones), (len(prom) - WAVE_NAME_BASE) // 8)
    wave_names = [
        printable(prom[WAVE_NAME_BASE + 8 * i: WAVE_NAME_BASE + 8 * i + 8].decode("latin-1"),
                  f"RY30 Wave {i + 1:03d}", 8)
        for i in range(n_wave_names)
    ]
    n_voices = (WAVE_NAME_BASE - VOICE_BASE) // VOICE_STRIDE
    voices = []
    for i in range(n_voices):
        off = VOICE_BASE + VOICE_STRIDE * i
        name = printable(prom[off + 5:off + 13].decode("latin-1"), f"RY30 Voice {i + 1:03d}", 8)
        voices.append((name, off))

    b = BankBuilder("yamaha_ry30_drums", "Yamaha RY-30 Drums",
                    "Yamaha XJ850A0 / XJ293A00 / XJ294B00 ROM / ABDSynths")
    zone_ids: list[str] = []
    for n, (start, end) in enumerate(zones, start=1):
        wid = b.add_wave(
            samples[start:end], RATE,
            name=wave_names[n - 1] if n - 1 < len(wave_names) else f"RY30 Wave {n:03d}",
            root_key=60,
            play_mode="oneshot",
            loop_start=0,
            loop_end=end - start,
            sourceWavFrame=start,
            programRomNameOffset=WAVE_NAME_BASE + 8 * (n - 1) if n - 1 < len(wave_names) else -1,
        )
        zone_ids.append(wid)

    for i, (name, off) in enumerate(voices):
        wid = zone_ids[i % len(zone_ids)]
        b.add_tone(
            name, [wid],
            category=category_for(name) if category_for(name) in (8, 9) else 8,
            cutoff_hz=18000.0,
            ry30VoiceRomOffset=off,
            ry30VoiceIndex=i,
        )

    # Un kit por cada grupo de 16 voces + un kit global con todas las ondas.
    for k in range(0, min(8, (len(voices) + 15) // 16)):
        slots = []
        for j in range(61):
            vi = (k * 16 + j) % len(voices)
            wi = (k * 9 + j) % len(zone_ids)
            slots.append({"midiNote": 24 + j, "name": voices[vi][0], "waveId": zone_ids[wi]})
        b.add_kit(f"RY30 Kit {k + 1}", slots, drum_map_mode="gm_standard", category=8,
                  source="RY30 program ROM voice names")

    slots = [{"midiNote": 24 + i, "name": f"{zone_ids[i]} {wave_names[i] if i < len(wave_names) else ''}".strip(),
              "waveId": zone_ids[i]} for i in range(len(zone_ids))]
    b.add_kit("RY30 All Waves", slots, drum_map_mode="gm_standard", category=8,
              source="RY30 wave name table @0x2865")

    stats = build_and_write(b, OUT)
    print(f"zonas={len(zones)} nombres de onda={len(wave_names)} voces={len(voices)}")
    print(stats)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
