#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Utilidades compartidas para generadores de bancos Roland LA/PCM desde ROM.

Este modulo NO contiene motores de sintesis: solo extrae ondas de las ROM y
escribe `.abdbank` validados.  La estructura de tonos/kits se toma de un banco
curado que ya paso QA (plantilla), porque las ROM disponibles no contienen la
informacion completa de presets de usuario de todos los modelos.

Contrato respetado:
  * `manifest.json` primero dentro del ZIP.
  * `zipfile.ZIP_STORED` (sin compresion).
  * WAV PCM16 mono, 32000 Hz, sin resampleo.
  * normalizacion mediante `abdbank_contract`.
"""
from __future__ import annotations

import io
import json
import sys
import wave
import zipfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
BANKDIR = ROOT / "WebUI" / "public" / "banks"
PENDING = BANKDIR / "PENDING"
RESOURCES = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland")

sys.path.insert(0, str(Path(__file__).resolve().parent))
from abdbank_contract import contract_problems, normalize_manifest_text  # noqa: E402
from ldpcm_decode import decode_sample  # noqa: E402
from recover_ldpcm import rebuild  # noqa: E402

RATE = 32000
STUCK_LEVEL = 32752


# ---------------------------------------------------------------------------
# Desenmarañado de ROM CM-32P / U-110 / D-70
# ---------------------------------------------------------------------------
ADDR_BITS = (18, 17, 15, 14, 16, 12, 11, 7, 9, 13, 10, 8, 3, 2, 1, 6, 4, 5, 0)
DATA_BITS = (1, 2, 7, 3, 5, 0, 4, 6)


def bitswap(value: int, bits: tuple[int, ...] | list[int]) -> int:
    """Equivale a `bitswap<N>(value, reversed(bits))` de MAME."""
    out = 0
    for idx, bit in enumerate(reversed(bits)):
        if (value >> bit) & 1:
            out |= 1 << idx
    return out


def descramble_rom(encoded: bytes) -> bytes:
    """Desenmaraña direcciones y datos del mapa logico de CM-32P/U-110/D-70."""
    out = bytearray(len(encoded))
    n = len(encoded)
    for src in range(n):
        dst = bitswap(src, ADDR_BITS)
        if dst < n:
            out[dst] = bitswap(encoded[src], DATA_BITS)
    return bytes(out)


def sample_entry(rom: bytes, index: int) -> dict:
    """Entrada de tabla de muestras de 10 bytes (CM-32P)."""
    e = rom[0x100 + 10 * index:0x10A + 10 * index]
    if len(e) < 10:
        raise ValueError(f"entrada de muestra {index} fuera de la tabla")
    start = e[0] | (e[1] << 8) | ((e[2] & 7) << 16)
    length = (e[3] | (e[4] << 8)) + 1
    loop_len = e[5] | (e[6] << 8)
    return {
        "start": start,
        "length": length,
        "loopLength": loop_len,
        "loopStart": max(0, length - loop_len) if loop_len else 0,
        "fineTuneByte": e[7],
        "raw": e,
    }


# ---------------------------------------------------------------------------
# Decodificacion de ondas
# ---------------------------------------------------------------------------
def decode_lpcm_wave(rom: bytes, start: int, length: int) -> np.ndarray:
    """Log-PCM integrado de CM-32P/U-110/D-70 con reparacion opcional de DC."""
    raw = rom[start:start + length]
    if len(raw) != length:
        raise ValueError(f"muestra {start:#x}+{length} excede la ROM ({len(rom)} bytes)")
    deltas = np.fromiter((decode_sample(b) for b in raw), dtype=np.int64, count=length)
    values = np.clip(np.cumsum(deltas), -0x7FF, 0x7FF) * 16
    stuck = int(np.count_nonzero(np.abs(values) == STUCK_LEVEL))
    dc = float(values.mean())
    rms = float(np.sqrt(np.mean(values.astype(np.float64) ** 2))) or 1.0
    if stuck or abs(dc) > 0.20 * rms:
        return rebuild(values.astype(np.int16))
    return np.clip(values, -32768, 32767).astype(np.int16)


# Orden de bits de munt (Synth::loadPCMROM), usado por el banco D-110 curado.
D110_ORDER = (0, 9, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14, 15, 8)
D110_SCALE = 32528.0


def d110_log_samples(chip: bytes) -> np.ndarray:
    s = chip[0::2].astype(np.uint32)
    c = chip[1::2].astype(np.uint32)
    out = np.zeros(len(s), dtype=np.uint32)
    for idx, bit in enumerate(D110_ORDER):
        src = ((s >> (7 - bit)) & 1) if bit < 8 else ((c >> (7 - (bit - 8))) & 1)
        out |= src << (15 - idx)
    return out


def d110_decode_wave(log_values: np.ndarray, start: int, length: int) -> np.ndarray:
    mag = (log_values[start:start + length] & 0x7FFF).astype(np.float64)
    sign = np.where(log_values[start:start + length] & 0x8000, -1.0, 1.0)
    audio = np.power(2.0, (mag - 32766.0) / 2048.0) * sign
    return np.clip(np.round(audio * D110_SCALE), -32768, 32767).astype(np.int16)


def d110_table(ctrl: bytes, index: int) -> dict:
    pos = int(ctrl[0x900 + 4 * index])
    len_byte = int(ctrl[0x901 + 4 * index])
    pitch = int(ctrl[0x902 + 4 * index]) | (int(ctrl[0x903 + 4 * index]) << 8)
    length = 0x800 << ((len_byte >> 4) & 7)
    return {
        "start": pos * 0x800,
        "length": length,
        "loop": bool(len_byte & 0x80),
        "pitch": pitch,
        "name": bytes(ctrl[0x100 + 8 * index:0x108 + 8 * index]).decode("latin-1").strip(),
    }


# ---------------------------------------------------------------------------
# FCE-DPCM (JD-800 / SR-JV80 / SC-55): descrambler de giulioz / srscramble
# ---------------------------------------------------------------------------
def fce_descramble_data8(value: np.ndarray | int) -> np.ndarray | int:
    """Bit-swap de datos FCE-DPCM de 8 bits (giulioz / srscramble)."""
    v = np.asarray(value, dtype=np.uint32) if not isinstance(value, int) else value
    return (((v & 0x0002) << 6) | ((v & 0x0008) << 3) | ((v & 0x0040) >> 1) |
            ((v & 0x0080) >> 3) | ((v & 0x0020) >> 2) | ((v & 0x0010) >> 2) |
            ((v & 0x0001) << 1) | ((v & 0x0004) >> 2))


def fce_descramble_addr8(addr: np.ndarray | int) -> np.ndarray | int:
    """Bit-swap de direccion FCE-DPCM de 8 bits (ROMs de 1 MB)."""
    a = np.asarray(addr, dtype=np.uint32) if not isinstance(addr, int) else addr
    return (((a & 0x00000001) << 1) | ((a & 0x00000002) << 3) |
            ((a & 0x00000004) >> 2) | ((a & 0x00000008) >> 1) |
            ((a & 0x00000010) >> 1) | ((a & 0x00000020) << 10) |
            ((a & 0x00000040) << 4) | ((a & 0x00000080) << 10) |
            ((a & 0x00000100) << 6) | ((a & 0x00000200) >> 4) |
            ((a & 0x00000400) >> 3) | ((a & 0x00000800) << 1) |
            ((a & 0x00001000) << 4) | ((a & 0x00002000) >> 7) |
            ((a & 0x00004000) << 4) | ((a & 0x00008000) >> 4) |
            ((a & 0x00010000) >> 3) | ((a & 0x00020000) >> 8) |
            ((a & 0x00040000) >> 10) | (a & 0xFFF80000))


def fce_descramble_rom(encoded: bytes) -> bytes:
    """Desenmaraña una ROM FCE-DPCM completa (JD-800 waveroms)."""
    raw = np.frombuffer(encoded, dtype=np.uint8).astype(np.uint32)
    n = int(raw.size)
    src = np.arange(n, dtype=np.uint32)
    dst = np.asarray(fce_descramble_addr8(src))
    data = np.asarray(fce_descramble_data8(raw))
    out = np.zeros(n, dtype=np.uint8)
    mask = dst < n
    out[dst[mask]] = data[mask].astype(np.uint8)
    return out.tobytes()


def jd800_table(rom: bytes, index: int) -> dict:
    """Entrada de 16 bytes de la tabla de muestras del JD-800."""
    count = (rom[0x60] << 8) | rom[0x61]
    if not 0 <= index < count:
        raise ValueError(f"muestra JD-800 {index} fuera de rango (count={count})")
    table = int.from_bytes(rom[0x80:0x84], "big")
    e = rom[table + 16 * index:table + 16 * index + 16]
    start = (e[1] << 16) | (e[2] << 8) | e[3]
    length = (e[4] << 24) | (e[5] << 16) | (e[6] << 8) | e[7]
    return {"start": start, "length": length, "entry": e}


def jd800_decode_wave(rom: bytes, start: int, length: int) -> np.ndarray:
    """Decodifica FCE-DPCM con shift por nibble (salida PCM16 a 32 kHz)."""
    arr = np.frombuffer(rom, dtype=np.uint8)
    if start + length > arr.size:
        raise ValueError(f"muestra JD-800 {start:#x}+{length} excede la ROM")
    addr = start + np.arange(length, dtype=np.int64)
    byte = arr[addr].astype(np.int64)
    signed = np.where(byte >= 128, byte - 256, byte)
    shift_byte = arr[((addr & 0xFFFFF) >> 5) | (addr & 0xF00000)].astype(np.int64)
    shift = np.where(addr & 0x10, shift_byte >> 4, shift_byte & 0x0F)
    # El hardware acumula (byte << shift) << 14; el WAV curado es >>15.
    return ((np.cumsum(signed << shift) << 14) >> 15).astype(np.int16)


def write_wav(values: np.ndarray) -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(RATE)
        wf.writeframes(np.asarray(values, dtype="<i2").tobytes())
    return buf.getvalue()


def read_wav(data: bytes) -> np.ndarray:
    with wave.open(io.BytesIO(data), "rb") as wf:
        return np.frombuffer(wf.readframes(wf.getnframes()), dtype="<i2").copy()


# ---------------------------------------------------------------------------
# Escritura del banco
# ---------------------------------------------------------------------------
def write_bank(path: Path, manifest: dict, wavs: dict[str, bytes]) -> dict:
    """Escribe un `.abdbank` con el contrato ya validado; devuelve estadisticas."""
    wav_names = list(wavs)
    text = normalize_manifest_text(
        json.dumps(manifest, ensure_ascii=False),
        filename=path.name,
        wav_names=wav_names,
    )
    normalized = json.loads(text)
    problems = contract_problems(normalized)
    if problems:
        raise RuntimeError(f"{path.name}: contrato invalido: {problems[:5]}")

    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as zout:
        zout.writestr("manifest.json", text)
        for name in wav_names:
            zout.writestr(name, wavs[name])

    exact = 0
    max_diff = 0
    with zipfile.ZipFile(path) as z:
        check = json.loads(z.read("manifest.json"))
        for w in check.get("wavePool", []):
            asset = w.get("assetUriLeft")
            if asset in wavs:
                exact += 1
        max_diff = max((len(v) for v in wavs.values()), default=0)
    return {
        "waves": exact,
        "wavs": len(wavs),
        "tones": len(check.get("tones", [])),
        "kits": len(check.get("drumKits", [])),
        "max_wav_bytes": max_diff,
    }


def load_template(path: Path) -> tuple[dict, dict[str, bytes]]:
    with zipfile.ZipFile(path) as z:
        manifest = json.loads(z.read("manifest.json"))
        wavs = {n: z.read(n) for n in z.namelist() if n.lower().endswith(".wav")}
    return manifest, wavs
