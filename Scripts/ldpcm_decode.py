#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Authoritative Roland LDPCM (MB87419/MB87420) decoder, from MAME roland_lp.cpp.

The D-70 / U-110 / U-220 / CM-32P sample ROMs store 8-bit signed log-PCM.
The previously generated banks mis-decoded the 0xFF padding as full-scale
(+/-32752) instead of near-silence, and did not clamp the integrator.

This module provides:
  * decode_sample(byte) -> int16   (the chip's raw output, range about -2048..1984)
  * decode_bytes(bytes) -> list[int]  (cumulative, clamped like the hardware)
  * SCALE_TO_PCM16 = 16            (raw 0x7FF -> 32752, matches generated WAVs)
"""
from __future__ import annotations


def decode_sample(data: int) -> int:
    """Decode one ROM byte into the chip's raw signed sample."""
    # data is effectively int8_t
    if data >= 128:
        data -= 256
    if data < 0:
        sign = -1
        val = -data
    else:
        sign = +1
        val = data
    shift = val >> 4
    val &= 0x0F
    if shift == 0:
        result = val
    else:
        result = (0x10 + val) << (shift - 1)
    return int(result * sign)


def decode_bytes(raw: bytes, *, scale: int = 16) -> list[int]:
    """Decode a run of ROM bytes into PCM16 samples.

    The hardware integrates deltas (smpl_nxt += decode_sample(byte)) and clamps
    the running value to [-0x7FF, +0x7FF] to avoid DC drift on loops.
    """
    out: list[int] = []
    acc = 0
    for b in raw:
        acc += decode_sample(b)
        acc = max(-0x7FF, min(0x7FF, acc))
        out.append(acc * scale)
    return out


# quick self checks against the MAME source
if __name__ == "__main__":
    cases = {
        0x00: 0, 0x01: 1, 0x0F: 15, 0x10: 16, 0x11: 17,
        0x1F: 31, 0x20: 32, 0x7F: 1984, 0x80: -2048,
        0xFF: -1, 0x81: -1984, 0xF1: -15,
    }
    for b, expected in cases.items():
        got = decode_sample(b)
        assert got == expected, f"0x{b:02X}: got {got}, expected {expected}"
    print("decode_sample self-check OK")
