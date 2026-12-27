#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera `Roland_JV880.abdbank` desde las ROMs JV-880 reales.

Cadena verificada contra ROM, SysEx y emuladores (ver
`jv880_srjv80_and_sc_architecture.md` §§4-5 y `rom_jv_mc303_u20_audit.md` §4):

* DT1 de JV-880 (Model ID `0x46`): un tone lleva Wave Group en `+0` y
  Wave Number nibblizado en `+1/+2`: ``(hi << 4) | lo``.
* `jv880_rom2_1.0.1.bin` guarda 129 registros de onda de `0x3C` bytes desde
  `0x000004`: nombre ASCII en `+0`, zonas en `+0x0C..+0x1B` y 12 índices BE16
  de descriptores en `+0x1C`, terminados en `0xFFFF`.
* Tabla canónica de descriptores: base `0x1E40`, stride 18, 577 entradas
  (0..576). `start/loop/end` BE24 en `+1..+3`, `+4..+6`, `+7..+9`;
  `loopType` en `+0x0C`, `rootKey` MIDI en `+0x0D`.
* Cada WaveROM de 2 MiB se descrambled con `width=8` (`descramble.c`) y
  contiene dos bloques FCE-DPCM de `0xF8000` muestras en
  `0x08000..0x0FFFF` y `0x108000..0x1FFFFF`. El byte de shift está en
  ``((addr & 0xFFFFF) >> 5) | (addr & 0xF00000)``.
* Las muestras útiles son la palabra alta del PCM32 resultante; se guardan
  como PCM16 en el banco.

El kit de batería sale de `JV80_Sounds.zip!drumset.syx`: 61 bloques DT1
`00 07 <nota> 00`, con 3 checksums inválidos que se descartan.

Uso:
    python extract_and_build_jv880_bank.py
