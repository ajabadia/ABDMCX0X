#!/usr/bin/env python3
r"""
build_roland_phase1_banks.py
Genera los tres bancos canónicos oficiales de Roland para ABDMCX0X:
1. Roland_TR_Drums.abdbank
2. Roland_Percussion_Latin.abdbank
3. Roland_Hits_FX.abdbank

Utiliza la definición oficial de Roland MC-303 (.ins) y selecciona automáticamente
las mejores muestras entre:
- D:\desarrollos\ABDSynths\_RESOURCES\roland\samples\Roland MC303 - Roland MC303 Oneshots (estéreo, alta fidelidad)
- D:\desarrollos\ABDSynths\_RESOURCES\roland\samples\Roland MC-303 (48 kHz)
"""

import json
import os
import re
import wave
import struct
import zipfile
from pathlib import Path

BASE_RES = Path(r"D:\desarrollos\ABDSynths\_RESOURCES\roland")
D1 = BASE_RES / "samples" / "Roland MC-303"
D2 = BASE_RES / "samples" / "Roland MC303 - Roland MC303 Oneshots"
INS_DRM = BASE_RES / "mc303" / "roland_mc-303" / "Roland MC-303drm.ins"

OUT_DIR = Path(r"d:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks")
OUT_DIR.mkdir(parents=True, exist_ok=True)

def normalize_key(s: str) -> str:
    s = s.lower()
    s = s.replace("bassdrum", "bd").replace("snare", "sd")
    s = s.replace("closed hh", "ch").replace("open hh", "oh")
    s = s.replace("closedhh", "ch").replace("openhh", "oh")
    s = s.replace("pedal hh", "ph").replace("pedalhh", "ph")
    s = s.replace("jetplane", "airplane").replace("laughing", "haha")
    s = s.replace("laser-gun", "blip").replace("laser gun", "blip")
    s = s.replace("orche.hit", "orchastrahit").replace("orchestra hit", "orchastrahit")
    s = s.replace("bambootom", "bamboo").replace("bamboo tom", "bamboo")
    s = s.replace("synth tom", "syntht").replace("synthtom", "syntht")
    return re.sub(r"[^a-z0-9]", "", s)

# Mapear todos los archivos disponibles indexados por clave normalizada
# D2 tiene prioridad por contener estéreo y colas completas
catalog = {}

if D2.exists():
    for f in os.listdir(D2):
        if not f.lower().endswith(".wav"):
            continue
        c = f.lower().replace("roland mc303 - roland mc303 oneshots - ", "").replace(" line.wav", "").replace(".wav", "")
        parts = c.split(" ", 1)
        k = parts[1].strip() if (len(parts) > 1 and parts[0].isdigit()) else c.strip()
        norm = normalize_key(k)
        catalog[norm] = (D2 / f, f, True)  # True = from D2

if D1.exists():
    for f in os.listdir(D1):
        if not f.lower().endswith(".wav"):
            continue
        k = f.lower().replace(".wav", "").strip()
        norm = normalize_key(k)
        if norm not in catalog:
            catalog[norm] = (D1 / f, f, False)

def find_best_sample(name: str):
    norm = normalize_key(name)
    if norm in catalog:
        return catalog[norm]
    # Búsqueda difusa por contención
    for k, v in catalog.items():
        if norm in k or k in norm:
            return v
    return None

def parse_ins_kits(ins_file: Path):
    with open(ins_file, "r", encoding="latin1", errors="ignore") as f:
        text = f.read()
    kits = {}
    current_kit = None
    for line in text.splitlines():
        line = line.strip()
        m = re.match(r"\[MC-303 (.*?)\]", line)
        if m:
            current_kit = m.group(1).strip()
            if current_kit != "Drum Banks":
                kits[current_kit] = []
        elif current_kit and current_kit != "Drum Banks" and "=" in line:
            parts = line.split("=", 1)
            if parts[0].isdigit():
                note = int(parts[0])
                n_name = parts[1].strip()
                kits[current_kit].append((note, n_name))
    return kits

def determine_mute_group(name: str, note: int) -> int:
    norm = normalize_key(name)
    # Hi-hats: Choke Group 1 (Closed/Pedal corta al Open)
    if any(x in norm for x in ["ch", "closedhh", "pedalhh", "ph", "oh", "openhh"]):
        if any(x in norm for x in ["ch", "closedhh", "pedalhh", "ph"]):
            return 1
        if any(x in norm for x in ["oh", "openhh"]):
            return 1
    # Congas: Choke Group 2 (Slap/Mute corta al Open)
    if "conga" in norm:
        return 2
    # Cuicas: Choke Group 3
    if "cuica" in norm:
        return 3
    # Triangles: Choke Group 4
    if "triangle" in norm:
        return 4
    # Guiro: Choke Group 5
    if "guiro" in norm:
        return 5
    return 0

