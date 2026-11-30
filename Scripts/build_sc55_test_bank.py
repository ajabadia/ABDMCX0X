#!/usr/bin/env python3
"""Build a quick test .abdbank from Roland SC / MC sample resources.

Creates:
  sc55_quick_test.abdbank (uncompressed zip / STORED)
  - manifest.json: wavePool, Standard GS Drum Kit (with hi-hat choking muteGroup 1), chromatic tones
  - samples/*.wav: genuine Roland one-shots
"""

import json
import os
import shutil
import wave
import zipfile
from pathlib import Path

ROLAND_MC303_SAMPLES = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\samples\Roland MC-303")
ROLAND_ONESHOTS = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland\samples\Roland MC303 - Roland MC303 Oneshots")
OUTPUT_BANK = Path(r"D:\desarrollos\ABDSynths\ABDMCX0X\sc55_quick_test.abdbank")

# Drum map: (midiNote, filename, name, muteGroup, sourceDir)
DRUM_SLOTS = [
    (35, "Drybd1.wav", "AcousticBD", 0, ROLAND_MC303_SAMPLES),
    (36, "Drybd2.wav", "BassDrum1", 0, ROLAND_MC303_SAMPLES),
    (37, "Rimshot.wav", "SideStick", 0, ROLAND_MC303_SAMPLES),
    (38, "Drysd1.wav", "AcousticSD", 0, ROLAND_MC303_SAMPLES),
    (39, "Hardclap.wav", "HandClap", 0, ROLAND_MC303_SAMPLES),
    (40, "Drysd2.wav", "ElectricSD", 0, ROLAND_MC303_SAMPLES),
    (41, "Aclotom1.wav", "LowFloorTom", 0, ROLAND_MC303_SAMPLES),
    (42, "Realch1.wav", "ClosedHiHat", 1, ROLAND_MC303_SAMPLES),
    (43, "Aclotom2.wav", "HighFloorTom", 0, ROLAND_MC303_SAMPLES),
    (44, "Realph1.wav", "PedalHiHat", 1, ROLAND_MC303_SAMPLES),
    (45, "Acmidtom.wav", "LowTom", 0, ROLAND_MC303_SAMPLES),
    (46, "Realoh1.wav", "OpenHiHat", 1, ROLAND_MC303_SAMPLES),
    (47, "Acmidtm2.wav", "LowMidTom", 0, ROLAND_MC303_SAMPLES),
    (48, "Achitom1.wav", "HiMidTom", 0, ROLAND_MC303_SAMPLES),
    (49, "Ridecym2.wav", "CrashCymbal", 0, ROLAND_MC303_SAMPLES),
    (50, "Achitom2.wav", "HighTom", 0, ROLAND_MC303_SAMPLES),
    (51, "Ridecymb.wav", "RideCymbal", 0, ROLAND_MC303_SAMPLES),
    (53, "Ridecym2.wav", "RideBell", 0, ROLAND_MC303_SAMPLES),
    (54, "Tambouri.wav", "Tambourine", 0, ROLAND_MC303_SAMPLES),
    (56, "Cowbell.wav", "Cowbell", 0, ROLAND_MC303_SAMPLES),
    (69, "Cabasado.wav", "Cabasa", 0, ROLAND_MC303_SAMPLES),
    (70, "Maracas.wav", "Maracas", 0, ROLAND_MC303_SAMPLES),
    (75, "Claves.wav", "Claves", 0, ROLAND_MC303_SAMPLES),
]

# Chromatic tone samples: (id, filename, name, rootKey, sourceDir)
CHROMATIC_TONES = [
    ("w_0100", "Roland MC303 - Roland MC303 Oneshots - 182 Orchastra Hit Line.wav", "OrchHit", 60, ROLAND_ONESHOTS),
    ("w_0101", "Roland MC303 - Roland MC303 Oneshots - 97 Brass hit Line.wav", "BrassHit", 60, ROLAND_ONESHOTS),
]


