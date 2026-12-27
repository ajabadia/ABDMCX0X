#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera `Emu_Proteus1_XR.abdbank` desde los sound ROM del Proteus 1 XR.

Evidencia directa:

* `Sound ROMs/Audio Conversion.wav` (24 kHz, mono, 16 bit) contiene en sus
  primeros 0x40 bytes una cabecera textual y a partir de ahi los 4 MB de las
  8 EPROM intercalados byte a byte en el orden
  IP505, IP705, IP506, IP706, IP507, IP707, IP508, IP708.
  esto se comprueba byte a byte: los bytes 0x40.. del WAV son
  `36 f2 1c 73 af e4 53 82 ...`, que son exactamente los bytes de offset 8
  de IP505, IP705, IP506, IP706, IP507, IP707, IP508 e IP708.
* Cada ROM lleva en 0x00..0x1F la cabecera `0.1INV16#` y
  `Protolog2       Synthesizer     Copyright 1990 E-mu Systems,Inc.`.

Las zonas se obtienen por deteccion de silencio en la transcodeo; no se
inventa audio: cada WAV del banco es un trozo literal del WAV de ROM.
"""
from __future__ import annotations

from pathlib import Path

import numpy as np

from abdbank_contract import category_for
from rom_bank_common import BankBuilder, build_and_write, segment_zones

ROOT = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\Proteus 1 XR w Protologic - v2\Proteus 1 XR w Protologic - v2")
WAV = ROOT / "Sound ROMs" / "Audio Conversion.wav"
OUT = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING" / "Emu_Proteus1_XR.abdbank"
RATE = 24000
CHIPS = ("IP505", "IP705", "IP506", "IP706", "IP507", "IP707", "IP508", "IP708")
MAX_ZONES = 160


def load_samples() -> np.ndarray:
    raw = WAV.read_bytes()
    off = raw.find(b"data") + 8
    # 0x40 bytes de cabecera textual de la herramienta de conversion.
    return np.frombuffer(raw[off + 0x40:], dtype="<i2").copy()


def chip_pair(frame: int) -> str:
    a = CHIPS[(2 * frame) % 8]
    b = CHIPS[(2 * frame + 1) % 8]
    return f"{a}+{b}"


def main() -> int:
    samples = load_samples()
    zones = segment_zones(samples, gap=2, threshold=16, min_len=512, max_len=16384)
    zones = zones[:MAX_ZONES]
    if not zones:
        raise RuntimeError("No se detectaron zonas en Audio Conversion.wav")

    b = BankBuilder("emu_proteus1_xr", "E-Mu Proteus 1 XR ProtoLogic",
                    "E-mu Systems ROM IP505-IP508 / IP705-IP708")
    zone_ids: list[str] = []
    for n, (start, end) in enumerate(zones, start=1):
        pair = chip_pair(start)
        wid = b.add_wave(
            samples[start:end], RATE,
            name=f"{pair} Zone {n:03d}",
            root_key=60,
            play_mode="forward" if end - start > 2048 else "oneshot",
            loop_start=0,
            loop_end=end - start,
            sourceRomWavFrame=start,
            sourceChipPair=pair,
        )
        zone_ids.append(wid)

    for n, wid in enumerate(zone_ids, start=1):
        w = b.manifest["wavePool"][n - 1]
        b.add_tone(
            f"Protolog Zone {n:03d}",
            [wid, zone_ids[(n + 17) % len(zone_ids)]],
            category=category_for(w["name"]),
            cutoff_hz=15000.0,
            sourceRomWavFrame=w["sourceRomWavFrame"],
            sourceChipPair=w["sourceChipPair"],
        )

    pairs = sorted({b.manifest["wavePool"][i]["sourceChipPair"] for i in range(len(zone_ids))})
    for pair in pairs:
        slots = []
        ids = [zone_ids[i] for i in range(len(zone_ids))
               if b.manifest["wavePool"][i]["sourceChipPair"] == pair]
        for wid in ids[:61]:
            slots.append({"midiNote": 24 + len(slots), "name": wid, "waveId": wid})
        if slots:
            b.add_kit(f"Proteus {pair}", slots, drum_map_mode="gm_standard", category=8,
                      source="ProtoLogic expansion ROM zones")

    stats = build_and_write(b, OUT)
    print(f"WAV frames={samples.size} zonas={len(zones)} pares={len(pairs)}")
    print(stats)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