def pack_bank(bank_filename: str, bank_name: str, author: str, wave_pool_entries, tones, drum_kits, sample_files):
    output_path = OUT_DIR / bank_filename
    print(f"Building bank '{bank_name}' -> {output_path}")

    # Deduplicar wave pool por id
    seen_ids = set()
    unique_waves = []
    for w in wave_pool_entries:
        if w["id"] not in seen_ids:
            seen_ids.add(w["id"])
            unique_waves.append(w)

    wave_lines = ",\n    ".join([json.dumps(w) for w in unique_waves])
    tone_lines = ",\n    ".join([json.dumps(t) for t in tones])

    kits_json = []
    for k in drum_kits:
        slot_lines = ",\n        ".join([json.dumps(s) for s in k["slots"]])
        kit_str = f"""    {{
      "id": "{k["id"]}",
      "name": "{k["name"]}",
      "slots": [
        {slot_lines}
      ]
    }}"""
        kits_json.append(kit_str)
    kits_body = ",\n".join(kits_json)

    manifest_str = f"""{{
  "schemaVersion": "1.0.0",
  "formatId": "abd_structured_rompler",
  "bankName": "{bank_name}",
  "author": "{author}",
  "wavePool": [
    {wave_lines}
  ],
  "tones": [
    {tone_lines}
  ],
  "drumKits": [
{kits_body}
  ]
}}"""

    if output_path.exists():
        output_path.unlink()

    from abdbank_contract import normalize_manifest_text

    manifest_str = normalize_manifest_text(
        manifest_str,
        filename=output_path.name,
        wav_names=[zip_dst for _, zip_dst in sample_files],
    )
    with zipfile.ZipFile(output_path, "w", compression=zipfile.ZIP_STORED) as zf:
        zf.writestr("manifest.json", manifest_str.encode("utf-8"))
        seen_zip_dst = set()
        for src_path, zip_dst in sample_files:
            if zip_dst in seen_zip_dst:
                continue
            seen_zip_dst.add(zip_dst)
            with open(src_path, "rb") as f:
                zf.writestr(zip_dst, f.read())

    print(f"  -> OK! {output_path.stat().st_size // 1024} KB escrito ({len(unique_waves)} ondas, {len(drum_kits)} kits, {len(tones)} tonos)")