def build_bank():
    print(f"Building quick test bank -> {OUTPUT_BANK}")
    wave_pool = []
    drum_slots_json = []
    sample_files_to_pack = []

    # 1. Process drum slots
    for note, filename, name, mute, src_dir in DRUM_SLOTS:
        src_path = src_dir / filename
        if not src_path.exists():
            raise FileNotFoundError(f"Missing sample: {src_path}")
        wave_id = f"w_{note:04d}"
        wave_pool.append({
            "id": wave_id,
            "name": name,
            "rootKey": note,
            "fineTuneCents": 0.0,
            "loopStartFrame": 0,
            "loopEndFrame": 0,
            "playMode": "oneshot",
        })
        drum_slots_json.append({
            "midiNote": note,
            "name": name,
            "toneId": wave_id,
            "muteGroup": mute,
            "cutoffHzOverride": 16000.0,
            "triggerMode": "one_shot",
        })
        sample_files_to_pack.append((src_path, f"samples/{wave_id}.wav"))

    # 2. Process chromatic tones
    for wave_id, filename, name, root_key, src_dir in CHROMATIC_TONES:
        src_path = src_dir / filename
        if not src_path.exists():
            raise FileNotFoundError(f"Missing sample: {src_path}")
        wave_pool.append({
            "id": wave_id,
            "name": name,
            "rootKey": root_key,
            "fineTuneCents": 0.0,
            "loopStartFrame": 0,
            "loopEndFrame": 0,
            "playMode": "oneshot",
        })
        sample_files_to_pack.append((src_path, f"samples/{wave_id}.wav"))

    # Note: RomplerBankLoader expects `{"id":` without spaces after `{`
    manifest = {
        "schemaVersion": "1.0.0",
        "formatId": "abd_structured_rompler",
        "bankName": "Roland_SC55_TestBank",
        "author": "Roland / ABDSynths",
        "wavePool": wave_pool,
        "tones": [
            {
                "id": "tone_001",
                "name": "OrchestraHit",
                "waveId": "w_0100",
                "structureMode": 0,
                "outputCharacter": 1,
            },
            {
                "id": "tone_002",
                "name": "BrassHit",
                "waveId": "w_0101",
                "structureMode": 0,
                "outputCharacter": 1,
            },
        ],
        "drumKits": [
            {
                "id": "kit_001",
                "name": "StandardGSKit",
                "slots": drum_slots_json,
            }
        ],
    }

    # Format JSON with single-line objects matching McxPhase4Tests.cpp exactly
    wave_lines = ",\n    ".join([
        json.dumps(w) for w in wave_pool
    ])
    drum_lines = ",\n        ".join([
        json.dumps(s) for s in drum_slots_json
    ])
    tone_lines = ",\n    ".join([
        json.dumps({
            "id": "tone_001",
            "name": "OrchestraHit",
            "waveId": "w_0100",
            "structureMode": 0,
            "outputCharacter": 1,
        }),
        json.dumps({
            "id": "tone_002",
            "name": "BrassHit",
            "waveId": "w_0101",
            "structureMode": 0,
            "outputCharacter": 1,
        }),
    ])

    manifest_str = f"""{{
  "schemaVersion": "1.0.0",
  "formatId": "abd_structured_rompler",
  "bankName": "Roland_SC55_TestBank",
  "author": "Roland / ABDSynths",
  "wavePool": [
    {wave_lines}
  ],
  "tones": [
    {tone_lines}
  ],
  "drumKits": [
    {{
      "id": "kit_001",
      "name": "StandardGSKit",
      "slots": [
        {drum_lines}
      ]
    }}
  ]
}}"""

    # Build uncompressed zip
    if OUTPUT_BANK.exists():
        OUTPUT_BANK.unlink()

    from abdbank_contract import normalize_manifest_text

    manifest_str = normalize_manifest_text(
        manifest_str,
        filename=OUTPUT_BANK.name,
        wav_names=[zip_dst for _, zip_dst in sample_files_to_pack],
    )
    with zipfile.ZipFile(OUTPUT_BANK, "w", compression=zipfile.ZIP_STORED) as zf:
        zf.writestr("manifest.json", manifest_str.encode("utf-8"))
        for src_path, zip_dst in sample_files_to_pack:
            # Read source wav data
            with open(src_path, "rb") as f:
                data = f.read()
            zf.writestr(zip_dst, data)

    size_mb = OUTPUT_BANK.stat().st_size / (1024 * 1024)
    print(f"SUCCESS: Created {OUTPUT_BANK} ({size_mb:.2f} MB)")
    print(f"  Waves: {len(wave_pool)}")
    print(f"  Drum Kit Slots: {len(drum_slots_json)}")
    print(f"  Chromatic Tones: 2")


if __name__ == "__main__":
    build_bank()
