#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Genera los 19 bancos de expansion Roland SR-JV80 desde el rompack original.

Geometria verificada en las 19 imagenes de 8 MiB de `jv880_rompack_v1.zip`:

* Scrambling JV/SR-JV80 (`width=8` de `descramble.c`). `AA` scatter de los 20
  bits bajos de direccion (bits superiores conservados) y `DD` gather de los
  8 bits de dato. Ambas permutaciones son biyecciones.
* Cabecera BE tras descrambled: `wd_cnt=u16@0x60`, `wd_off=u32@0x80`,
  `ms_cnt=u16@0x62`, `ms_off=u32@0x84`, `p_cnt=u16@0x66`, `p_off=u32@0x8C`,
  `d_cnt=u16@0x68`, `d_off=u32@0x90`.
* Descriptor = 18 B: flag `+0`, `start/loop/end` BE24 en `+1..+3`, `+4..+6`,
  `+7..+9`, `loopType +0x0C`, `rootKey +0x0D`.
* Multisample = 0x3C B: nombre 12 B, 16 zonas y 16 indices BE16 de descriptor
  (terminador `0xFFFF`). `WebUI/public/banks/jv880/index.json` guarda en
  `c4Waves` el descriptor+1 de cada multisample.
* Patch = 0x16A B: nombre 12 B + common 14 B + 4 tones de 84 B. En cada tone,
  `flags[0]&3` es waveGroup y `+1` el waveNumber; si group==0 la onda es la ROM
  interna JV-880, si group!=0 es un multisample de esta tarjeta.
* Rhythm kit = 2684 B = 61 RhythmTone de 44 B, notas 36..96.
* Audio: **FCE-DPCM de hardware JV**, identico al de las WaveROM internas (§5.3).
  El byte de escala esta en `((idx & 0xFFFFF) >> 5) | (idx & 0xF00000)`; el nibble
  elegido por `(idx & 0x10)` da `delta = (samp << 10) >> ((10 - nibble) & 15)`.
  Cada descriptor integra sus deltas con el acumulador saturante de 20 bits
  (`addclip20`), elimina la continua y emite PCM16 mono a 32000 Hz.

Los waveId se crean **en orden de tabla de descriptores**: el descriptor `i`
es siempre `w_{i+1:04d}`. Asi `c4Waves[j]` (descriptor+1) apunta a la onda
correcta sin desplazamientos.

Uso:
    python extract_and_build_srjv80_banks.py
