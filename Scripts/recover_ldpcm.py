#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Recover the original ROM byte stream from a generated bank WAV.

The generated WAVs are: clamp(cumsum(decode_sample(byte)), -0x7FF, +0x7FF) * 16.
Every consecutive difference (after /16) is therefore a valid decode_sample
magnitude.  We invert that magnitude back to a byte, then can re-integrate with
a proper DC blocker instead of the hardware's ±0x7FF rail clamp.
"""
from __future__ import annotations
import sys
from pathlib import Path
from collections import defaultdict
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ldpcm_decode import decode_sample

# magnitude -> list of bytes producing it (with sign)
MAG2BYTES: dict[int, list[int]] = defaultdict(list)
for _b in range(256):
    MAG2BYTES[abs(decode_sample(_b))].append(_b)


def wav_to_deltas(values: np.ndarray, scale: int = 16) -> np.ndarray:
    """Convert a generated WAV (int16 array) into raw log-PCM delta magnitudes."""
    v = values.astype(np.int64) // scale
    # clamp artifacts: a run at exactly +-2047 carries no usable delta
    return np.diff(v)


def deltas_to_bytes(deltas: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Map deltas to (byte, confidence). Signed magnitude is preserved."""
    out = np.empty(len(deltas), dtype=np.uint8)
    conf = np.empty(len(deltas), dtype=np.float64)
    for i, d in enumerate(deltas):
        mag = abs(int(d))
        cand = MAG2BYTES.get(mag, [])
        if not cand:
            out[i] = 0
            conf[i] = 0.0
            continue
        sign = -1 if d < 0 else +1
        signed = [c for c in cand if (decode_sample(c) < 0) == (sign < 0)]
        pick = signed or cand
        out[i] = pick[0]
        conf[i] = 1.0 / len(pick)
    return out, conf


def dc_block(values: np.ndarray, *, r: float = 0.995) -> np.ndarray:
    """One-pole DC blocker: y[n] = x[n] - x[n-1] + R*y[n-1]."""
    out = np.empty(len(values), dtype=np.float64)
    prev_x = 0.0
    prev_y = 0.0
    for i, x in enumerate(values):
        out[i] = x - prev_x + r * prev_y
        prev_x = x
        prev_y = out[i]
    return out


def rebuild(values: np.ndarray, *, scale: int = 16,
            target_rms: float = 7000.0, peak_cap: int = 30000) -> np.ndarray:
    """Rebuild a corrupted WAV with DC blocking instead of the +-0x7FF rail clamp.

    The consecutive differences of the generated WAV (after /16) are exactly
    the per-byte decoder outputs, so we integrate them without the hardware's
    hard rail clamp and remove the accumulated drift with a one-pole high-pass.
    The pole adapts to wave length so even 128-frame zones are fully settled.
    """
    n = len(values)
    if n < 2:
        return np.zeros(n, dtype=np.int16)
    deltas = wav_to_deltas(values, scale=scale).astype(np.float64)
    integ = np.empty(n, dtype=np.float64)
    integ[0] = float(values[0]) / scale
    integ[1:] = integ[0] + np.cumsum(deltas)

    # time constant ~= n/8 gives ~8 e-foldings over the zone
    r = max(0.0, 1.0 - 8.0 / n)
    blocked = dc_block(integ, r=r)

    rms = float(np.sqrt(np.mean(blocked ** 2))) or 1.0
    blocked *= target_rms / rms
    peak = float(np.max(np.abs(blocked))) or 1.0
    if peak > peak_cap:
        blocked *= peak_cap / peak
    return np.clip(np.round(blocked), -32768, 32767).astype(np.int16)