def build_all():
    ins_kits = parse_ins_kits(INS_DRM)
    print(f"Parseados {len(ins_kits)} kits desde .ins")

    # =========================================================================
    # BANCO 1: Roland_TR_Drums.abdbank
    # =========================================================================
    tr_kits_selected = [
        ("TR909 Set", "kit_tr909", "TR-909 Dance Kit"),
        ("TR808&Elec.Set", "kit_tr808", "TR-808 Analog Kit"),
        ("CR78&TR606 Set", "kit_cr78_606", "CR-78 & TR-606 Vintage Kit"),
        ("Jungle Set", "kit_jungle", "Jungle & D&B Kit"),
        ("Techno Set 1", "kit_techno", "Techno & Rave Kit"),
        ("Jazz Set", "kit_jazz", "Jazz & Acoustic Kit"),
        ("Brush Set", "kit_brush", "Brush Drum Kit"),
    ]

    wave_pool_1 = []
    kits_1 = []
    samples_1 = []
    wave_counter = 1

    sample_to_wave_id = {}

    for ins_key, kit_id, kit_name in tr_kits_selected:
        if ins_key not in ins_kits:
            continue
        slots = []
        for note, n_name in ins_kits[ins_key]:
            match = find_best_sample(n_name)
            if not match:
                continue
            src_path, src_fname, is_d2 = match

            if str(src_path) not in sample_to_wave_id:
                w_id = f"w_{wave_counter:04d}"
                wave_counter += 1
                sample_to_wave_id[str(src_path)] = w_id
                wave_pool_1.append({
                    "id": w_id,
                    "name": n_name,
                    "rootKey": note,
                    "fineTuneCents": 0.0,
                    "loopStartFrame": 0,
                    "loopEndFrame": 0,
                    "playMode": "oneshot",
                })
                samples_1.append((src_path, f"samples/{w_id}.wav"))
            else:
                w_id = sample_to_wave_id[str(src_path)]

            mg = determine_mute_group(n_name, note)
            slots.append({
                "midiNote": note,
                "name": n_name,
                "toneId": w_id,
                "muteGroup": mg,
                "cutoffHzOverride": 16000.0,
                "triggerMode": "one_shot",
            })
        kits_1.append({
            "id": kit_id,
            "name": kit_name,
            "slots": slots,
        })

    pack_bank("Roland_TR_Drums.abdbank", "Roland_TR_Drums", "Roland / ABDSynths", wave_pool_1, [], kits_1, samples_1)

    # =========================================================================
    # BANCO 2: Roland_Percussion_Latin.abdbank
    # =========================================================================
    latin_notes_def = [
        # Latin & Ethnic Percussion Kit (Mapeo General MIDI standard)
        (54, "Tambourine", "tambouri"),
        (56, "Cowbell", "cowbell"),
        (58, "Vibraslap", "vibrasla"),
        (60, "Hi Bongo Open", "hibongoo"),
        (61, "Lo Bongo Open", "lobongoo"),
        (62, "Hi Conga Slap", "hicongas"),
        (63, "Hi Conga Open", "hicongao"),
        (64, "Lo Conga Open", "locongao"),
        (65, "Hi Timbales", "hitimbal"),
        (66, "Lo Timbales", "lotimbal"),
        (67, "Hi Agogo", "hiagogo"),
        (68, "Lo Agogo", "loagogo"),
        (69, "Cabasa Up", "cabasaup"),
        (70, "Maracas", "maracas"),
        (71, "Short Whistle", "shortwhi"),
        (72, "Long Whistle", "longwhis"),
        (73, "Short Guiro", "shortgui"),
        (74, "Long Guiro", "longguir"),
        (75, "Claves", "claves"),
        (76, "Hi Woodblock", "hiwoodbl"),
        (77, "Lo Woodblock", "lowoodbl"),
        (78, "Mute Cuica", "mutecuic"),
        (79, "Open Cuica", "opencuic"),
        (80, "Mute Triangle", "mutetria"),
        (81, "Open Triangle", "opentria"),
        (82, "626 Shaker", "626shake"),
        (83, "Bamboo Tom Hi", "hibamboo"),
        (84, "Bamboo Tom Mid", "midbambo"),
        (85, "Bamboo Tom Lo", "lobamboo"),
        (86, "Surdo Open", "opensurd"),
        (87, "Surdo Mute", "mutesurd"),
        (88, "Pandero Open", "openpand"),
        (89, "Pandero Mute", "mutepand"),
        (90, "Tablabaya", "tablabay"),
        (91, "Hi Udo", "udo"),
    ]

    wave_pool_2 = []
    slots_2 = []
    samples_2 = []
    w_idx = 1
    for note, display_name, match_term in latin_notes_def:
        match = find_best_sample(match_term)
        if not match:
            continue
        src_path, src_fname, _ = match
        w_id = f"w_lat_{w_idx:03d}"
        w_idx += 1
        wave_pool_2.append({
            "id": w_id,
            "name": display_name,
            "rootKey": note,
            "fineTuneCents": 0.0,
            "loopStartFrame": 0,
            "loopEndFrame": 0,
            "playMode": "oneshot",
        })
        samples_2.append((src_path, f"samples/{w_id}.wav"))
        mg = determine_mute_group(display_name, note)
        slots_2.append({
            "midiNote": note,
            "name": display_name,
            "toneId": w_id,
            "muteGroup": mg,
            "cutoffHzOverride": 16000.0,
            "triggerMode": "one_shot",
        })

    kits_2 = [{
        "id": "kit_latin_perc",
        "name": "Roland Latin & World Percussion",
        "slots": slots_2,
    }]
    pack_bank("Roland_Percussion_Latin.abdbank", "Roland_Percussion_Latin", "Roland / ABDSynths", wave_pool_2, [], kits_2, samples_2)

    # =========================================================================
    # BANCO 3: Roland_Hits_FX.abdbank
    # =========================================================================
    # Tones cromáticos (tocables en melodía en todo el teclado):
    melodic_hits = [
        ("t_orch_hit", "Orchestra Hit", "orchastrahit", 60),
        ("t_brass_hit", "Brass Hit", "brasshit", 60),
        ("t_powa_hit", "Powa Hit", "powahit", 60),
        ("t_asian_gong", "Asian Gong", "asiangon", 60),
        ("t_mg_blip", "MG Blip Lead", "mgblip", 60),
        ("t_bim_hit", "Bim Hit Synth", "midbimhit", 60),
    ]

    fx_kit_slots = [
        (36, "Scratch Push", "scratchpush"),
        (37, "Scratch Pull", "scratchpull"),
        (38, "Scratch Rewind", "scratchrwnd"),
        (39, "Tape Rewind", "taperewind"),
        (40, "Vinyl Stop", "vinylstop"),
        (41, "Ha! Voice", "ha"),
        (42, "Haha Laughing", "haha"),
        (43, "Screaming Voice", "screaming"),
        (44, "Helicopter", "helicopter"),
        (45, "Jetplane / Airplane", "airplane"),
        (46, "Laser Blip", "blip"),
        (47, "Starship FX", "starship"),
        (48, "Birds Chirp", "birds"),
        (49, "Bubble FX", "bubble"),
        (50, "Heartbeat", "heartbeat"),
        (51, "White Noise", "whitnoiz"),
        (52, "Dust Box Hit", "dustbox"),
        (53, "Siren FX", "siren"),
        (54, "Reverse Blip", "revblip"),
    ]

    wave_pool_3 = []
    tones_3 = []
    slots_3 = []
    samples_3 = []
    sample_to_w3 = {}
    w3_counter = 1

    for t_id, t_name, match_term, root_key in melodic_hits:
        match = find_best_sample(match_term)
        if not match:
            continue
        src_path, _, _ = match
        w_id = f"w_fx_{w3_counter:03d}"
        w3_counter += 1
        wave_pool_3.append({
            "id": w_id,
            "name": t_name,
            "rootKey": root_key,
            "fineTuneCents": 0.0,
            "loopStartFrame": 0,
            "loopEndFrame": 0,
            "playMode": "oneshot",
        })
        samples_3.append((src_path, f"samples/{w_id}.wav"))
        sample_to_w3[str(src_path)] = w_id
        tones_3.append({
            "id": t_id,
            "name": t_name,
            "waveId": w_id,
            "structureMode": 0,
            "outputCharacter": 1,
        })

    for note, fx_name, match_term in fx_kit_slots:
        match = find_best_sample(match_term)
        if not match:
            continue
        src_path, _, _ = match
        if str(src_path) not in sample_to_w3:
            w_id = f"w_fx_{w3_counter:03d}"
            w3_counter += 1
            sample_to_w3[str(src_path)] = w_id
            wave_pool_3.append({
                "id": w_id,
                "name": fx_name,
                "rootKey": note,
                "fineTuneCents": 0.0,
                "loopStartFrame": 0,
                "loopEndFrame": 0,
                "playMode": "oneshot",
            })
            samples_3.append((src_path, f"samples/{w_id}.wav"))
        else:
            w_id = sample_to_w3[str(src_path)]

        slots_3.append({
            "midiNote": note,
            "name": fx_name,
            "toneId": w_id,
            "muteGroup": 0,
            "cutoffHzOverride": 16000.0,
            "triggerMode": "one_shot",
        })

    kits_3 = [{
        "id": "kit_roland_fx",
        "name": "Roland DJ & Sound Effects Kit",
        "slots": slots_3,
    }]

    pack_bank("Roland_Hits_FX.abdbank", "Roland_Hits_FX", "Roland / ABDSynths", wave_pool_3, tones_3, kits_3, samples_3)

    # Actualizar index.json en WebUI/public/banks/index.json
    index_manifest = [
        {
            "id": "roland_tr_drums",
            "name": "Roland TR Rhythm Sets",
            "filename": "Roland_TR_Drums.abdbank",
            "author": "Roland / ABDSynths",
            "description": "Sets completos TR-909, TR-808, CR-78, TR-606, Jungle, Techno y Jazz con mapeo oficial MC-303",
        },
        {
            "id": "roland_percussion_latin",
            "name": "Roland Latin & World Percussion",
            "filename": "Roland_Percussion_Latin.abdbank",
            "author": "Roland / ABDSynths",
            "description": "Percusión latina y étnica completa: Congas, Bongos, Timbales, Güiros, Cuicas, Triángulos y Tablas con Choke Groups",
        },
        {
            "id": "roland_hits_fx",
            "name": "Roland Hits & DJ FX",
            "filename": "Roland_Hits_FX.abdbank",
            "author": "Roland / ABDSynths",
            "description": "Orchestra Hit, Brass Hit y Powa Hit cromáticos, más DJ Scratches, Voces y Efectos especiales",
        },
        {
            "id": "sc55_quick_test",
            "name": "Roland SC-55 Quick Test",
            "filename": "sc55_quick_test.abdbank",
            "author": "Roland / ABDSynths",
            "description": "Banco básico de verificación inicial con Standard GS Kit y Orchestra Hit",
        },
    ]

    with open(OUT_DIR / "index.json", "w", encoding="utf-8") as f:
        json.dump(index_manifest, f, indent=2, ensure_ascii=False)
    print(f"Index de bancos actualizado en {OUT_DIR / 'index.json'}")

if __name__ == "__main__":
    build_all()