"""
from __future__ import annotations

import zipfile
from pathlib import Path

import numpy as np

from abdbank_contract import category_for
from rom_bank_common import BankBuilder, build_and_write, printable

ROMDIR = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roms\Roland JV880\Roland JV880")
SYX_ZIP = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\jv\JV80_Sounds.zip")
OUT = Path(__file__).resolve().parents[1] / "WebUI" / "public" / "banks" / "PENDING" / "Roland_JV880.abdbank"

RATE = 32000
WAVE_BASE, WAVE_STRIDE, WAVE_COUNT = 0x000004, 0x3C, 129
DESC_BASE, DESC_SIZE, DESC_COUNT = 0x001E40, 18, 577
PCM_HALVES = (0x08000, 0x108000)
PCM_LEN = 0xF8000

_ADDR8 = np.arange(1 << 21, dtype=np.uint32)


def be16(buf: bytes | bytearray, off: int) -> int:
    return (buf[off] << 8) | buf[off + 1]


def be24(buf: bytes | bytearray, off: int) -> int:
    return (buf[off] << 16) | (buf[off + 1] << 8) | buf[off + 2]


def descramble_addr8(addr: np.ndarray) -> np.ndarray:
    """Traducción vectorial de `descramble_addr8` (descramble.c, width=8)."""
    return (((addr & 0x00000801) << 1)
            | ((addr & 0x00000002) << 3)
            | ((addr & 0x00000004) >> 2)
            | ((addr & 0x00000018) >> 1)
            | ((addr & 0x000000A0) << 10)
            | ((addr & 0x00005040) << 4)
            | ((addr & 0x00000100) << 6)
            | ((addr & 0x00008200) >> 4)
            | ((addr & 0x00010400) >> 3)
            | ((addr & 0x00002000) >> 7)
            | ((addr & 0x00020000) >> 8)
            | ((addr & 0x00040000) >> 10)
            | (addr & 0xFFF80000)).astype(np.uint32)


def descramble_data8(data: np.ndarray) -> np.ndarray:
    """Traducción vectorial de `descramble_data8` (descramble.c, width=8)."""
    d = data.astype(np.uint16)
    return (((d & 0x0002) << 6)
            | ((d & 0x0008) << 3)
            | ((d & 0x0040) >> 1)
            | ((d & 0x0080) >> 3)
            | ((d & 0x0034) >> 2)
            | ((d & 0x0001) << 1)).astype(np.uint8)


def addclip20(add1: int, add2: int, cin: int = 0) -> int:
    s = (add1 + add2 + cin) & 0xFFFFF
    if ((add1 & 0x80000) != 0) and ((add2 & 0x80000) != 0) and ((s & 0x80000) == 0):
        return 0x80000
    elif ((add1 & 0x80000) == 0) and ((add2 & 0x80000) == 0) and ((s & 0x80000) != 0):
        return 0x7FFFF
    return s


def sx20(v: int) -> int:
    return v - 0x100000 if v & 0x80000 else v


def decode_hw_segment(seg_d: np.ndarray) -> np.ndarray:
    """Decodifica un segmento DPCM de onda Roland usando acumulador saturante de 20-bit y centrado."""
    n = len(seg_d)
    buf = np.empty(n, dtype=np.int16)
    ref = 0
    for k in range(n):
        d = int(seg_d[k]) & 0xFFFFF
        ref = addclip20(ref, d, 0)
        buf[k] = np.clip(sx20(ref) >> 4, -32768, 32767)
    mean_val = int(round(float(np.mean(buf))))
    return np.clip(buf.astype(np.int32) - mean_val, -32768, 32767).astype("<i2")


def decode_waverom(path: Path) -> np.ndarray:
    """Descrambled + extracción de deltas DPCM según hardware Roland JV/SC."""
    raw = np.frombuffer(path.read_bytes(), dtype=np.uint8)
    scrambled = descramble_addr8(_ADDR8[:raw.size])
    dec = np.empty_like(raw)
    dec[scrambled] = descramble_data8(raw)

    idx = np.arange(raw.size, dtype=np.uint32)
    shift_addr = ((idx & 0xFFFFF) >> 5) | (idx & 0xF00000)
    shift = dec[shift_addr].astype(np.int64)
    nibble = np.where((idx & 0x10) != 0, (shift >> 4) & 0x0F, shift & 0x0F)

    samp = dec.astype(np.int8).astype(np.int64)
    preshift = samp << 10
    shift_val = (10 - nibble) & 15
    shifted = (preshift << 1) >> shift_val
    return (shifted >> 1).astype(np.int32)


def map_pcm_address(addr: int) -> tuple[int, int, int] | None:
    """BE24 → (chip, half, sample) dentro de las regiones FCE-DPCM."""
    chip = addr >> 21
    if chip not in (0, 1):
        return None
    st = addr & 0x1FFFFF
    half = 0 if st < 0x100000 else 1
    return chip, half, st - PCM_HALVES[half]


def descriptor_table(rom: bytes) -> dict[int, dict]:
    """Lee la tabla canónica de 577 descriptores de 18 bytes."""
    out: dict[int, dict] = {}
    for i in range(DESC_COUNT):
        o = DESC_BASE + i * DESC_SIZE
        start, loop, end = be24(rom, o + 1), be24(rom, o + 4), be24(rom, o + 7)
        ms, ml, me = map_pcm_address(start), map_pcm_address(loop), map_pcm_address(end)
        if not (ms and ml and me):
            continue
        if not (ms[0] == ml[0] == me[0] and ms[1] == ml[1] == me[1]):
            continue
        a, b, c = ms[2], ml[2], me[2]
        if not (0 <= a <= b <= c <= PCM_LEN and c - a >= 2):
            continue
        out[i] = {
            "offset": o,
            "start": start,
            "loop": loop,
            "end": end,
            "chip": ms[0],
            "half": ms[1],
            "sampleStart": a,
            "loopStart": b - a,
            "length": c - a,
            "flag": rom[o],
            "loopType": rom[o + 12],
            "rootKey": rom[o + 13],
            "byte14": rom[o + 14],
            "byte15": rom[o + 15],
            "byte16": rom[o + 16],
        }
    return out


def wave_records(rom: bytes) -> list[dict]:
    """129 registros de onda de ROM2: nombre, zonas e índices de descriptores."""
    out: list[dict] = []
    for i in range(WAVE_COUNT):
        o = WAVE_BASE + i * WAVE_STRIDE
        name = printable(rom[o:o + 12].decode("latin-1"), f"JV Wave {i + 1:03d}", 12)
        zones = [int(x) for x in rom[o + 0x0C:o + 0x1C]]
        desc = []
        for k in range(12):
            d = be16(rom, o + 0x1C + 2 * k)
            if d != 0xFFFF and d not in desc:
                desc.append(d)
        out.append({"number": i, "name": name, "offset": o,
                    "zones": zones, "descriptors": desc})
    return out


def drum_slots(waves: list[dict], desc_wid: dict[int, str]) -> list[dict]:
    """61 asignaciones reales de `drumset.syx`, filtrando checksums malos."""
    data = zipfile.ZipFile(SYX_ZIP).read("drumset.syx")
    slots: list[dict] = []
    i = 0
    while True:
        s = data.find(b"\xf0", i)
        if s < 0:
            break
        e = data.find(b"\xf7", s)
        msg = data[s:e + 1]
        i = e + 1
        if len(msg) < 13:
            continue
        body, checksum = msg[5:-2], msg[-2]
        expected = (128 - (sum(body) & 127)) & 127
        if checksum != expected:
            continue
        note = msg[7]                       # dirección 00 07 <nota> 00
        group = msg[9]                      # Wave Group
        wave_number = (msg[10] << 4) | msg[11]
        if wave_number >= len(waves):
            continue
        wave = waves[wave_number]
        wids = [desc_wid[d] for d in wave["descriptors"] if d in desc_wid]
        if not wids:
            continue
        slots.append({
            "midiNote": note,
            "name": wave["name"],
            "waveId": wids[0],
            "jvWaveGroup": group,
            "jvWaveNumber": wave_number,
            "jvDescriptorIndices": wave["descriptors"],
        })
    return slots


def main() -> int:
    rom = (ROMDIR / "jv880_rom2_1.0.1.bin").read_bytes()
    decoded_deltas = [
        decode_waverom(ROMDIR / "jv880_waverom1.bin"),
        decode_waverom(ROMDIR / "jv880_waverom2.bin"),
    ]
    descriptors = descriptor_table(rom)
    waves = wave_records(rom)
    if not descriptors or not waves:
        raise RuntimeError("No se encontraron descriptores o registros de onda en ROM2")

    b = BankBuilder("roland_jv880", "Roland JV-880", "Roland ROM2 v1.01 / ABDSynths")
    desc_wid: dict[int, str] = {}
    for di, d in sorted(descriptors.items()):
        chip, half = d["chip"], d["half"]
        a, n = d["sampleStart"], d["length"]
        rom_start = PCM_HALVES[half] + a
        if rom_start + n > decoded_deltas[chip].size:
            continue
        seg_d = decoded_deltas[chip][rom_start:rom_start + n]
        pcm16 = decode_hw_segment(seg_d)
        loop_start = min(d["loopStart"], n - 1)
        wid = b.add_wave(
            pcm16, RATE,
            name=f"JV Desc {di:03d}",
            root_key=d["rootKey"],
            fine_cents=0.0,
            loop_start=loop_start,
            loop_end=n,
            play_mode="forward" if n - loop_start >= 64 else "oneshot",
            jvDescriptorIndex=di,
            jvDescriptorOffset=d["offset"],
            jvStartAddress=d["start"],
            jvLoopAddress=d["loop"],
            jvEndAddress=d["end"],
            jvLoopType=d["loopType"],
            jvFlag=d["flag"],
            jvByte14=d["byte14"],
            jvByte15=d["byte15"],
            jvByte16=d["byte16"],
        )
        desc_wid[di] = wid

    if not desc_wid:
        raise RuntimeError("Ninguna onda JV-880 extraíble de las WaveROM")

    for w in waves:
        wids = [desc_wid[d] for d in w["descriptors"] if d in desc_wid][:4]
        if not wids:
            continue
        b.add_tone(
            w["name"], wids,
            category=category_for(w["name"]),
            structure_mode="parallel",
            jvWaveNumber=w["number"],
            jvWaveGroup=0,
            jvDescriptorIndices=w["descriptors"],
            jvKeyZones=w["zones"],
            jvWaveMapping="ROM2 wave record -> BE16 descriptor index -> 18B descriptor -> FCE-DPCM WaveROM",
        )

    slots = drum_slots(waves, desc_wid)
    if slots:
        b.add_kit("JV-880 Rhythm", slots, drum_map_mode="roland_gs_mc", category=8,
                  source="JV80_Sounds.zip!drumset.syx (DT1 00 07 <nota> 00)")
        for slot, src in zip(b.manifest["drumKits"][-1]["slots"], slots):
            slot["jvWaveGroup"] = src["jvWaveGroup"]
            slot["jvWaveNumber"] = src["jvWaveNumber"]
            slot["jvDescriptorIndices"] = src["jvDescriptorIndices"]

    stats = build_and_write(b, OUT)
    print(f"ROM2 waves={len(waves)} descriptores={len(descriptors)} ondas={len(desc_wid)}")
    print(f"tonos={len(b.manifest['tones'])} kit_slots={len(slots)}")
    print(stats)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
