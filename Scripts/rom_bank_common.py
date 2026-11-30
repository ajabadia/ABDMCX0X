#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Helper comun para los generadores de bancos ROMpler de la quinta familia.

Contrato estricto (verificado contra ``abdbank_contract.py`` y el loader C++):

* ZIP con ``ZIP_STORED`` en TODAS las entradas y ``manifest.json`` primero.
* ``formatId`` / ``schemaVersion`` canonicos, ``bankId`` snake_case,
  ``bankName`` sin guiones bajos.
* ``wavePool[].sourceKind == "pcm_zone"`` y ``assetUriLeft`` apuntando a
  ``waves/w_XXXX.wav`` (nombre exacto, imprimible).
* WAV PCM16 mono, frecuencia de la ROM de origen.
* ``0 <= loopStartFrame < loopEndFrame <= numFrames`` en TODAS las ondas.
* ``tones[].partials[]`` no vacio con ``waveId`` valido, ``structureMode``
  del enum, ``categoryId`` 0..9.
* ``drumKits[].slots[]`` con ``waveId`` y ``toneId`` validos y nota 0..127.

Este modulo no modifica el motor, la WebUI ni bancos preexistentes.
"""
from __future__ import annotations

import io
import json
import re
import wave
import zipfile
from pathlib import Path

import numpy as np

from abdbank_contract import contract_problems, normalize_manifest_text

WAVE_RE = re.compile(r"^waves/w_\d{4}\.wav$")
VALID_RATES = {16000, 22050, 24000, 32000, 44100, 48000}


def printable(value: object, fallback: str = "Zone", maxlen: int = 40) -> str:
    """Nombre ASCII imprimible, sin caracteres de control."""
    text = str(value or "")
    text = "".join(ch if 32 <= ord(ch) < 127 else " " for ch in text)
    text = re.sub(r"\s+", " ", text).strip(" .-_")
    return (text or fallback)[:maxlen]


def write_pcm16_wav(values: np.ndarray, rate: int) -> bytes:
    """Serializa PCM16 mono.  ``rate`` es la frecuencia real de la ROM."""
    data = np.ascontiguousarray(np.asarray(values, dtype="<i2"))
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(int(rate))
        wf.writeframes(data.tobytes())
    return buf.getvalue()


def read_pcm16_wav(data: bytes) -> tuple[np.ndarray, int]:
    with wave.open(io.BytesIO(data), "rb") as wf:
        nch, width, rate, frames = (wf.getnchannels(), wf.getsampwidth(),
                                    wf.getframerate(), wf.getnframes())
        if nch != 1 or width != 2 or rate <= 0:
            raise ValueError(f"WAV no PCM16 mono: nch={nch} width={width} rate={rate}")
        raw = wf.readframes(frames)
    if len(raw) != frames * 2:
        raise ValueError("WAV: longitud de datos inconsistente")
    return np.frombuffer(raw, dtype="<i2").copy(), rate


def segment_zones(values: np.ndarray, *, gap: int = 8, threshold: int = 24,
                  min_len: int = 256, max_len: int = 0) -> list[tuple[int, int]]:
    """Divide una transcodeo de WaveROM en zonas usando silencios entre muestras.

    ``gap`` es el numero minimo de muestras por debajo de ``threshold`` que
    separa dos zonas.  Las zonas mas largas que ``max_len`` se dividen en
    bloques contiguos para limitar el tamano del banco.
    """
    act = np.abs(values.astype(np.int32)) > threshold
    idx = np.flatnonzero(act)
    if idx.size == 0:
        return []
    starts = [int(idx[0])]
    ends: list[int] = []
    for a, b in zip(idx[:-1], idx[1:]):
        if int(b) - int(a) > gap:
            ends.append(int(a))
            starts.append(int(b))
    ends.append(int(idx[-1]))
    zones: list[tuple[int, int]] = []
    for start, end in zip(starts, ends):
        if end - start < min_len:
            continue
        if max_len and end - start > max_len:
            pos = start
            while pos < end:
                stop = min(pos + max_len, end)
                zones.append((pos, stop))
                pos = stop
        else:
            zones.append((start, end))
    return zones


class BankBuilder:
    """Construye el manifest y el diccionario de WAV de un .abdbank."""

    def __init__(self, bank_id: str, bank_name: str, author: str = "ABDSynths / ROM dump"):
        self.manifest: dict = {
            "schemaVersion": "1.0.0",
            "formatId": "abd_structured_rompler",
            "bankId": bank_id,
            "bankName": printable(bank_name, bank_id, 100),
            "author": author,
            "wavePool": [],
            "tones": [],
            "drumKits": [],
        }
        self.wavs: dict[str, bytes] = {}
        self._wave_ids: list[str] = []

    def add_wave(self, values: np.ndarray, rate: int, *, name: str,
                 root_key: int = 60, fine_cents: float = 0.0,
                 loop_start: int | None = None, loop_end: int | None = None,
                 play_mode: str = "oneshot", loop_tune_cents: float = 0.0,
                 **extra) -> str:
        samples = np.asarray(values, dtype="<i2")
        if samples.size < 2:
            raise ValueError(f"onda {name}: menos de 2 frames")
        wid = f"w_{len(self._wave_ids) + 1:04d}"
        asset = f"waves/{wid}.wav"
        n = int(samples.size)
        ls = 0 if loop_start is None else int(loop_start)
        le = n if loop_end is None else int(loop_end)
        ls = max(0, min(ls, n - 1))
        le = max(ls + 1, min(le, n))
        if play_mode not in ("oneshot", "forward", "pingpong"):
            play_mode = "oneshot"
        wave_desc = {
            "id": wid,
            "name": printable(name, wid),
            "rootKey": int(max(0, min(127, root_key))),
            "fineTuneCents": float(fine_cents),
            "loopTuneCents": float(loop_tune_cents),
            "loopStartFrame": ls,
            "loopEndFrame": le,
            "playMode": play_mode,
            "sourceKind": "pcm_zone",
            "assetUriLeft": asset,
        }
        wave_desc.update(extra)
        self.manifest["wavePool"].append(wave_desc)
        self.wavs[asset] = write_pcm16_wav(samples, rate)
        self._wave_ids.append(wid)
        return wid

    @property
    def wave_ids(self) -> list[str]:
        return list(self._wave_ids)

    def add_tone(self, name: str, wave_ids: list[str], *, category: int | None = None,
                 structure_mode: str = "parallel", output_character: str = "rompler_16bit_32k",
                 coarse_semitones: int = 0, fine_cents: float = 0.0,
                 level_db: float = 0.0, pan: float = 0.0,
                 cutoff_hz: float = 18000.0, resonance: float = 0.05,
                 filter_model: str = "rompler_svf", filter_type: str = "lpf24",
                 **extra) -> str:
        wids = [w for w in wave_ids if w in self._wave_ids][:4]
        if not wids:
            raise ValueError(f"tono {name}: sin waveIds validos")
        tid = f"tone_{len(self.manifest['tones']) + 1:04d}"
        parts = []
        for slot, wid in enumerate(wids, start=1):
            part = {
                "slot": slot,
                "enabled": True,
                "sourceKind": "pcm_zone",
                "waveId": wid,
                "coarseSemitones": int(coarse_semitones),
                "fineCents": float(fine_cents),
                "levelDb": float(level_db),
                "pan": float(pan),
                "cutoffHz": float(cutoff_hz),
                "resonance": float(resonance),
                "filterModel": filter_model,
                "filterType": filter_type,
                "velLo": 0,
                "velHi": 127,
            }
            parts.append(part)
        tone = {
            "id": tid,
            "name": printable(name, tid),
            "structureMode": structure_mode,
            "outputCharacter": output_character,
            "partials": parts,
        }
        if category is not None:
            tone["categoryId"] = int(max(0, min(9, category)))
        tone.update(extra)
        self.manifest["tones"].append(tone)
        return tid

    def add_kit(self, name: str, slots: list[dict], *,
                drum_map_mode: str = "gm_standard", category: int = 8,
                **extra) -> str:
        kid = f"kit_{len(self.manifest['drumKits']) + 1:04d}"
        clean = []
        for slot in slots:
            wid = slot.get("waveId")
            if wid not in self._wave_ids:
                continue
            note = int(slot.get("midiNote", 60))
            if not 0 <= note <= 127:
                continue
            item = {
                "midiNote": note,
                "name": printable(slot.get("name", wid), wid),
                "waveId": wid,
                "toneId": wid,
                "muteGroup": int(slot.get("muteGroup", 0)),
                "level": float(slot.get("level", 0.9)),
                "pan": float(slot.get("pan", 0.0)),
                "cutoffHzOverride": float(slot.get("cutoffHzOverride", 18000.0)),
                "triggerMode": slot.get("triggerMode", "one_shot"),
            }
            clean.append(item)
        kit = {
            "id": kid,
            "name": printable(name, kid),
            "drumMapMode": drum_map_mode,
            "categoryId": int(max(0, min(9, category))),
            "slots": clean,
        }
        kit.update(extra)
        self.manifest["drumKits"].append(kit)
        return kid


def validate_bank(path: Path) -> dict:
    """Validacion estricta posterior a la escritura.  Lanza ValueError si falla."""
    with zipfile.ZipFile(path) as z:
        infos = z.infolist()
        if not infos or infos[0].filename != "manifest.json":
            raise ValueError(f"{path.name}: manifest.json no es la primera entrada")
        bad = [i.filename for i in infos if i.compress_type != zipfile.ZIP_STORED]
        if bad:
            raise ValueError(f"{path.name}: entradas comprimidas {bad[:3]}")
        text = z.read("manifest.json").decode("utf-8")
        names = [i.filename for i in infos]
        manifest = json.loads(text)
        problems = contract_problems(manifest)
        if problems:
            raise ValueError(f"{path.name}: contrato {problems[:5]}")
        if manifest.get("formatId") != "abd_structured_rompler":
            raise ValueError(f"{path.name}: formatId")
        if manifest.get("schemaVersion") != "1.0.0":
            raise ValueError(f"{path.name}: schemaVersion")
        bank_id = str(manifest.get("bankId", ""))
        if not re.fullmatch(r"[a-z0-9]+(?:_[a-z0-9]+)*", bank_id):
            raise ValueError(f"{path.name}: bankId no snake_case: {bank_id}")

        waves = manifest.get("wavePool") or []
        tones = manifest.get("tones") or []
        kits = manifest.get("drumKits") or []
        wave_ids: set[str] = set()
        frames: dict[str, int] = {}
        rates: set[int] = set()
        for w in waves:
            wid = str(w.get("id", ""))
            if not re.fullmatch(r"w_\d{4}", wid):
                raise ValueError(f"{path.name}: id de onda invalido {wid!r}")
            if wid in wave_ids:
                raise ValueError(f"{path.name}: onda duplicada {wid}")
            wave_ids.add(wid)
            asset = str(w.get("assetUriLeft", ""))
            if not WAVE_RE.match(asset):
                raise ValueError(f"{path.name}: assetUriLeft invalido {asset!r}")
            if asset not in names:
                raise ValueError(f"{path.name}: falta WAV {asset}")
            if not all(32 <= ord(c) < 127 for c in str(w.get("name", ""))):
                raise ValueError(f"{path.name}: nombre de onda no imprimible {w.get('name')!r}")
            samples, rate = read_pcm16_wav(z.read(asset))
            if rate not in VALID_RATES:
                raise ValueError(f"{path.name}: sample rate {rate} no esperado")
            n = int(samples.size)
            frames[wid] = n
            rates.add(rate)
            ls = int(w.get("loopStartFrame", -1))
            le = int(w.get("loopEndFrame", -1))
            if not (0 <= ls < le <= n):
                raise ValueError(f"{path.name}: loop {ls}/{le}/{n} en {wid}")

        for t in tones:
            if not all(32 <= ord(c) < 127 for c in str(t.get("name", ""))):
                raise ValueError(f"{path.name}: nombre de tono no imprimible")
            parts = t.get("partials") or []
            if not parts:
                raise ValueError(f"{path.name}: tono sin partials")
            for p in parts:
                if p.get("sourceKind") != "pcm_zone" or p.get("waveId") not in wave_ids:
                    raise ValueError(f"{path.name}: partial invalido en {t.get('id')}")

        slot_count = 0
        for k in kits:
            if not all(32 <= ord(c) < 127 for c in str(k.get("name", ""))):
                raise ValueError(f"{path.name}: nombre de kit no imprimible")
            if k.get("drumMapMode") not in ("gm_standard", "roland_gs_mc"):
                raise ValueError(f"{path.name}: drumMapMode invalido")
            for s in k.get("slots") or []:
                if s.get("waveId") not in wave_ids or s.get("toneId") not in wave_ids:
                    raise ValueError(f"{path.name}: slot sin waveId/toneId")
                if not 0 <= int(s.get("midiNote", -1)) <= 127:
                    raise ValueError(f"{path.name}: midiNote fuera de rango")
                slot_count += 1

    return {
        "file": path.name,
        "mb": round(path.stat().st_size / (1024 * 1024), 2),
        "waves": len(waves),
        "tones": len(tones),
        "kits": len(kits),
        "slots": slot_count,
        "frames": sum(frames.values()),
        "sampleRates": sorted(rates),
        "status": "VALIDADO",
    }


def build_and_write(builder: BankBuilder, out_path: Path) -> dict:
    """Normaliza, valida el contrato antes de escribir y valida el ZIP final."""
    text = normalize_manifest_text(
        json.dumps(builder.manifest, ensure_ascii=False),
        filename=out_path.name,
        wav_names=list(builder.wavs),
    )
    check = json.loads(text)
    problems = contract_problems(check)
    if problems:
        raise RuntimeError(f"{out_path.name}: contrato previo invalido: {problems[:5]}")
    if check.get("bankId") != builder.manifest["bankId"]:
        raise RuntimeError(f"{out_path.name}: bankId cambiado por el normalizador")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_STORED) as z:
        z.writestr("manifest.json", text)
        for asset in sorted(builder.wavs):
            z.writestr(asset, builder.wavs[asset])
    return validate_bank(out_path)
