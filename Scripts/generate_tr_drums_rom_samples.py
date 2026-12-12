#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera TrDrumsRomSamples.h desde ROMs originales o dumps WAV historicos.

Fuentes: ROMs de _RESOURCES\\roms (TR-707/505/626, RZ-1, SP-12) y WAVs de
referencia de PENDING/ y Downloads\\drum machines (TR-727, DMX y verificacion).
El resultado se resamplea a 44,1 kHz y se versiona como PCM introcesado.
"""
from __future__ import annotations

import csv
import json
import re
import struct
import zipfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
BANKS_DIR = ROOT / 'WebUI' / 'public' / 'banks'
OUT = ROOT.parent / 'ABDShared' / 'Code' / 'SynthEngines' / 'TrDrums' / 'TrDrumsRomSamples.h'
ROMS = ROOT.parent / '_RESOURCES' / 'roms'
SP12_EXPORTS = ROMS / 'sp12_exports'
WAVS = Path(r'C:\Users\ajaba\Downloads\drum machines')
BANKS = ['Roland_TR707_Drums', 'Roland_TR727_Drums', 'Roland_TR505_Drums',
         'Roland_TR626_Drums', 'Emu_SP12_Drums', 'Oberheim_DMX_Drums', 'Casio_RZ1_Drums',
         'Oberheim_DX_Drums', 'Boss_DR550_MK2_Drums', 'boss_dr_660_Library']
SOURCES = [WAVS / 'Roland TR707', None, WAVS / 'Roland TR505', WAVS / 'Roland TR626',
           None, WAVS / 'Oberheim DMX', WAVS / 'Casio RZ-1',
           WAVS / 'Oberheim DX', None, None]
NOTES = [36, 35, 38, 40, 41, 45, 48, 37, 56, 39, 54, 42, 46, 49, 51, 44]
FRAMES = 4096
TARGET_SR = 44100


def read_wav_bytes(b: bytes) -> tuple[int, np.ndarray]:
    rate = struct.unpack_from('<I', b, 24)[0]
    bits = struct.unpack_from('<H', b, 34)[0]
    ch = struct.unpack_from('<H', b, 22)[0]
    i = b.find(b'data')
    n = struct.unpack_from('<I', b, i + 4)[0]
    raw = b[i + 8:i + 8 + n]
    if bits == 16:
        a = np.frombuffer(raw, dtype='<i2').astype(np.float64) / 32768.0
    elif bits == 24:
        u = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        v = u[:, 0] | (u[:, 1] << 8) | (u[:, 2] << 16)
        v = np.where(v >= (1 << 23), v - (1 << 24), v)
        a = v.astype(np.float64) / 8388608.0
    elif bits == 32:
        a = np.frombuffer(raw, dtype='<i4').astype(np.float64) / 2147483648.0
    else:
        raise ValueError(f'WAV bits no soportado: {bits}')
    return rate, (a.reshape(-1, ch).mean(axis=1) if ch > 1 else a).astype(np.float32)


def read_wav(path: Path) -> tuple[int, np.ndarray]:
    return read_wav_bytes(path.read_bytes())


def resample(sr: int, a: np.ndarray) -> np.ndarray:
    frames = min(FRAMES, int(len(a) * TARGET_SR / sr))
    if frames <= 0 or len(a) == 0:
        return np.zeros(16, dtype=np.float32)
    idx = np.arange(frames) * sr / TARGET_SR
    lo = idx.astype(int)
    hi = np.minimum(lo + 1, len(a) - 1)
    frac = idx - lo
    return (a[lo] * (1 - frac) + a[hi] * frac).astype(np.float32)


def rom_values(path: Path, mode: str) -> np.ndarray:
    raw = np.frombuffer(path.read_bytes(), dtype=np.uint8).astype(np.float64)
    if mode in ('dac8', 'signed8'):
        return (raw - 128.0) / 128.0
    if mode == 'dac6':
        return ((raw.astype(np.uint8) >> 2).astype(np.float64) - 32.0) / 32.0
    if mode == 'mulaw':
        u = raw.astype(np.int32)
        sign = (u & 0x80) >> 3
        exponent = (u & 0x70) >> 4
        mantissa = u & 0x0f
        value = ((mantissa << 1) + 33) << exponent
        return np.where(sign != 0, value, -value).astype(np.float64) / 32768.0
    raise ValueError(mode)


def resample_vals(rate: int, vals: np.ndarray) -> np.ndarray:
    loud = np.where(np.abs(vals) > 0.01)[0]
    if len(loud):
        vals = vals[int(loud[0]):]
    frames = min(FRAMES, int(len(vals) * TARGET_SR / rate))
    if frames <= 0:
        return np.zeros(16, dtype=np.float32)
    idx = np.arange(frames) * rate / TARGET_SR
    lo = idx.astype(int)
    hi = np.minimum(lo + 1, len(vals) - 1)
    frac = idx - lo
    return (vals[lo] * (1 - frac) + vals[hi] * frac).astype(np.float32)


def decode(path: Path, mode: str, offset: int, stride: int, rate: int) -> np.ndarray:
    return resample_vals(rate, rom_values(path, mode)[offset::stride])


def bank_waves(model: int) -> list[dict]:
    bank = BANKS_DIR / f'{BANKS[model]}.abdbank'
    if not bank.exists():
        bank = BANKS_DIR / 'PENDING' / f'{BANKS[model]}.abdbank'
    with zipfile.ZipFile(bank) as z:
        return json.loads(z.read('manifest.json'))['wavePool']


def reference(model: int, name: str, uri: str) -> tuple[int, np.ndarray]:
    directory = SOURCES[model]
    path = next((p for p in directory.glob('*.wav')
                 if p.stem.lower() == name.lower()), None) if directory else None
    if path is None:
        import tempfile
        root = Path(tempfile.gettempdir()) / 'opencode' / f'trdrums_bank_{model}'
        root.mkdir(parents=True, exist_ok=True)
        path = root / Path(uri).name
        if not path.exists():
            bank = BANKS_DIR / f'{BANKS[model]}.abdbank'
            if not bank.exists():
                bank = BANKS_DIR / 'PENDING' / f'{BANKS[model]}.abdbank'
            with zipfile.ZipFile(bank) as z:
                path.write_bytes(z.read(uri))
    return read_wav(path)


def find_region(wav: tuple[int, np.ndarray], path: Path, mode: str,
                rates: list[int]) -> tuple[float, int, int, np.ndarray]:
    sr, w = wav
    vals = rom_values(path, mode)
    n = len(vals)
    cs = np.concatenate(([0.0], np.cumsum(vals * vals)))
    best = (0.0, 0, rates[0], np.zeros(16, dtype=np.float32))
    for thr in (0.01, 0.02, 0.05):
        loud = np.where(np.abs(w) > thr)[0]
        start = int(loud[0]) if len(loud) else 0
        seg = w[start:start + 4096].astype(np.float64)
        if len(seg) < 512:
            continue
        seg = seg / (np.max(np.abs(seg)) + 1e-12)
        for rate in rates:
            span = max(256, int(len(seg) * rate / sr))
            if span >= n:
                continue
            xp = np.linspace(0, len(seg) - 1, span)
            target = np.interp(xp, np.arange(len(seg)), seg)
            tnorm = float(np.linalg.norm(target)) + 1e-12
            fft_size = 1 << (int(np.ceil(np.log2(n + span))))
            conv = np.fft.irfft(np.fft.rfft(vals, fft_size) *
                                np.fft.rfft(target[::-1], fft_size), fft_size)
            corr = conv[span - 1:span - 1 + n - span + 1]
            norms = np.sqrt(np.maximum(cs[span:] - cs[:-span], 0.0))
            scores = np.divide(corr, norms * tnorm, out=np.zeros_like(corr), where=norms > 1e-9)
            k = int(np.argmax(np.abs(scores)))
            sign = 1.0 if scores[k] >= 0 else -1.0
            a = decode(path, mode, k, 1, rate)
            b = resample(sr, w)[int(start * TARGET_SR / sr):]
            m = min(len(a), len(b))
            verify = float(np.dot(a[:m], b[:m]) /
                           (np.linalg.norm(a[:m]) * np.linalg.norm(b[:m]) + 1e-12))
            if abs(verify) > abs(best[0]):
                if verify < 0.0:
                    verify = -verify
                    a = -a
                best = (verify, k, rate, a)
    return best

def pads_from_waves(model: int) -> dict[int, tuple[int, np.ndarray]]:
    out: dict[int, tuple[int, np.ndarray]] = {}
    for wave in bank_waves(model):
        note = int(wave['rootKey'])
        pad = NOTES.index(note) if note in NOTES else -1
        if model == 1 and 60 <= note <= 75:
            pad = note - 60
        if model in (0, 6) and note == 43:
            pad = 6
        if pad >= 0 and pad not in out:
            out[pad] = reference(model, wave['name'], wave['assetUriLeft'])
    return out


def samples707() -> dict[int, np.ndarray]:
    base = ROMS / 'Roland TR-707 sound ROMs' / 'Roland TR-707 sound ROMs'
    c34, c35 = base / 'IC34_TR707_SNDROM.bin', base / 'IC35_TR707_SNDROM.bin'
    c19, c22 = base / 'IC19_CRASH_CYMBAL.bin', base / 'IC22_RIDE_CYMBAL.bin'
    spec = {
        0: (c34, 0x0000, 2, 25000, 'dac8'), 1: (c34, 0x0000, 2, 25000, 'dac8'),
        2: (c34, 0x2000, 2, 25000, 'dac8'), 3: (c34, 0x2000, 2, 25000, 'dac8'),
        4: (c34, 0x4000, 1, 12500, 'dac8'), 5: (c34, 0x6000, 1, 12500, 'dac8'),
        6: (c35, 0x0000, 1, 12500, 'dac8'),
        7: (c35, 0x4000, 2, 25000, 'dac8'), 8: (c35, 0x4000, 2, 25000, 'dac8'),
        9: (c35, 0x6000, 2, 25000, 'dac8'), 10: (c35, 0x6000, 2, 25000, 'dac8'),
        11: (c35, 0x2000, 1, 25000, 'dac8'), 12: (c35, 0x2000, 1, 25000, 'dac8'),
        13: (c19, 0, 1, 25000, 'dac6'), 14: (c22, 0, 1, 25000, 'dac6'),
    }
    out: dict[int, np.ndarray] = {}
    for pad in range(16):
        if pad in spec:
            path, off, stride, rate, mode = spec[pad]
            a = decode(path, mode, off + (pad % 2 if stride == 2 else 0), stride, rate)
        else:
            a = np.zeros(16, dtype=np.float32)
        out[pad] = a
    return out


def samples_tr727() -> dict[int, np.ndarray]:
    """Reconstruye los 16 pads desde los 15 WAV `Orig/` del ZIP historico.

    No existe ROM de samples local: solo la ROM de OS de 16 KiB. Los WAV `Orig/`
    son la salida directa de la maquina; se remuestrean a 44,1 kHz sin cuantizar
    a 8/6 bits para no anadir ruido de DAC. La calibracion sigue `measured=false`.
    """
    names = {
        0: 'Hi-Bongo-Orig.wav', 1: 'Low-Bongo-Orig.wav',
        2: 'Hi-Conga-Mute-Orig.wav', 3: 'Hi-Conga-Open-Orig.wav',
        4: 'Low-Conga-Orig.wav', 5: 'Hi-Timbale-Orig.wav',
        6: 'Low-Timbale-Orig.wav', 7: 'Hi-Agogo-Orig.wav',
        8: 'Low-Agogo-Orig.wav', 9: 'Cabasa-Orig.wav',
        10: 'Maracas-Orig.wav', 11: 'Short-Whistle-Orig.wav',
        12: 'Short-Whistle-Orig.wav', 13: 'Long-Whistle-Orig.wav',
        14: 'Quijada-Orig.wav', 15: 'Star-Chime-Orig.wav',
    }
    out: dict[int, np.ndarray] = {}
    with zipfile.ZipFile(WAVS / 'Roland TR727.zip') as z:
        cache: dict[str, tuple[int, np.ndarray]] = {}
        for pad, name in names.items():
            if name not in cache:
                cache[name] = read_wav_bytes(z.read(f'Roland TR727/Orig/{name}'))
            out[pad] = resample(*cache[name])
    return out


def aup_regions(path: Path) -> dict[str, tuple[int, int]]:
    text = path.read_text(encoding='utf-8')
    return {title: (int(float(t) * 20000), int(float(t1) * 20000))
            for t, t1, title in re.findall(
                r'<label t="([0-9.]+)" t1="([0-9.]+)" title="([^"]+)"/>', text)}


def samples_rz1() -> dict[int, np.ndarray]:
    base = ROMS / 'Casio RZ-1 Stock PCM ROMs' / 'Casio RZ-1 Stock PCM ROMs'
    a = aup_regions(base / 'SOUND ROM A.aup')
    b = aup_regions(base / 'SOUND ROM B.aup')
    rom_a, rom_b = base / 'SOUND ROM A.bin', base / 'SOUND ROM B.bin'
    mapping = {
        4: (rom_a, a['Tom 1']), 5: (rom_a, a['Tom 2']), 6: (rom_a, a['Tom 3']),
        3: (rom_a, a['Kick']), 2: (rom_a, a['Snare']), 7: (rom_a, a['Rimshot']),
        11: (rom_a, a['Closed Hi-Hat']), 12: (rom_a, a['Open Hi-Hat']),
        9: (rom_b, b['Clap']), 14: (rom_b, b['Ride']), 8: (rom_b, b['Cowbell']),
        13: (rom_b, b['Crash']),
    }
    out: dict[int, np.ndarray] = {}
    for pad in range(16):
        if pad in mapping:
            path, (start, end) = mapping[pad]
            out[pad] = decode(path, 'signed8', start, 1, 20000)[:end - start]
            if len(out[pad]) < 16:
                out[pad] = np.zeros(16, dtype=np.float32)
        else:
            out[pad] = np.zeros(16, dtype=np.float32)
    return out


def samples_sp12() -> dict[int, np.ndarray]:
    """16 pads desde los 24 instrumentos verificados de las EPROM del SP-12.

    Seleccion curada: una instancia por familia y sin duplicados de tono. No es
    un layout de hardware medido; la calibracion DSP sigue `measured=false`.
    """
    with (SP12_EXPORTS / 'sp12_rom_map.csv').open(newline='', encoding='utf-8') as f:
        rows = {int(r['idx']): r for r in csv.DictReader(f)}
    # kick, snare, clap, rim, low/mid/high tom, cowbell, e_tom, e_snare,
    # tom 2, closed/open/pedal hat, crash, ride
    pad_to_idx = (0, 2, 19, 6, 11, 10, 8, 7, 12, 5, 9, 18, 16, 23, 21, 17)
    if len({rows[i]['family'] for i in pad_to_idx}) != 11:
        raise ValueError('SP-12: la seleccion no cubre las 11 familias')
    out: dict[int, np.ndarray] = {}
    for pad, idx in enumerate(pad_to_idx):
        path = SP12_EXPORTS / rows[idx]['instrument_wav']
        sr, wav = read_wav(path)
        if sr != 27500:
            raise ValueError(f'SP-12 {path.name}: sample rate {sr} != 27500')
        out[pad] = resample(sr, wav)
    return out


def samples_dmx() -> dict[int, np.ndarray]:
    """EPROM de DMX: µ-law a 24 kHz (kick a 32 kHz); crash/ride son 4 segmentos."""
    stock = ROMS / 'Stock DMX Sounds EPROM' / 'Stock DMX Sounds EPROM'
    cymbals = ROMS / 'Standard DMX Cymbals Sound EPROM' / 'Standard DMX Cymbals Sound EPROM'

    def eprom(folder: Path, name: str) -> np.ndarray:
        return rom_values(folder / f'{name}.BIN', 'mulaw')

    kick = eprom(stock, '21KICK')
    snare = eprom(stock, 'SNARE6')
    tom_lo = eprom(stock, 'STOM5')
    tom_mid = eprom(stock, 'SFLTOM2')
    hat = eprom(stock, 'HAT1A')
    shaker = eprom(stock, 'SHAKE6')
    stick = eprom(stock, 'STIK')
    crash = np.concatenate([eprom(cymbals, f'CRASH{i}') for i in range(1, 5)])
    ride = np.concatenate([eprom(cymbals, f'RIDE2A{i}') for i in range(1, 5)])
    return {
        0: resample_vals(32000, kick), 1: resample_vals(32000, kick),
        2: resample_vals(24000, snare), 3: resample_vals(24000, snare),
        4: resample_vals(24000, tom_lo), 5: resample_vals(24000, tom_mid),
        6: resample_vals(24000, tom_lo), 7: resample_vals(24000, stick),
        8: resample_vals(24000, shaker), 9: resample_vals(24000, stick),
        10: resample_vals(24000, shaker), 11: resample_vals(24000, hat),
        12: resample_vals(24000, hat), 13: resample_vals(24000, crash),
        14: resample_vals(24000, ride), 15: resample_vals(24000, tom_lo),
    }


def samples_dx() -> dict[int, np.ndarray]:
    """EPROM de DX: µ-law de la familia DMX; clap/crash/ride desde WAV del banco.

    Los WAV historicos de DX pasan por EG/VCA, por lo que la correlacion con las
    EPROM es parcial (0.5-0.75) y no byte-identica como en DMX. Los offsets y
    tasas se eligieron por la mejor correlacion parcial; no es medicion propia.
    """
    base = ROMS / 'Oberheim DMX Stock DX Sounds EPROM dump' / 'Oberheim DMX Stock DX Sounds EPROM dump'

    def eprom(name: str, offset: int, rate: int) -> np.ndarray:
        return decode(base / f'{name}.BIN', 'mulaw', offset, 1, rate)

    refs = pads_from_waves(7)
    out = {
        0: eprom('KICK64', 129, 32000), 1: eprom('KICK64', 129, 32000),
        2: eprom('FATSNARE', 83, 32000), 3: eprom('REGSNAR', 173, 32000),
        4: eprom('TIMBALE', 2621, 32000), 5: eprom('DXTOM', 8033, 25000),
        6: eprom('CONGA', 5, 24000), 7: eprom('TAMBRIM', 179, 24000),
        8: eprom('COWBELL', 0, 32000),
        10: eprom('DXSHAKE', 5315, 24000),
        11: eprom('DXHATS', 21, 25000), 12: eprom('DXHATS', 5713, 32000),
        15: eprom('DXHATS', 5784, 24000),
    }
    for pad in (9, 13, 14):
        out[pad] = resample(*refs[pad])
    return out


def samples_searched(model: int, path: Path, mode: str, rates: list[int]) -> dict[int, np.ndarray]:
    refs = pads_from_waves(model)
    out: dict[int, np.ndarray] = {}
    for pad in range(16):
        if pad in refs:
            verify, off, rate, a = find_region(refs[pad], path, mode, rates)
            out[pad] = a if verify > 0.7 else resample(*refs[pad])
        else:
            out[pad] = np.zeros(16, dtype=np.float32)
    return out


def pick_samples() -> list[dict[int, np.ndarray]]:
    d505 = ROMS / 'Roland TR-505_Sound_Rom' / 'Roland TR-505_Sound_Rom' / 'TR-505_RawRomDump_Decoded.BIN'
    d626 = ROMS / 'Roland TR-626_Sound_Rom' / 'Roland TR-626_Sound_Rom' / 'TR-626_Sound_Rom_UnScrambled.bin'
    all_samples = [
        samples707(),
        samples_tr727(),
        samples_searched(2, d505, 'dac8', [25000, 26040, 30000, 31400, 31800, 32000]),
        samples_searched(3, d626, 'dac8', [25000, 24750, 26040]),
        samples_sp12(),
        samples_dmx(),
        samples_rz1(),
        samples_dx(),
        {p: resample(*w) for p, w in pads_from_waves(8).items()},
        {p: resample(*w) for p, w in pads_from_waves(9).items()},
    ]
    for model, pads in enumerate(all_samples):
        fallback = max((p for p in pads if len(pads[p]) > 100), default=0)
        for pad in range(16):
            if len(pads.get(pad, [])) <= 100:
                pads[pad] = pads.get(fallback, np.zeros(16, dtype=np.float32)).copy()
    return all_samples


def emit(all_samples: list[dict[int, np.ndarray]]) -> str:
    lines = ['// Generado por Scripts/generate_tr_drums_rom_samples.py. No editar a mano.',
             '#pragma once', '#include <cstddef>', '#include <cstdint>', '',
             'namespace abd::trdrums::romdata', '{', 'inline constexpr char kSamples[] =']
    blob = bytearray()
    regions = []
    for model, pads in enumerate(all_samples):
        for pad in range(16):
            q = np.clip(np.round(pads[pad][:FRAMES].astype(np.float64) * 32767.0),
                        -32768, 32767).astype('<i2')
            regions.append((model, pad, len(blob), len(q)))
            blob.extend(q.tobytes())
    for i in range(0, len(blob), 8192):
        esc = ''.join(f'\\x{b:02x}' for b in blob[i:i + 8192])
        lines.append(f'    "{esc}"')
    lines += ['    ;', f'inline constexpr std::size_t kSampleBytes = {len(blob)};',
              'struct Region { std::uint8_t model; std::uint8_t pad; '
              'std::uint32_t offset; std::uint32_t frames; };',
              'inline constexpr Region kRegions[] = {']
    lines += [f'    {{{m}, {p}, {o}, {n}}},' for m, p, o, n in regions]
    lines += ['};', '} // namespace abd::trdrums::romdata', '']
    return '\n'.join(lines)


def main() -> None:
    header = emit(pick_samples())
    OUT.write_text(header, encoding='utf-8', newline='\n')
    print(f'escrito {OUT} ({len(header.splitlines())} lineas, {len(header)} bytes)')


if __name__ == '__main__':
    main()