"""
from __future__ import annotations

import json
import shutil
import zipfile
from pathlib import Path

import numpy as np

from abdbank_contract import category_for, contract_problems
from rom_bank_common import BankBuilder, build_and_write, printable, read_pcm16_wav, validate_bank

ROOT = Path(__file__).resolve().parents[1]
ROM_ZIP = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\jv\jv880_rompack_v1.zip")
BANKS_DIR = ROOT / "WebUI" / "public" / "banks"
INDEX_JSON = BANKS_DIR / "index.json"
JV880_INDEX = BANKS_DIR / "jv880" / "index.json"
PENDING = BANKS_DIR / "PENDING"
ACTIVE = BANKS_DIR

RATE = 32000
DESC_SIZE, DESC_STRIDE = 18, 18
MS_SIZE = 0x3C
PATCH_SIZE, TONE_SIZE, TONE_COUNT = 0x16A, 84, 4
PATCH_COMMON = PATCH_SIZE - TONE_COUNT * TONE_SIZE - 12  # 14
KIT_SIZE, RHYTHM_TONES, RHYTHM_SIZE = 2684, 61, 44
FIRST_NOTE = 36
MAX_DIFF_NORM = 0.5  # salto maximo |x[k]-x[k-1]| / 32768 permitido en cada onda

# (bankId, filename, nombre legible, prefijo del .bin en el ZIP)
BANKS = [
    ("roland_sr_jv80_01_pop", "Roland_SR_JV80_01_Pop.abdbank", "Roland SR-JV80-01 Pop", "SR-JV80-01"),
    ("roland_sr_jv80_02_orchestral", "Roland_SR_JV80_02_Orchestral.abdbank", "Roland SR-JV80-02 Orchestral", "SR-JV80-02"),
    ("roland_sr_jv80_03_piano", "Roland_SR_JV80_03_Piano.abdbank", "Roland SR-JV80-03 Piano", "SR-JV80-03"),
    ("roland_sr_jv80_04_vintage_synth", "Roland_SR_JV80_04_Vintage_Synth.abdbank", "Roland SR-JV80-04 Vintage Synth", "SR-JV80-04"),
    ("roland_sr_jv80_05_world", "Roland_SR_JV80_05_World.abdbank", "Roland SR-JV80-05 World", "SR-JV80-05"),
    ("roland_sr_jv80_06_dance", "Roland_SR_JV80_06_Dance.abdbank", "Roland SR-JV80-06 Dance", "SR-JV80-06"),
    ("roland_sr_jv80_07_super_sound_set", "Roland_SR_JV80_07_Super_Sound_Set.abdbank", "Roland SR-JV80-07 Super Sound Set", "SR-JV80-07"),
    ("roland_sr_jv80_08_keyboards_60s70s", "Roland_SR_JV80_08_Keyboards_60s70s.abdbank", "Roland SR-JV80-08 Keyboards 60s70s", "SR-JV80-08"),
    ("roland_sr_jv80_09_session", "Roland_SR_JV80_09_Session.abdbank", "Roland SR-JV80-09 Session", "SR-JV80-09"),
    ("roland_sr_jv80_10_bass_drum", "Roland_SR_JV80_10_Bass_Drum.abdbank", "Roland SR-JV80-10 Bass Drum", "SR-JV80-10"),
    ("roland_sr_jv80_11_techno", "Roland_SR_JV80_11_Techno.abdbank", "Roland SR-JV80-11 Techno", "SR-JV80-11"),
    ("roland_sr_jv80_12_hiphop", "Roland_SR_JV80_12_HipHop.abdbank", "Roland SR-JV80-12 HipHop", "SR-JV80-12"),
    ("roland_sr_jv80_13_vocal", "Roland_SR_JV80_13_Vocal.abdbank", "Roland SR-JV80-13 Vocal", "SR-JV80-13"),
    ("roland_sr_jv80_14_asia", "Roland_SR_JV80_14_Asia.abdbank", "Roland SR-JV80-14 Asia", "SR-JV80-14"),
    ("roland_sr_jv80_15_special_fx", "Roland_SR_JV80_15_Special_FX.abdbank", "Roland SR-JV80-15 Special FX", "SR-JV80-15"),
    ("roland_sr_jv80_16_orchestral_ii", "Roland_SR_JV80_16_Orchestral_II.abdbank", "Roland SR-JV80-16 Orchestral II", "SR-JV80-16"),
    ("roland_sr_jv80_17_country", "Roland_SR_JV80_17_Country.abdbank", "Roland SR-JV80-17 Country", "SR-JV80-17"),
    ("roland_sr_jv80_18_latin", "Roland_SR_JV80_18_Latin.abdbank", "Roland SR-JV80-18 Latin", "SR-JV80-18"),
    ("roland_sr_jv80_19_house", "Roland_SR_JV80_19_House.abdbank", "Roland SR-JV80-19 House", "SR-JV80-19"),
]

AA = [2, 0, 3, 4, 1, 9, 13, 10, 18, 17, 6, 15, 11, 16, 8, 5, 12, 7, 14, 19]
DD = [2, 0, 4, 5, 7, 6, 3, 1]

_i20 = np.arange(1 << 20, dtype=np.uint32)
ADDR8 = np.zeros_like(_i20)
for _out, _in in enumerate(AA):
    ADDR8 |= ((_i20 >> _in) & 1) << _out

_i8 = np.arange(256, dtype=np.uint16)
DATA8 = np.zeros_like(_i8, dtype=np.uint8)
for _out, _in in enumerate(DD):
    DATA8 |= ((_i8 >> _in) & 1) << _out


def descramble(raw: bytes) -> np.ndarray:
    out = np.empty(len(raw), dtype=np.uint8)
    src = np.frombuffer(raw, dtype=np.uint8)
    idx = np.arange(len(raw), dtype=np.uint32)
    out[(idx & 0xFFF00000) | ADDR8[idx & 0xFFFFF]] = DATA8[src]
    return out


def fce_deltas(b: np.ndarray, start: int, end: int) -> np.ndarray:
    """Deltas FCE de hardware para el rango [start, end) ya descrambled."""
    idx = np.arange(start, end, dtype=np.uint32)
    shift_addr = ((idx & 0xFFFFF) >> 5) | (idx & 0xF00000)
    shift = b[shift_addr].astype(np.int64)
    nibble = np.where((idx & 0x10) != 0, (shift >> 4) & 0x0F, shift & 0x0F)
    samp = b[start:end].astype(np.int8).astype(np.int64)
    preshift = samp << 10
    shift_val = (10 - nibble) & 15
    return ((preshift << 1) >> shift_val) >> 1


def decode_hw_segment(deltas: np.ndarray) -> np.ndarray:
    """Integracion saturante de 20 bits + zero-mean + PCM16 (vectorial)."""
    d = deltas.astype(np.int64) & 0xFFFFF
    d = np.where(d & 0x80000, d - 0x100000, d).astype(np.int64)
    acc = np.clip(np.cumsum(d, dtype=np.int64), -(1 << 19), (1 << 19) - 1)
    buf = np.clip(acc >> 4, -32768, 32767)
    mean_val = int(round(float(np.mean(buf))))
    return np.clip(buf - mean_val, -32768, 32767).astype("<i2")


def be16(b: np.ndarray, o: int) -> int:
    return (int(b[o]) << 8) | int(b[o + 1])


def be24(b: np.ndarray, o: int) -> int:
    return (int(b[o]) << 16) | (int(b[o + 1]) << 8) | int(b[o + 2])


def be32(b: np.ndarray, o: int) -> int:
    return (int(b[o]) << 24) | (int(b[o + 1]) << 16) | (int(b[o + 2]) << 8) | int(b[o + 3])


def ascii_name(b: np.ndarray, o: int, n: int, fallback: str) -> str:
    return printable(bytes(int(x) for x in b[o:o + n]).decode("latin-1"), fallback, n)


def c4_by_expansion() -> dict[str, list[int]]:
    entries = json.loads(JV880_INDEX.read_text(encoding="utf-8"))
    return {str(e["expBankId"]): [int(x) for x in e.get("c4Waves", [])]
            for e in entries if e.get("expBankId")}


def read_counts(raw: bytes) -> dict:
    b = descramble(raw)
    return {
        "wd_cnt": be16(b, 0x60), "wd_off": be32(b, 0x80),
        "ms_cnt": be16(b, 0x62), "ms_off": be32(b, 0x84),
        "pcnt": be16(b, 0x66), "p_off": be32(b, 0x8C),
        "dcnt": be16(b, 0x68), "d_off": be32(b, 0x90),
    }


def register_index(infos: list[dict]) -> None:
    """Anade (o sustituye) las 19 entradas conservando el resto del indice."""
    entries = json.loads(INDEX_JSON.read_text(encoding="utf-8"))
    positions = {}
    for i, e in enumerate(entries):
        if e.get("id") in {x["id"] for x in infos} or e.get("filename") in {x["filename"] for x in infos}:
            positions[e.get("id")] = i
    for info in infos:
        item = {
            "id": info["id"],
            "name": info["name"],
            "filename": info["filename"],
            "author": "Roland SR-JV80 ROM / ABDSynths",
            "description": (
                f"{info['wd_cnt']} descriptores FCE-DPCM de hardware -> PCM16 32 kHz, "
                f"{info['ms_cnt']} multisamples, {info['pcnt']} patches, "
                f"{info['dcnt']} drum kits; waveId = indice de descriptor + 1 "
                f"(alineado con c4Waves de jv880/index.json)"
            ),
        }
        if info["id"] in positions:
            entries[positions[info["id"]]] = item
        else:
            positions[info["id"]] = len(entries)
            entries.append(item)
    INDEX_JSON.write_text(json.dumps(entries, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def build_bank(rom_name: str, info: dict, c4: list[int]) -> tuple[dict, dict]:
    raw = zipfile.ZipFile(ROM_ZIP).read(rom_name)
    b = descramble(raw)

    wd_cnt, wd_off = be16(b, 0x60), be32(b, 0x80)
    ms_cnt, ms_off = be16(b, 0x62), be32(b, 0x84)
    p_cnt, p_off = be16(b, 0x66), be32(b, 0x8C)
    d_cnt, d_off = be16(b, 0x68), be32(b, 0x90)
    info.update(wd_cnt=wd_cnt, wd_off=wd_off, ms_cnt=ms_cnt, ms_off=ms_off,
                pcnt=p_cnt, p_off=p_off, dcnt=d_cnt, d_off=d_off)

    builder = BankBuilder(info["id"], info["name"], "Roland SR-JV80 ROM / ABDSynths")

    # Ondas: ENA orden de la tabla de descriptores, sin saltos ni reordenacion.
    stats = {"valid_desc": 0, "invalid_desc": 0, "internal_waves": 0,
             "exp_waves": 0, "silence_desc": 0}
    rms_values: list[float] = []
    for di in range(wd_cnt):
        o = wd_off + di * DESC_SIZE
        flag, start, loop, end = int(b[o]), be24(b, o + 1), be24(b, o + 4), be24(b, o + 7)
        loop_type, root = int(b[o + 12]), int(b[o + 13])
        valid = 0 <= start <= loop <= end < b.size and (end - start) >= 2
        if valid:
            src = decode_hw_segment(fce_deltas(b, start, end))
            stats["valid_desc"] += 1
        else:
            src = np.zeros(2, dtype=np.int16)
            stats["invalid_desc"] += 1
        n = int(src.size)
        ls = min(max(0, loop - start if valid else 0), n - 1)
        le = max(ls + 1, min(n, end - start if valid else n))
        rms = float(np.sqrt(np.mean(src.astype(np.float64) ** 2)))
        if rms > 0.0:
            rms_values.append(rms)
        else:
            stats["silence_desc"] += 1
        builder.add_wave(
            src, RATE,
            name=f"SRJV80 Desc {di + 1:04d}",
            root_key=root if valid else 60,
            fine_cents=0.0,
            loop_start=ls,
            loop_end=le,
            play_mode="forward" if valid and loop < end else "oneshot",
            srjv80Card=info["name"],
            srjv80DescriptorIndex=di,
            srjv80DescriptorValid=valid,
            jvDescriptorIndex=di,
            jvDescriptorOffset=o,
            jvStartAddress=start,
            jvLoopAddress=loop,
            jvEndAddress=end,
            jvFlag=flag,
            jvAudioCodec="fce_dpcm_hw20",
            jvLoopType=loop_type,
            jvRootKey=root,
            jvByte14=int(b[o + 14]),
            jvByte15=int(b[o + 15]),
            jvByte16=int(b[o + 16]),
            jvByte17=int(b[o + 17]),
        )

    wave_id = lambda di: f"w_{di + 1:04d}"

    # Multisamples: nombre + zonas + indices BE16 de descriptores.
    for m in range(ms_cnt):
        o = ms_off + m * MS_SIZE
        name = ascii_name(b, o, 12, f"SR-JV80 Wave {m + 1:03d}")
        zones = [int(x) for x in b[o + 0x0C:o + 0x1C]]
        desc: list[int] = []
        for k in range(16):
            di = be16(b, o + 0x1C + 2 * k)
            if di != 0xFFFF and di < wd_cnt and di not in desc:
                desc.append(di)
        wids = [wave_id(di) for di in desc[:4]]
        if not wids:
            continue
        builder.add_tone(
            name, wids, category=category_for(name), structure_mode="parallel",
            srjv80Card=info["name"],
            srjv80MultisampleIndex=m,
            jvDescriptorIndices=desc,
            jvKeyZones=zones,
            c4Wave=(c4[m] if m < len(c4) else None),
            jvWaveSource="expansion",
        )

    # Patches: 4 tones de 84 B; waveGroup 0 = ROM2 interna, !=0 = tarjeta.
    for p in range(p_cnt):
        o = p_off + p * PATCH_SIZE
        name = ascii_name(b, o, 12, f"SR-JV80 Patch {p + 1:03d}")
        wids: list[str] = []
        groups: list[int] = []
        numbers: list[int] = []
        sources: list[str] = []
        for t in range(TONE_COUNT):
            to = o + 12 + PATCH_COMMON + t * TONE_SIZE
            group = int(b[to]) & 3
            number = int(b[to + 1])
            if group == 0:
                sources.append("internal_rom2")
                stats["internal_waves"] += 1
            else:
                stats["exp_waves"] += 1
            groups.append(group)
            numbers.append(number)
            if group == 0 or number >= len(c4):
                continue
            di = c4[number] - 1
            if 0 <= di < wd_cnt:
                wids.append(wave_id(di))
        if not wids:
            continue
        builder.add_tone(
            name, wids, category=category_for(name), structure_mode="parallel",
            srjv80Card=info["name"],
            srjv80PatchIndex=p,
            jvWaveGroups=groups,
            jvWaveNumbers=numbers,
            jvWaveSources=sources,
        )

    # Drum kits: 61 RhythmTone de 44 B.
    for k in range(d_cnt):
        ko = d_off + k * KIT_SIZE
        slots: list[dict] = []
        for n in range(RHYTHM_TONES):
            to = ko + n * RHYTHM_SIZE
            group = int(b[to]) & 3
            number = int(b[to + 1])
            if group == 0 or number >= len(c4):
                continue
            di = c4[number] - 1
            if not 0 <= di < wd_cnt:
                continue
            slots.append({
                "midiNote": FIRST_NOTE + n,
                "name": f"SRJV80 Rhythm {n + 1:02d}",
                "waveId": wave_id(di),
                "srjv80WaveNumber": number,
                "srjv80WaveGroup": group,
            })
        if slots:
            builder.add_kit(
                f"{info['name']} Rhythm {k + 1}", slots,
                drum_map_mode="roland_gs_mc", category=8,
                srjv80Card=info["name"], srjv80KitIndex=k,
                source=f"{rom_name} @0x{d_off + k * KIT_SIZE:06X}",
            )

    out = PENDING / info["filename"]
    report = build_and_write(builder, out)
    report["rms_min"] = round(min(rms_values), 1) if rms_values else 0.0
    report["rms_mean"] = round(float(np.mean(rms_values)), 1) if rms_values else 0.0
    report.update(stats)
    return report, {"manifest": builder.manifest, "pending": out}


def verify_all_waves(path: Path) -> dict:
    """Verifica contrato, PCM16/32 kHz y saltos sample-a-sample de TODAS las ondas."""
    with zipfile.ZipFile(path) as z:
        manifest = json.loads(z.read("manifest.json").decode("utf-8"))
        problems = contract_problems(manifest)
        if problems:
            raise RuntimeError(f"{path.name}: contrato {problems[:5]}")
        waves = manifest["wavePool"]
        expected = [f"w_{i + 1:04d}" for i in range(len(waves))]
        if [w["id"] for w in waves] != expected:
            raise RuntimeError(f"{path.name}: waveIds no consecutivos")
        max_diff = 0.0
        bad: list[tuple[str, float]] = []
        rms_min = float("inf")
        silent = 0
        for w in waves:
            samples, rate = read_pcm16_wav(z.read(w["assetUriLeft"]))
            if rate != RATE:
                raise RuntimeError(f"{path.name}: {w['id']} sample rate {rate}")
            if samples.size < 2:
                raise RuntimeError(f"{path.name}: {w['id']} menos de 2 frames")
            d = float(np.max(np.abs(np.diff(samples.astype(np.int32))))) / 32768.0
            if d > max_diff:
                max_diff = d
            if d > MAX_DIFF_NORM:
                bad.append((w["id"], d))
            rms = float(np.sqrt(np.mean(samples.astype(np.float64) ** 2)))
            rms_min = min(rms_min, rms)
            if rms == 0.0:
                silent += 1
        if bad:
            raise RuntimeError(f"{path.name}: maxDiff>0.5 en {bad[:5]}")
    return {"max_diff": round(max_diff, 5), "rms_min": round(rms_min, 1),
            "silent": silent, "waves": len(waves)}


def main() -> int:
    c4 = c4_by_expansion()
    z = zipfile.ZipFile(ROM_ZIP)
    infos: list[dict] = []
    for bank_id, filename, name, prefix in BANKS:
        matches = [n for n in z.namelist() if n.upper().startswith(prefix.upper())]
        if len(matches) != 1:
            raise RuntimeError(f"{prefix}: {len(matches)} ROMs en el ZIP")
        info = {"id": bank_id, "filename": filename, "name": name, "rom": matches[0]}
        info.update(read_counts(z.read(matches[0])))
        infos.append(info)

    register_index(infos)

    reports: list[dict] = []
    for info in infos:
        c4waves = c4.get(info["id"], [])
        if not c4waves:
            raise RuntimeError(f"{info['id']}: sin c4Waves en jv880/index.json")
        report, _ = build_bank(info["rom"], info, c4waves)
        active = ACTIVE / info["filename"]
        shutil.copyfile(PENDING / info["filename"], active)
        if (PENDING / info["filename"]).read_bytes() != active.read_bytes():
            raise RuntimeError(f"{info['filename']}: copia no byte-identica")
        check = validate_bank(active)
        if check["status"] != "VALIDADO":
            raise RuntimeError(f"{info['filename']}: validacion fallida")
        with zipfile.ZipFile(active) as zf:
            manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
        if manifest["bankId"] != info["id"]:
            raise RuntimeError(f"{info['filename']}: bankId {manifest['bankId']}")
        verified = verify_all_waves(active)
        report.update(verified)
        report["id"] = info["id"]
        reports.append(report)
        print(f"{info['filename']}: wd={info['wd_cnt']} ms={info['ms_cnt']} "
              f"p={info['pcnt']} d={info['dcnt']} waves={report['waves']} "
              f"tones={report['tones']} kits={report['kits']} slots={report['slots']} "
              f"mb={report['mb']} maxDiff={report['max_diff']} "
              f"rms_min={report['rms_min']} silent={report['silent']}")

    print("TOTAL bancos", len(reports), "MB", round(sum(r["mb"] for r in reports), 1))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
