#!/usr/bin/env python3
"""
build_yamaha_rm1x_bank.py
Construye el banco `Yamaha_RM1x_Drums.abdbank` a partir de `RM1z Drum KITz.zip`.
Contiene los 25 kits oficiales de batería de la Yamaha RM1x (1999).
"""

import json
import os
import re
import sys
import zipfile
from pathlib import Path

SRC_ZIP = Path(r"C:\Users\ajaba\Downloads\drum machines\RM1z Drum KITz.zip")
OUT_BANK = Path(r"D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\Yamaha_RM1x_Drums.abdbank")
INDEX_JSON = Path(r"D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\index.json")

KIT_DISPLAY_NAMES = {
    "AnlgKit1": "RM1x 01 Analog Kit 1",
    "02 AnlgKit 2": "RM1x 02 Analog Kit 2",
    "RhBoxKit": "RM1x 03 Rhythm Box Kit",
    "SynthKit": "RM1x 04 Synth Drum Kit",
    "05 SE Kit": "RM1x 05 Sound Effects Kit",
    "PsychKit": "RM1x 06 Psytrance Kit",
    "AcidKit": "RM1x 07 Acid Techno Kit",
    "TechnoKit": "RM1x 08 Techno Kit",
    "AmbtKit": "RM1x 09 Ambient Kit",
    "HardKit": "RM1x 10 Hardcore Kit",
    "HouseKit": "RM1x 11 House Kit",
    "BreakKit": "RM1x 12 Breakbeat Kit",
    "JunglKit": "RM1x 13 Jungle Kit",
    "14 D&B Kit": "RM1x 14 Drum & Bass Kit",
    "15 Big Kit": "RM1x 15 Big Beat Kit",
    "16 Big Kit": "RM1x 16 Hip Hop Kit",
    "17 Aco Kit": "RM1x 17 Acoustic Kit",
    "18 Jazz Kit": "RM1x 18 Jazz Kit",
    "19 Brush Kit": "RM1x 19 Brush Kit",
    "20 Percs Kit": "RM1x 20 Percussion Kit",
    "21 BD Kit": "RM1x 21 All Bass Drums",
    "22 HH&Cyl": "RM1x 22 Hi-Hats & Cymbals",
    "23 SD Kit": "RM1x 23 All Snare Drums",
    "24 Tom Kit": "RM1x 24 Tuned Toms",
    "GM Std Kit 1": "RM1x GM Standard Kit",
}

def determine_mute_group(note: int) -> int:
    # Closed HH (42), Pedal HH (44), Open HH (46) -> Mute Group 1
    if note in (42, 44, 46):
        return 1
    # Congas: Slap/Mute (62), Open (63, 64) -> Mute Group 2
    if note in (62, 63, 64):
        return 2
    # Cuicas (78, 79) -> Mute Group 3
    if note in (78, 79):
        return 3
    # Triangles (80, 81) -> Mute Group 4
    if note in (80, 81):
        return 4
    return 0

