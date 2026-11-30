#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Audit WAV DC offset / clipping / loop metadata in generated Roland banks."""
from __future__ import annotations
import io
import json
import struct
import sys
import wave
import zipfile
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BANKDIR = ROOT / "WebUI" / "public" / "banks"

BANKS = [
    "Roland_U110_U220.abdbank",
    "Roland_D70_V110.abdbank",
    "Roland_JD800_V101.abdbank",
    "Roland_D50.abdbank",
]

STUCK_VALUES = (32752, -32752, 32767, -32768)


def wav_stats(data: bytes):
    with wave.open(io.BytesIO(data), "rb") as wf:
        ch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        n = wf.getnframes()
        raw = wf.readframes(n)
    if sw != 2:
        return {"ch": ch, "sw": sw, "sr": sr, "n": n, "error": "non-16bit"}
    vals = struct.unpack(f"<{len(raw)//2}h", raw)
    if not vals:
        return {"ch": ch, "sw": sw, "sr": sr, "n": 0}
    total = sum(vals)
    stuck = {v: vals.count(v) for v in STUCK_VALUES if vals.count(v)}
    peak = max(abs(v) for v in vals)
    head = vals[:64]
    return {
        "ch": ch, "sw": sw, "sr": sr, "n": n,
        "mean": round(total / len(vals), 2),
        "peak": peak,
        "stuck": stuck,
        "headmin": min(head), "headmax": max(head),
        "headunique": len(set(head)),
    }


def main():
    for bankname in BANKS:
        path = BANKDIR / bankname
        print(f"\n=== {bankname} ===")
        if not path.exists():
            print("  MISSING")
            continue
        with zipfile.ZipFile(path, "r") as z:
            manifest = json.loads(z.read("manifest.json"))
            wavs = [n for n in z.namelist() if n.lower().endswith(".wav")]
            print(f"  waves(meta)={len(manifest.get('wavePool', []))} "
                  f"tones={len(manifest.get('tones', []))} wavs={len(wavs)}")
            # metadata loop/playMode distribution
            wm = manifest.get("wavePool", [])
            print("  playMode:", dict(Counter(w.get("playMode") for w in wm)))
            no_loop = [w.get("id") for w in wm
                       if w.get("loopStartFrame") == 0 and w.get("loopEndFrame") == 0]
            print(f"  waves with loopStart=0,loopEnd=0: {len(no_loop)}")
            # partial counts
            pc = Counter(len(t.get("partials", [])) for t in manifest.get("tones", []))
            print("  partials per tone:", dict(sorted(pc.items())))
            # WAV audio stats
            means = []
            stuck_total = Counter()
            zero_head = 0
            peak_over = 0
            for name in wavs:
                st = wav_stats(z.read(name))
                if "error" in st:
                    continue
                means.append(st["mean"])
                for v, c in st.get("stuck", {}).items():
                    stuck_total[v] += c
                if st.get("headunique") == 1:
                    zero_head += 1
                if st.get("peak", 0) > 32000:
                    peak_over += 1
            if means:
                big = sorted(((abs(m), m, i) for i, m in enumerate(means)), reverse=True)[:8]
                print(f"  DC mean: min={min(means):.1f} max={max(means):.1f} "
                      f"abs>100: {sum(1 for m in means if abs(m) > 100)} "
                      f"abs>1000: {sum(1 for m in means if abs(m) > 1000)}")
                print("  top |DC|:", [(round(m, 1), i) for _a, m, i in big])
            if stuck_total:
                print("  stuck sample counts:", dict(stuck_total))
            print(f"  constant first-64 WAVs: {zero_head}; peak>32000: {peak_over}")


if __name__ == "__main__":
    main()
