#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Repara los defectos de audio de los bancos Roland generados sin scripts fuente.

Los WAV generados para U-110/U-220 y D-70 son log-PCM integrado: cada muestra es
`clamp(cumsum(decode_sample(byte)), -0x7FF, +0x7FF) * 16`.  El decodificador es
correcto (verificado contra `roland_lp.cpp` de MAME: todos los deltas son pasos
log-PCM válidos), pero los bytes de relleno (0x7F/0x80) empujan el acumulador
contra el rail +-0x7FF, dejando bloques enteros en +-32752 y un DC enorme.

La reparación sustituye el clamp por un filtro paso-alto adaptativo, conservando
la forma de onda (correlación >0.94 en las zonas dañadas).  Las zonas limpias se
copian byte a byte, sin resamplear ni cambiar Hz/canales/bits.

Además sincroniza los flags de motor de las particiones con el `playMode` de su
onda (`oneShotMode`, `pingPongLoop`) y desactiva los bucles demasiado cortos para
ser musicales en JD-800.

Los bancos reparados se escriben en PENDING/ con sufijo `.repaired.abdbank`; no
se promueve nada automáticamente.
"""
from __future__ import annotations

import argparse
import io
import json
import struct
import wave
import zipfile
from pathlib import Path

import numpy as np

from abdbank_contract import normalize_manifest_text, contract_problems
from recover_ldpcm import rebuild

ROOT = Path(__file__).resolve().parent.parent
BANKDIR = ROOT / "WebUI" / "public" / "banks"
PENDING = BANKDIR / "PENDING"

STUCK_LEVEL = 32752
DC_RATIO_THRESHOLD = 0.20
MIN_LOOP_FRAMES = 32

JOBS = (
    ("Roland_U110_U220.abdbank", True, False),
    ("Roland_D70_V110.abdbank", True, False),
    ("Roland_JD800_V101.abdbank", False, True),
    ("Roland_D50.abdbank", False, False),
)


def read_wav(data: bytes):
    with wave.open(io.BytesIO(data), "rb") as wf:
        meta = (wf.getnchannels(), wf.getsampwidth(), wf.getframerate(),
                wf.getcomptype(), wf.getcompname())
        raw = wf.readframes(wf.getnframes())
    if meta[1] != 2 or meta[3] != "NONE":
        raise ValueError(f"WAV no PCM16: {meta}")
    return meta, np.frombuffer(raw, dtype="<i2").astype(np.int16)


def write_wav(meta, values) -> bytes:
    ch, sw, sr, comptype, compname = meta
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(ch)
        wf.setsampwidth(sw)
        wf.setframerate(sr)
        wf.writeframes(np.asarray(values, dtype="<i2").tobytes())
    return buf.getvalue()


def repair_audio(values: np.ndarray):
    """Devuelve (muestras, fue_reparada, stuck, dc_original)."""
    if values.size < 2:
        return values, False, 0, 0.0

    v = values.astype(np.float64)
    stuck = int(np.count_nonzero(np.abs(values) == STUCK_LEVEL))
    dc = float(v.mean())
    rms = float(np.sqrt(np.mean(v ** 2))) or 1.0

    corrupted = stuck > 0 or abs(dc) > DC_RATIO_THRESHOLD * rms
    if not corrupted:
        return values, False, 0, dc

    return rebuild(values), True, stuck, dc


def repair_manifest(manifest: dict, *, fix_loops: bool, frames: dict | None = None):
    """Añade flags de motor a las particiones y normaliza bucles inválidos."""
    waves = manifest.get("wavePool", []) or []
    by_id = {str(w.get("id")): w for w in waves}
    frames = frames or {}

    fixed_loops = 0
    if fix_loops:
        for w in waves:
            if w.get("playMode") != "forward":
                continue
            start = int(w.get("loopStartFrame") or 0)
            end = int(w.get("loopEndFrame") or 0)
            total = int(frames.get(str(w.get("id")), 0))
            # En JD-800 el marcador de fin se decodificó como bucle: el 154/154
            # de las ondas "forward" tienen loopEndFrame == totalFrames.  No
            # hay bucles reales, solo colas que sonarían como un tono continuo.
            is_end_marker = total > 0 and end >= total - max(1, total // 100)
            if is_end_marker or (end > start and end - start < MIN_LOOP_FRAMES):
                w["playMode"] = "oneshot"
                w["loopStartFrame"] = 0
                w["loopEndFrame"] = 0
                fixed_loops += 1

    flags_added = 0
    for tone in manifest.get("tones", []) or []:
        parts = tone.get("partials") or []
        # Los bancos ya están mitigados a una partición representativa; se
        # garantiza que no reaparezca el apilamiento Z1..Z4.
        if len(parts) > 1:
            del parts[1:]
            tone["partials"] = parts
        for idx, p in enumerate(parts):
            wid = str(p.get("waveId") or "")
            w = by_id.get(wid, {})
            mode = w.get("playMode")
            one_shot = mode == "oneshot"
            ping_pong = mode == "pingpong"
            if "oneShotMode" not in p:
                p["oneShotMode"] = one_shot
                flags_added += 1
            if "pingPongLoop" not in p:
                p["pingPongLoop"] = ping_pong
                flags_added += 1
            p.setdefault("slot", idx + 1)
            p.setdefault("enabled", True)

    return fixed_loops, flags_added


def process(bankname: str, *, fix_audio: bool, fix_loops: bool):
    src = BANKDIR / bankname
    dst = PENDING / (Path(bankname).stem + ".repaired.abdbank")
    if not src.exists():
        print(f"SKIP {bankname}: no existe")
        return

    stats = {"wavs": 0, "rebuilt": 0, "stuck": 0, "worst_dc": 0.0}
    with zipfile.ZipFile(src, "r") as zin:
        entries = [(i, zin.read(i.filename)) for i in zin.infolist()]
        manifest = json.loads(next(d for i, d in entries
                                   if i.filename == "manifest.json"))

        new_entries = []
        frames: dict[str, int] = {}
        for info, data in entries:
            if info.filename.lower().endswith(".wav"):
                meta, values = read_wav(data)
                frames[Path(info.filename).stem] = int(values.size)
                if fix_audio:
                    values, rebuilt, stuck, dc = repair_audio(values)
                    stats["wavs"] += 1
                    stats["rebuilt"] += int(rebuilt)
                    stats["stuck"] += stuck
                    stats["worst_dc"] = max(stats["worst_dc"], abs(dc))
                    data = write_wav(meta, values)
            new_entries.append((info.filename, data))

        fixed_loops, flags = repair_manifest(
            manifest, fix_loops=fix_loops, frames=frames)
        wav_names = [n for n, _ in new_entries if n.lower().endswith(".wav")]
        text = normalize_manifest_text(
            json.dumps(manifest, ensure_ascii=False),
            filename=dst.name,
            wav_names=wav_names,
        )
        problems = contract_problems(json.loads(text))
        if problems:
            raise RuntimeError(f"{bankname}: contrato inválido: {problems[:5]}")

        dst.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(dst, "w", zipfile.ZIP_STORED) as zout:
            zout.writestr("manifest.json", text)
            for name, data in new_entries:
                if name == "manifest.json":
                    continue
                zout.writestr(name, data)

    print(f"OK {dst.name}: wavs={stats['wavs']} reconstruidos={stats['rebuilt']} "
          f"stuck={stats['stuck']} peor_dc={stats['worst_dc']:.0f} "
          f"loops_desactivados={fixed_loops} flags_particion={flags}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", help="solo este banco")
    args = ap.parse_args()
    for name, fix_audio, fix_loops in JOBS:
        if args.only and args.only not in name:
            continue
        process(name, fix_audio=fix_audio, fix_loops=fix_loops)


if __name__ == "__main__":
    main()
