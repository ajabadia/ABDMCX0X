"""Normalizacion del contrato `abd_structured_rompler` para manifest.json de .abdbank.

Este modulo es la unica fuente de verdad para los campos que el esquema declara
obligatorios y que los loaders (RomplerBankIndex / RomplerBankLoader) consumen:

  - bankId raiz en snake_case (no obligatorio en el esquema, pero lo leen ambos loaders)
  - bankName legible (sin guiones bajos)
  - wavePool[].sourceKind = "pcm_zone"
  - wavePool[].assetUriLeft = ruta exacta del WAV dentro del ZIP
  - tones[].partials[] + structureMode como string del enum
  - tones[].categoryId / drumKits[].categoryId (0..9, taxonomia Hartmann Neuron)
  - drumKits[].slots[].toneId y waveId (ambos; el indice prefiere waveId)

Es idempotente: normalizar dos veces no cambia el resultado.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
INDEX_JSON = PROJECT_ROOT / "WebUI" / "public" / "banks" / "index.json"

SCHEMA_VERSION = "1.0.0"
FORMAT_ID = "abd_structured_rompler"

STRUCTURE_MODES = {
    0: "parallel",
    1: "roland_struct_2",
    2: "roland_struct_3",
    3: "vector_2d",
}
VALID_STRUCTURE_MODES = {
    "parallel",
    "roland_struct_1",
    "roland_struct_2",
    "roland_struct_3",
    "roland_struct_4",
    "roland_struct_5",
    "roland_struct_6",
    "roland_struct_7",
    "roland_struct_8",
    "roland_struct_9",
    "roland_struct_10",
    "vector_2d",
}
OUTPUT_CHARACTERS = {
    0: "hd_studio",
    1: "rompler_16bit_32k",
    2: "sampler_12bit",
}
VALID_OUTPUT_CHARACTERS = set(OUTPUT_CHARACTERS.values())

# Etiquetas canonicas aprobadas para la taxonomia Hartmann Neuron 0..9.
CATEGORY_LABELS = {
    0: "Default Set / Synth & Leads",
    1: "Stringed / Bowed / Strings & Ensemble",
    2: "Plucked & Bells / Bells & Mallets",
    3: "Plucked & Picked / Bass & Plucked",
    4: "Carpet Shop / Warm Pads & Choirs",
    5: "Piano etc. / Keys, Pianos & Organs",
    6: "Woodwinds / Winds & Brass",
    7: "Extreme Pads / Motion Pads & Atmos",
    8: "Loop Factory / Drums, Perc & Loops",
    9: "Multipurpose / SFX, Drones & Exp.",
}

_CATEGORY_PATTERNS: list[tuple[int, str]] = [
    (9, r"\b(fx|sfx|effect|effects|hit|hits|scratch|noise|drone|reverse|riser|impact|transition|sweep)\b"),
    (8, r"\b(drum|drums|kick|snare|perc|percussion|conga|bongo|timbale|hat|hi.?hat|cymbal|clap|rim|shaker|tom|gong|loop|rhythm|beat)\b"),
    (5, r"\b(piano|organ|keys|keyboard|epiano|clav|harpsi|dx7)\b"),
    (1, r"\b(violin|viola|cello|strings|string|orchestral|orchestra|ensemble|fiddle)\b"),
    (2, r"\b(bell|bells|mallet|marimba|marmba|vibraphone|xylophone|glock|pluck|harp|celesta)\b"),
    (3, r"\b(bass|guitar|banjo|pick|picked)\b"),
    (6, r"\b(flute|clarinet|oboe|sax|saxophone|trumpet|trombone|brass|horn|woodwind|wind|pipe)\b"),
    (4, r"\b(pad|pads|choir|ambient|warm|choir|vocal|voice)\b"),
    (7, r"\b(motion|atmos|atmosphere|space|texture|fantasy|scan|evolving)\b"),
    (0, r"\b(synth|lead|saw|square|pulse|init|default|analog|square wave)\b"),
]


def category_for(name: str, *, is_kit: bool = False) -> int:
    """Clasifica un nombre de tono/kit en la taxonomia Hartmann 0..9."""
    low = (name or "").lower()
    if is_kit:
        # Los kits rítmicos son 8; SFX / Hits / FX son 9.
        if re.search(_CATEGORY_PATTERNS[0][1], low):
            return 9
        return 8
    for cat_id, pattern in _CATEGORY_PATTERNS:
        if re.search(pattern, low):
            return cat_id
    return 0


def _index_entry(filename: str | None) -> dict:
    if not filename or not INDEX_JSON.exists():
        return {}
    wanted = Path(filename).name
    try:
        entries = json.loads(INDEX_JSON.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    for entry in entries:
        if Path(str(entry.get("filename", ""))).name == wanted:
            return entry
    return {}


def _snake(value: str) -> str:
    out = re.sub(r"[^a-z0-9]+", "_", (value or "").lower()).strip("_")
    return out or "bank"


def _readable(value: str) -> str:
    return re.sub(r"\s+", " ", (value or "").replace("_", " ")).strip() or "Unknown Bank"


def _wave_asset(wave: dict, wav_names: list[str] | None) -> str | None:
    wid = str(wave.get("id", ""))
    name = str(wave.get("name", ""))
    preferred = f"samples/{wid}.wav"
    if wav_names:
        exact = [n for n in wav_names if n == preferred or n.endswith("/" + preferred)]
        if exact:
            return exact[0]
        by_id = [n for n in wav_names if n.lower().endswith(".wav") and wid and wid in Path(n).stem]
        if by_id:
            return by_id[0]
        by_name = [n for n in wav_names if n.lower().endswith(".wav") and name and name in Path(n).stem]
        if by_name:
            return by_name[0]
    return preferred if wid else None


def normalize_manifest(
    manifest: dict,
    *,
    filename: str | None = None,
    wav_names: list[str] | None = None,
) -> dict:
    """Normaliza un manifest ya parseado. Idempotente."""
    entry = _index_entry(filename)

    bank_id = str(entry.get("id") or manifest.get("bankId") or "").strip()
    if not bank_id:
        bank_id = _snake(str(manifest.get("bankName") or Path(filename or "bank").stem))
    manifest["bankId"] = bank_id

    bank_name = entry.get("name") or manifest.get("bankName")
    manifest["bankName"] = _readable(str(bank_name))[:120]

    manifest["schemaVersion"] = SCHEMA_VERSION
    manifest["formatId"] = FORMAT_ID

    for wave in manifest.get("wavePool", []) or []:
        if not isinstance(wave, dict):
            continue
        wave.setdefault("sourceKind", "pcm_zone")
        if not wave.get("assetUriLeft"):
            asset = _wave_asset(wave, wav_names)
            if asset:
                wave["assetUriLeft"] = asset

    for tone in manifest.get("tones", []) or []:
        if not isinstance(tone, dict):
            continue
        mode = tone.get("structureMode", "parallel")
        if isinstance(mode, bool) or isinstance(mode, (int, float)):
            tone["structureMode"] = STRUCTURE_MODES.get(int(mode), "parallel")
        elif mode not in VALID_STRUCTURE_MODES:
            tone["structureMode"] = "parallel"

        char = tone.get("outputCharacter")
        if isinstance(char, bool) or isinstance(char, (int, float)):
            tone["outputCharacter"] = OUTPUT_CHARACTERS.get(int(char), "rompler_16bit_32k")
        elif char is not None and char not in VALID_OUTPUT_CHARACTERS:
            tone["outputCharacter"] = "rompler_16bit_32k"

        parts = tone.get("partials")
        if not isinstance(parts, list) or not parts:
            flat = str(tone.get("waveId") or "")
            if not flat and manifest.get("wavePool"):
                flat = str(manifest["wavePool"][0].get("id", ""))
            tone["partials"] = [{
                "slot": 1,
                "enabled": bool(flat),
                "sourceKind": "pcm_zone",
                "waveId": flat,
            }]
        else:
            for part in parts:
                if isinstance(part, dict):
                    part.setdefault("sourceKind", "pcm_zone")
                    part.setdefault("slot", 1)
                    part.setdefault("enabled", True)

        cat_id = tone.get("categoryId")
        if not isinstance(cat_id, int) or not 0 <= cat_id <= 9:
            cat_id = category_for(f"{tone.get('category', '')} {tone.get('name', '')}")
        tone["categoryId"] = cat_id
        tone["category"] = CATEGORY_LABELS[cat_id]

    for kit in manifest.get("drumKits", []) or []:
        if not isinstance(kit, dict):
            continue
        cat_id = kit.get("categoryId")
        if not isinstance(cat_id, int) or not 0 <= cat_id <= 9:
            cat_id = category_for(str(kit.get("name", "")), is_kit=True)
        kit["categoryId"] = cat_id
        kit["category"] = CATEGORY_LABELS[cat_id]

        for slot in kit.get("slots", []) or []:
            if not isinstance(slot, dict):
                continue
            wid = slot.get("waveId") or slot.get("toneId")
            if wid:
                slot["waveId"] = wid
                slot["toneId"] = wid

    return manifest


def normalize_manifest_text(
    text: str,
    *,
    filename: str | None = None,
    wav_names: list[str] | None = None,
) -> str:
    """Parsea, normaliza y vuelve a serializar con JSON compacto.

    El formato compacto es importante: el loader legacy escanea literalmente
    `{"id":` para cada onda del wavePool.
    """
    manifest = json.loads(text)
    normalize_manifest(manifest, filename=filename, wav_names=wav_names)
    return json.dumps(manifest, ensure_ascii=False, separators=(",", ":"))


def contract_problems(manifest: dict) -> list[str]:
    """Devuelve la lista de desviaciones respecto del contrato canónico."""
    problems: list[str] = []
    if manifest.get("formatId") != FORMAT_ID:
        problems.append("formatId")
    if manifest.get("schemaVersion") not in ("1.0.0", "1.1.0"):
        problems.append("schemaVersion")
    if not str(manifest.get("bankId", "")).strip():
        problems.append("bankId")
    if "_" in str(manifest.get("bankName", "")):
        problems.append("bankName guiones bajos")
    for w in manifest.get("wavePool", []) or []:
        if w.get("sourceKind") != "pcm_zone":
            problems.append(f"sourceKind:{w.get('id')}")
        if not w.get("assetUriLeft"):
            problems.append(f"assetUriLeft:{w.get('id')}")
    for t in manifest.get("tones", []) or []:
        if t.get("structureMode") not in VALID_STRUCTURE_MODES:
            problems.append(f"structureMode:{t.get('id')}")
        parts = t.get("partials")
        if not isinstance(parts, list) or not parts or not parts[0].get("waveId"):
            problems.append(f"partials:{t.get('id')}")
        if not isinstance(t.get("categoryId"), int) or not 0 <= t["categoryId"] <= 9:
            problems.append(f"categoryId:{t.get('id')}")
    for k in manifest.get("drumKits", []) or []:
        if not isinstance(k.get("categoryId"), int) or not 0 <= k["categoryId"] <= 9:
            problems.append(f"categoryId:{k.get('id')}")
        for s in k.get("slots", []) or []:
            if not s.get("waveId") or not s.get("toneId"):
                problems.append(f"slot waveId/toneId:{s.get('midiNote')}")
    return problems