def build_bank():
    if not SRC_ZIP.exists():
        print(f"Error: {SRC_ZIP} no encontrado")
        sys.exit(1)

    print(f"Abriendo {SRC_ZIP}...")
    with zipfile.ZipFile(SRC_ZIP, "r") as zf:
        wav_names = [f for f in zf.namelist() if f.lower().endswith(".wav") and not "__macosx" in f.lower()]
        print(f"Encontrados {len(wav_names)} WAVs.")

        # Agrupar muestras por kit
        kits_map = {}
        for w in wav_names:
            fname = w.split("/")[-1]
            # Extraer nota del final del nombre (ej. '01 AnlgKit1  036.wav')
            base = fname.replace(".wav", "").strip()
            parts = base.split()
            if not parts or not parts[-1].isdigit():
                continue
            note = int(parts[-1])
            raw_kit_name = " ".join(parts[:-1]).strip()
            # Normalizar nombre del kit
            k_key = raw_kit_name
            # quitar prefijo numerico inicial '01 ', '03 ', etc si existe
            m = re.match(r"^(\d+)\s+(.+)$", raw_kit_name)
            if m and m.group(2) in KIT_DISPLAY_NAMES:
                k_key = m.group(2)

            if k_key not in kits_map:
                kits_map[k_key] = []
            kits_map[k_key].append((note, fname, w))

        print(f"Detectados {len(kits_map)} kits.")

        wave_pool = []
        drum_kits = []
        sample_entries_to_write = []
        wave_id_counter = 1
        seen_wave_crc = {}

        # Ordenar kits por clave
        sorted_keys = sorted(kits_map.keys(), key=lambda x: KIT_DISPLAY_NAMES.get(x, x))

        for k_idx, k_key in enumerate(sorted_keys):
            slots_list = kits_map[k_key]
            slots_list.sort(key=lambda s: s[0])  # ordenar por nota MIDI
            disp_name = KIT_DISPLAY_NAMES.get(k_key, f"RM1x {k_key}")
            kit_id = f"kit_rm1x_{k_idx + 1:02d}"

            kit_slots_json = []

            for note, fname, zip_path in slots_list:
                # Leer bytes del WAV desde el ZIP original
                wav_bytes = zf.read(zip_path)
                wav_len = len(wav_bytes)

                # Deduplicar ondas identicas si las hubiera
                wave_key = (fname, wav_len)
                if wave_key in seen_wave_crc:
                    w_id = seen_wave_crc[wave_key]
                else:
                    w_id = f"w_rm1x_{wave_id_counter:04d}"
                    wave_id_counter += 1
                    seen_wave_crc[wave_key] = w_id
                    wave_name = fname.replace(".wav", "")
                    wave_pool.append({
                        "id": w_id,
                        "name": wave_name,
                        "rootKey": note,
                        "fineTuneCents": 0.0,
                        "loopStartFrame": 0,
                        "loopEndFrame": 0,
                        "playMode": "oneshot",
                    })
                    sample_entries_to_write.append((f"samples/{w_id}.wav", wav_bytes))

                mg = determine_mute_group(note)
                slot_name = f"{disp_name} Note {note}"
                kit_slots_json.append({
                    "midiNote": note,
                    "name": slot_name,
                    "toneId": w_id,
                    "muteGroup": mg,
                    "cutoffHzOverride": 16000.0,
                    "triggerMode": "one_shot",
                })

            drum_kits.append({
                "id": kit_id,
                "name": disp_name,
                "slots": kit_slots_json,
            })

        print(f"Total ondas unicas: {len(wave_pool)}, total kits: {len(drum_kits)}")

        # Construir manifest.json
        wave_lines = ",\n    ".join([json.dumps(w) for w in wave_pool])
        kits_json_parts = []
        for k in drum_kits:
            slots_str = ",\n        ".join([json.dumps(s) for s in k["slots"]])
            kits_json_parts.append(f"""    {{
      "id": "{k["id"]}",
      "name": "{k["name"]}",
      "slots": [
        {slots_str}
      ]
    }}""")
        kits_body = ",\n".join(kits_json_parts)

        manifest_str = f"""{{
  "schemaVersion": "1.0.0",
  "formatId": "abd_structured_rompler",
  "bankName": "Yamaha_RM1x_Drums",
  "author": "Yamaha / ABDSynths",
  "wavePool": [
    {wave_lines}
  ],
  "tones": [],
  "drumKits": [
{kits_body}
  ]
}}"""

        OUT_BANK.parent.mkdir(parents=True, exist_ok=True)
        if OUT_BANK.exists():
            OUT_BANK.unlink()

        print(f"Escribiendo {OUT_BANK} (ZIP STORED)...")
        from abdbank_contract import normalize_manifest_text

        manifest_str = normalize_manifest_text(
            manifest_str,
            filename=OUT_BANK.name,
            wav_names=[zip_dst for zip_dst, _ in sample_entries_to_write],
        )
        with zipfile.ZipFile(OUT_BANK, "w", compression=zipfile.ZIP_STORED) as out_zf:
            out_zf.writestr("manifest.json", manifest_str.encode("utf-8"))
            for zip_dst, wav_data in sample_entries_to_write:
                out_zf.writestr(zip_dst, wav_data)

        mb_size = OUT_BANK.stat().st_size / (1024 * 1024)
        print(f"¡Banco escrito con exito! {mb_size:.2f} MB")

        # Actualizar index.json
        if INDEX_JSON.exists():
            with open(INDEX_JSON, "r", encoding="utf-8") as f:
                idx_data = json.load(f)
            # comprobar si ya existe
            if not any(item.get("id") == "yamaha_rm1x_drums" for item in idx_data):
                idx_data.append({
                    "id": "yamaha_rm1x_drums",
                    "name": "Yamaha RM1x Drum Collection",
                    "filename": "Yamaha_RM1x_Drums.abdbank",
                    "author": "Yamaha / ABDSynths",
                    "description": "25 kits completos de batería y percusión de la legendaria groovebox Yamaha RM1x (1999)"
                })
                with open(INDEX_JSON, "w", encoding="utf-8") as f:
                    json.dump(idx_data, f, indent=2, ensure_ascii=False)
                print(f"Actualizado {INDEX_JSON}")

if __name__ == "__main__":
    build_bank()
