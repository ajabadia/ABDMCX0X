import os
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Pipeline de bancos de caja de ritmos para ABDMCX0X.

Subcomandos:
  inspect  analiza la carpeta fuente y escribe un borrador en Scripts/drum_maps/
  map      aplica el diccionario de nombres + mapas nativos y escribe el mapa final
  build    copia los WAV tal cual (SIN resampleo) y genera el .abdbank
  verify   valida el ZIP con las mismas reglas que el loader C++

Regla de audio acordada: se conservan frecuencia, canales y bits del archivo.
Solo se transforman los WAV float32 o PCM32-entero -> PCM24 (el motor acepta
PCM16/24 y float, pero el criterio del banco es empaquetar PCM). No se baja a 32 kHz.
Los FORM/AIFF se convierten a RIFF/WAVE con la misma logica de
ABDShared/Code/NeuronFormats/WavAiffDecoder.ts (COMM IEEE-80 + SSND), sin
resampleo ni cambio de resolucion.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import struct
import sys
import zipfile
from pathlib import Path

from abdbank_contract import contract_problems, normalize_manifest
from bank_covers import embed_cover, make_cover_data_url

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SOURCE_ROOT = Path(r"C:\Users\ajaba\Downloads\drum machines")
MAP_DIR = PROJECT_ROOT / "Scripts" / "drum_maps"
BANK_DIR = PROJECT_ROOT / "WebUI" / "public" / "banks"
PENDING_DIR = Path(os.environ.get("ABDSYNTHS_BANKS_DIR") or (Path(__file__).resolve().parents[2] / "WORKING FOLDER")) / "_pending"
INDEX_JSON = BANK_DIR / "index.json"

# ---------------------------------------------------------------------------
# Máquinas de la oleada piloto
# ---------------------------------------------------------------------------
MACHINES = {
    "linn_lm1": {
        "folder": "Linn LM-1",
        "bank": "Linn_LM1_Drums.abdbank",
        "id": "linn_lm1_drums",
        "name": "Linn LM-1 Drum Computer",
        "author": "Linn / ABDSynths",
        "description": "Los 19 sonidos originales de la Linn LM-1 (1980), erste caja de ritmos digital con samples.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM de percusión (sin tabla MIDI nativa verificada)."],
    },
    "emu_sp1200": {
        "folder": "EMU SP1200",
        "bank": "Emu_SP1200_Drums.abdbank",
        "id": "emu_sp1200_drums",
        "name": "E-mu SP-1200 Drum Sampler",
        "author": "E-mu / ABDSynths",
        "description": "Biblioteca de sonidos de la E-mu SP-1200; 41 muestras estéreo a 44,1 kHz.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM de percusión."],
    },
    "emu_sp12": {
        "folder": "EMU SP-12",
        "bank": "Emu_SP12_Drums.abdbank",
        "id": "emu_sp12_drums",
        "name": "E-mu SP-12 Drum Sampler",
        "author": "E-mu / ABDSynths",
        "description": "32 samples numerados de la E-mu SP-12 asignados a notas 36-67 (rango secuenciador SP).",
        "mode": "hardware_native",
        "sources": ["00.wav..31.wav -> notas 36..67 (rango 36-67 del secuenciador SP, foro dxarmy)."],
    },
    "korg_ddd1": {
        "folder": "Korg DDD1",
        "bank": "Korg_DDD1_Drums.abdbank",
        "id": "korg_ddd1_drums",
        "name": "Korg DDD-1 Drum Computer",
        "author": "Korg / ABDSynths",
        "description": "18 sonidos de la Korg DDD-1 con mapa GM de percusión.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_kpr77": {
        "folder": "Korg KPR77",
        "bank": "Korg_KPR77_Drums.abdbank",
        "id": "korg_kpr77_drums",
        "name": "Korg KPR-77 Rhythm Performer",
        "author": "Korg / ABDSynths",
        "description": "Los 8 sonidos básicos de la Korg KPR-77.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "oberheim_dmx": {
        "folder": "Oberheim DMX",
        "bank": "Oberheim_DMX_Drums.abdbank",
        "id": "oberheim_dmx_drums",
        "name": "Oberheim DMX Drum Machine",
        "author": "Oberheim / ABDSynths",
        "description": "30 sonidos de la Oberheim DMX; WAV float32 convertidos a PCM24 sin cambiar la frecuencia.",
        "mode": "hardware_native",
        "sources": ["01..12 -> notas 36..47 (inferido del addendum MIDI DMX); resto por nombre."],
    },
    "roland_tr808": {
        "folder": "Roland TR808",
        "bank": "Roland_TR808_Drums.abdbank",
        "id": "roland_tr808_drums",
        "name": "Roland TR-808 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "64 muestras de la TR-808: los sonidos canónicos quedan en sus notas históricas y las variantes en notas libres.",
        "mode": "hardware_native",
        "sources": ["Mapa clásico TR-808: BD36 SD38 rim37 CP39 cow56 CH42 OH46 crash49."],
    },
    "roland_tr909_lofi": {
        "folder": "Roland TR909 lofi set",
        "bank": "Roland_TR909_Lofi_Drums.abdbank",
        "id": "roland_tr909_lofi_drums",
        "name": "Roland TR-909 Lo-Fi Set",
        "author": "Roland / ABDSynths",
        "description": "Set descriptivo de la TR-909 (22 sonidos) sobre el mapa MIDI original 35-51.",
        "mode": "hardware_native",
        "sources": ["Mapa TR-909 service manual: 35/36 BD, 37 rim, 38/40 SD, 39 CP, 41/43 LT, 42/44 CH, 45/47 MT, 46 OH, 48/50 HT, 49 crash, 51 ride."],
    },
    "yamaha_rx5": {
        "folder": "Yamaha RX-5",
        "bank": "Yamaha_RX5_Drums.abdbank",
        "id": "yamaha_rx5_drums",
        "name": "Yamaha RX-5 Rhythm Computer",
        "author": "Yamaha / ABDSynths",
        "description": "63 sonidos de la Yamaha RX-5 (incluye cartucho) con mapa GM de percusión.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM. Pendiente contrastar el voice list del manual."],
    },
    "roland_cr78": {
        "folder": "Roland CR78",
        "bank": "Roland_CR78_Drums.abdbank",
        "id": "roland_cr78_drums",
        "name": "Roland CR-78 CompuRhythm",
        "author": "Roland / ABDSynths",
        "description": "13 muestras de la CR-78: códigos SAMPLE5..SAMPLE22 y dos loops; posición original pendiente de tabla.",
        "mode": "hardware_native",
        "sources": ["Códigos SAMPLEn del set; asignación secuencial en 36-48 hasta verificar el manual."],
    },
    "roland_tr606": {
        "folder": "Roland TR606",
        "bank": "Roland_TR606_Drums.abdbank",
        "id": "roland_tr606_drums",
        "name": "Roland TR-606 Drumatix",
        "author": "Roland / ABDSynths",
        "description": "48 muestras de la TR-606 con variantes de ataque y los modelos OD.",
        "mode": "hardware_native",
        "sources": ["Mapa Roland clásico: BD36 SD38 CH42 OH46; variantes en notas libres."],
    },
    "roland_tr707": {
        "folder": "Roland TR707",
        "bank": "Roland_TR707_Drums.abdbank",
        "id": "roland_tr707_drums",
        "name": "Roland TR-707 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "15 sonidos de la TR-707 con sus abreviaturas de panel (Bd, Sd, HH_c, etc.).",
        "mode": "hardware_native",
        "sources": ["Abreviaturas de panel TR-707 mapeadas al esquema Roland/GM."],
    },
    "roland_tr505": {
        "folder": "Roland TR505",
        "bank": "Roland_TR505_Drums.abdbank",
        "id": "roland_tr505_drums",
        "name": "Roland TR-505 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "28 sonidos descriptivos de la TR-505.",
        "mode": "hardware_native",
        "sources": ["Mapa Roland/GM; nombres descriptivos del fabricante."],
    },
    "linn_linndrum": {
        "folder": "Linn Linndrum",
        "bank": "Linn_Linndrum_Drums.abdbank",
        "id": "linn_linndrum_drums",
        "name": "Linn Linndrum",
        "author": "Linn / ABDSynths",
        "description": "30 muestras de la LinnDrum, incluidas las variantes de velocity y los nombres de sesión.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos y sufijos h/l; mapa GM."],
    },
    "linn_lm2": {
        "folder": "Linn LM-2",
        "bank": "Linn_LM2_Drums.abdbank",
        "id": "linn_lm2_drums",
        "name": "Linn LM-2 LinnDrum",
        "author": "Linn / ABDSynths",
        "description": "23 sonidos de la Linn LM-2 con sus variantes Hard/Soft/Mid.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "sequential_drumtraks": {
        "folder": "Sequential Circuits Drumtraks",
        "bank": "Sequential_Drumtraks_Drums.abdbank",
        "id": "sequential_drumtraks_drums",
        "name": "Sequential Circuits Drumtraks",
        "author": "Sequential / ABDSynths",
        "description": "Los 13 sonidos originales de la Drumtraks.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "casio_rz1": {
        "folder": "Casio RZ-1",
        "bank": "Casio_RZ1_Drums.abdbank",
        "id": "casio_rz1_drums",
        "name": "Casio RZ-1 Rhythm Composer",
        "author": "Casio / ABDSynths",
        "description": "Los 12 sonidos de la Casio RZ-1 (1987).",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "boss_dr110": {
        "folder": "Boss DR-110",
        "bank": "Boss_DR110_Drums.abdbank",
        "id": "boss_dr110_drums",
        "name": "Boss DR-110 Dr. Rhythm",
        "author": "Boss / ABDSynths",
        "description": "Los 8 sonidos analógicos de la Boss DR-110.",
        "mode": "gm_standard",
        "sources": ["Abreviaturas de panel (Chh, Ohh, Clp, Snr...); mapa GM."],
    },
    "yamaha_rx7": {
        "folder": "Yamaha RX-7",
        "bank": "Yamaha_RX7_Drums.abdbank",
        "id": "yamaha_rx7_drums",
        "name": "Yamaha RX-7 Rhythm Computer",
        "author": "Yamaha / ABDSynths",
        "description": "72 sonidos de la RX-7 (ROM interna + cartucho) con mapa GM.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM. Pendiente contraste con el voice list Yamaha."],
    },
    "alesis_hr16b": {
        "folder": "Alesis HR16B",
        "bank": "Alesis_HR16B_Drums.abdbank",
        "id": "alesis_hr16b_drums",
        "name": "Alesis HR-16:B",
        "author": "Alesis / ABDSynths",
        "description": "47 sonidos de la Alesis HR-16:B (float32 convertidos a PCM24 a 48 kHz).",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "ensoniq_eps": {
        "folder": "Ensoniq EPS",
        "bank": "Ensoniq_EPS_Drums.abdbank",
        "id": "ensoniq_eps_drums",
        "name": "Ensoniq EPS Sampler",
        "author": "Ensoniq / ABDSynths",
        "description": "20 sonidos del Ensoniq EPS (kick, snare, hihat y efectos).",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "ensoniq_mirage": {
        "folder": "Ensoniq Mirage",
        "bank": "Ensoniq_Mirage_Drums.abdbank",
        "id": "ensoniq_mirage_drums",
        "name": "Ensoniq Mirage Sampler",
        "author": "Ensoniq / ABDSynths",
        "description": "31 sonidos del Ensoniq Mirage con sus variantes de ataque.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "ensoniq_asrx": {
        "folder": "Ensoniq ASR-X",
        "bank": "Ensoniq_ASRX_Drums.abdbank",
        "id": "ensoniq_asrx_drums",
        "name": "Ensoniq ASR-X Sampler",
        "author": "Ensoniq / ABDSynths",
        "description": "86 sonidos del Ensoniq ASR-X.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "ensoniq_sqrplus": {
        "folder": "Ensoniq SQ-R-Plus",
        "bank": "Ensoniq_SQRPlus_Drums.abdbank",
        "id": "ensoniq_sqrplus_drums",
        "name": "Ensoniq SQ-R Plus",
        "author": "Ensoniq / ABDSynths",
        "description": "55 sonidos estéreo del Ensoniq SQ-R Plus a 48 kHz.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_wavedrum": {
        "folder": "Korg Wavedrum",
        "bank": "Korg_Wavedrum_Drums.abdbank",
        "id": "korg_wavedrum_drums",
        "name": "Korg Wavedrum",
        "author": "Korg / ABDSynths",
        "description": "81 muestras del Korg Wavedrum.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "linn_9000": {
        "folder": "Linn 9000",
        "bank": "Linn_9000_Drums.abdbank",
        "id": "linn_9000_drums",
        "name": "Linn 9000",
        "author": "Linn / ABDSynths",
        "description": "79 sonidos de la Linn 9000 (mono y estéreo).",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "akai_mpc3000": {
        "folder": "Akai MPC3000",
        "bank": "Akai_MPC3000_Drums.abdbank",
        "id": "akai_mpc3000_drums",
        "name": "Akai MPC3000",
        "author": "Akai / ABDSynths",
        "description": "97 muestras de la biblioteca de la Akai MPC3000.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "moog_modular55": {
        "folder": "Moog Modular55",
        "bank": "Moog_Modular55_Drums.abdbank",
        "id": "moog_modular55_drums",
        "name": "Moog Modular 55 Drum Sounds",
        "author": "Moog / ABDSynths",
        "description": "35 sonidos de batería del Moog Modular 55.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "boss_dr5": {
        "folder": "Boss DR-5",
        "bank": "Boss_DR5_Drums.abdbank",
        "id": "boss_dr5_drums",
        "name": "Boss DR-5 Dr. Rhythm",
        "author": "Boss / ABDSynths",
        "description": "48 muestras estéreo de la Boss DR-5 a 44,1 kHz.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "roland_spd8": {
        "folder": "Roland SPD-8",
        "bank": "Roland_SPD8_Drums.abdbank",
        "id": "roland_spd8_drums",
        "name": "Roland SPD-8 Octapad",
        "author": "Roland / ABDSynths",
        "description": "29 sonidos del SPD-8 (22 FORM/AIFF convertidos a WAV sin cambiar Hz/bits ni canales).",
        "mode": "hardware_native",
        "sources": ["AIFF COMM IEEE-80 + SSND via WavAiffDecoder.ts; nombres descriptivos."],
    },
    "yamaha_rx120": {
        "folder": "Yamaha RX-120",
        "bank": "Yamaha_RX120_Drums.abdbank",
        "id": "yamaha_rx120_drums",
        "name": "Yamaha RX-120 Rhythm Computer",
        "author": "Yamaha / ABDSynths",
        "description": "38 sonidos estéreo de la RX-120 a 48 kHz / 24 bit.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "roland_cr8000": {
        "folder": "Roland CR8000",
        "bank": "Roland_CR8000_Drums.abdbank",
        "id": "roland_cr8000_drums",
        "name": "Roland CR-8000 CompuRhythm",
        "author": "Roland / ABDSynths",
        "description": "29 muestras numeradas 01-29 de la CR-8000 en notas 36-64.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..29; asignación secuencial pendiente de contraste con el manual."],
    },
    "emu_drumulator": {
        "folder": "EMU Drumulator",
        "bank": "Emu_Drumulator_Drums.abdbank",
        "id": "emu_drumulator_drums",
        "name": "E-mu Drumulator",
        "author": "E-mu / ABDSynths",
        "description": "56 muestras numeradas 00-55 del E-mu Drumulator en notas 36-91.",
        "mode": "hardware_native",
        "numeric_base": 36,
        "sources": ["Códigos 00..55; asignación secuencial pendiente de contraste con el manual."],
    },
    "korg_ddd5": {
        "folder": "Korg DDD5",
        "bank": "Korg_DDD5_Drums.abdbank",
        "id": "korg_ddd5_drums",
        "name": "Korg DDD-5 Rhythm Composer",
        "author": "Korg / ABDSynths",
        "description": "29 sonidos de la Korg DDD-5.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_drm1": {
        "folder": "Korg DRM-1",
        "bank": "Korg_DRM1_Drums.abdbank",
        "id": "korg_drm1_drums",
        "name": "Korg DRM-1 Drum Machine",
        "author": "Korg / ABDSynths",
        "description": "28 sonidos de la Korg DRM-1.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "boss_dr70": {
        "folder": "Boss DR-70",
        "bank": "Boss_DR70_Drums.abdbank",
        "id": "boss_dr70_drums",
        "name": "Boss DR-70 Dr. Rhythm",
        "author": "Boss / ABDSynths",
        "description": "21 sonidos a 48 kHz / 24 bit de la Boss DR-70.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "casio_ht700": {
        "folder": "Casio HT-700",
        "bank": "Casio_HT700_Drums.abdbank",
        "id": "casio_ht700_drums",
        "name": "Casio HT-700",
        "author": "Casio / ABDSynths",
        "description": "15 sonidos float32 a 44,1 kHz convertidos a PCM24 de la Casio HT-700.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "sequential_studio440": {
        "folder": "Sequential Circuits Studio-440",
        "bank": "Sequential_Studio440_Drums.abdbank",
        "id": "sequential_studio440_drums",
        "name": "Sequential Circuits Studio 440",
        "author": "Sequential / ABDSynths",
        "description": "18 sonidos de la Studio 440.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "yamaha_dd20": {
        "folder": "Yamaha DD-20",
        "bank": "Yamaha_DD20_Drums.abdbank",
        "id": "yamaha_dd20_drums",
        "name": "Yamaha DD-20 Digital Drums",
        "author": "Yamaha / ABDSynths",
        "description": "55 sonidos de la Yamaha DD-20.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "emu_edrum": {
        "folder": "EMU E-Drum",
        "bank": "Emu_EDrum_Drums.abdbank",
        "id": "emu_edrum_drums",
        "name": "E-mu E-Drum Module",
        "author": "E-mu / ABDSynths",
        "description": "15 sonidos float32 de la E-mu E-Drum convertidos a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "linn_adranalinn1": {
        "folder": "Linn AdrenaLinn1",
        "bank": "Linn_AdrenaLinn1_Drums.abdbank",
        "id": "linn_adranalinn1_drums",
        "name": "Linn AdrenaLinn I",
        "author": "Linn / ABDSynths",
        "description": "40 sonidos a 24 bit de la AdrenaLinn I.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "roland_cr80": {
        "folder": "Roland CR-80",
        "bank": "Roland_CR80_Drums.abdbank",
        "id": "roland_cr80_drums",
        "name": "Roland CR-80 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "13 sonidos de la CR-80 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "roland_r5": {
        "folder": "Roland R5",
        "bank": "Roland_R5_Drums.abdbank",
        "id": "roland_r5_drums",
        "name": "Roland R-5 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "64 sonidos de la R-5 a 44,1 kHz / 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "roland_tr626": {
        "folder": "Roland TR626",
        "bank": "Roland_TR626_Drums.abdbank",
        "id": "roland_tr626_drums",
        "name": "Roland TR-626 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "30 sonidos de la TR-626 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres abreviados; mapa GM."],
    },
    "yamaha_rx11": {
        "folder": "Yamaha RX-11",
        "bank": "Yamaha_RX11_Drums.abdbank",
        "id": "yamaha_rx11_drums",
        "name": "Yamaha RX-11 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "27 sonidos de la RX-11 a 48 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "yamaha_ry30": {
        "folder": "Yamaha RY-30",
        "bank": "Yamaha_RY30_Drums.abdbank",
        "id": "yamaha_ry30_drums",
        "name": "Yamaha RY-30 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "82 sonidos de la RY-30 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "simmons_sds7": {
        "folder": "Simmons SDS7",
        "bank": "Simmons_SDS7_Drums.abdbank",
        "id": "simmons_sds7_drums",
        "name": "Simmons SDS7 Digital Drum Kit",
        "author": "Simmons / ABDSynths",
        "description": "20 muestras numeradas 01-20 de la SDS7 en notas 36-55.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..20; asignación secuencial pendiente de contraste con el manual."],
    },
    "simmons_sds8": {
        "folder": "Simmons SDS8",
        "bank": "Simmons_SDS8_Drums.abdbank",
        "id": "simmons_sds8_drums",
        "name": "Simmons SDS8 Drum Kit",
        "author": "Simmons / ABDSynths",
        "description": "74 sonidos de la SDS8; 16 bit y float32 convertidos a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "electroharmonix_drm16": {
        "folder": "Electro-Harmonix DRM-16",
        "bank": "ElectroHarmonix_DRM16_Drums.abdbank",
        "id": "electroharmonix_drm16_drums",
        "name": "Electro-Harmonix DRM-16",
        "author": "Electro-Harmonix / ABDSynths",
        "description": "31 sonidos del módulo DRM-16 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "cheetah_specdrum": {
        "folder": "Cheetah SpecDrum",
        "bank": "Cheetah_SpecDrum_Drums.abdbank",
        "id": "cheetah_specdrum_drums",
        "name": "Cheetah SpecDrum",
        "author": "Cheetah / ABDSynths",
        "description": "32 sonidos de la SpecDrum (familias Afro y Electro) a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con prefijo de familia; mapa GM."],
    },
    "oberheim_dx": {
        "folder": "Oberheim DX",
        "bank": "Oberheim_DX_Drums.abdbank",
        "id": "oberheim_dx_drums",
        "name": "Oberheim DX Drum Computer",
        "author": "Oberheim / ABDSynths",
        "description": "46 sonidos de la DX; 16 bit y float32 convertidos a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "vermona_drm1": {
        "folder": "Vermona DRM1",
        "bank": "Vermona_DRM1_Drums.abdbank",
        "id": "vermona_drm1_drums",
        "name": "Vermona DRM1 Analog Drum Module",
        "author": "Vermona / ABDSynths",
        "description": "40 muestras numeradas 01-40 del DRM1 en notas 36-75.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..40; asignación secuencial pendiente de contraste con el manual."],
    },
    "korg_minipops_120p": {
        "folder": "Korg Minipops 120P",
        "bank": "Korg_Minipops120P_Drums.abdbank",
        "id": "korg_minipops_120p_drums",
        "name": "Korg Minipops 120P",
        "author": "Korg / ABDSynths",
        "description": "32 sonidos de la Minipops 120P a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con sufijo de variante; mapa GM."],
    },
    "roland_cr1000": {
        "folder": "Roland CR1000",
        "bank": "Roland_CR1000_Drums.abdbank",
        "id": "roland_cr1000_drums",
        "name": "Roland CR-1000 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "16 muestras numeradas 01-16 de la CR-1000, float32 a 48 kHz convertidas a PCM24.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..16; asignación secuencial pendiente de contraste con el manual."],
    },
    "roland_cr68": {
        "folder": "Roland CR68",
        "bank": "Roland_CR68_Drums.abdbank",
        "id": "roland_cr68_drums",
        "name": "Roland CR-68 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "23 sonidos de la CR-68 a 44,1 kHz / 16 bit estéreo, incluidos los programados P01-P14.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos y códigos P01..P14; mapa GM."],
    },
    "roland_tr727": {
        "folder": "Roland TR727",
        "bank": "Roland_TR727_Drums.abdbank",
        "id": "roland_tr727_drums",
        "name": "Roland TR-727 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "86 sonidos de la TR-727 (Orig, TubeAmp y otro set) a 44,1 kHz, 16 y 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio de variante; mapa GM."],
    },
    "roland_tr77": {
        "folder": "Roland TR77",
        "bank": "Roland_TR77_Drums.abdbank",
        "id": "roland_tr77_drums",
        "name": "Roland TR-77 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "12 sonidos de la TR-77 a 48 kHz, float32 convertido a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "roland_tr55": {
        "folder": "Roland TR55",
        "bank": "Roland_TR55_Drums.abdbank",
        "id": "roland_tr55_drums",
        "name": "Roland TR-55 Rhythm Composer",
        "author": "Roland / ABDSynths",
        "description": "9 sonidos de la TR-55 a 48 kHz, float32 convertido a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "roland_tr66": {
        "folder": "Roland TR66",
        "bank": "Roland_TR66_Drums.abdbank",
        "id": "roland_tr66_drums",
        "name": "Roland TR-66 Rhythm Arranger",
        "author": "Roland / ABDSynths",
        "description": "10 sonidos de la TR-66 a 48 kHz, float32 convertido a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "yamaha_rx15": {
        "folder": "Yamaha RX-15",
        "bank": "Yamaha_RX15_Drums.abdbank",
        "id": "yamaha_rx15_drums",
        "name": "Yamaha RX-15 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "15 sonidos de la RX-15 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "yamaha_rx17": {
        "folder": "Yamaha RX-17",
        "bank": "Yamaha_RX17_Drums.abdbank",
        "id": "yamaha_rx17_drums",
        "name": "Yamaha RX-17 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "26 sonidos de la RX-17 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "yamaha_rx21": {
        "folder": "Yamaha RX-21",
        "bank": "Yamaha_RX21_Drums.abdbank",
        "id": "yamaha_rx21_drums",
        "name": "Yamaha RX-21 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "25 sonidos de la RX-21 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos y códigos de voz; mapa GM."],
    },
    "yamaha_ry8": {
        "folder": "Yamaha RY-8",
        "bank": "Yamaha_RY8_Drums.abdbank",
        "id": "yamaha_ry8_drums",
        "name": "Yamaha RY-8 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "58 sonidos de la RY-8 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con sufijo de variante; mapa GM."],
    },
    "simmons_sds1": {
        "folder": "Simmons SDS1",
        "bank": "Simmons_SDS1_Drums.abdbank",
        "id": "simmons_sds1_drums",
        "name": "Simmons SDS1 Electronic Drum Kit",
        "author": "Simmons / ABDSynths",
        "description": "22 sonidos de la SDS1 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "simmons_claptrap": {
        "folder": "Simmons ClapTrap",
        "bank": "Simmons_ClapTrap_Drums.abdbank",
        "id": "simmons_claptrap_drums",
        "name": "Simmons ClapTrap",
        "author": "Simmons / ABDSynths",
        "description": "25 muestras numeradas 01-25 del ClapTrap en notas 36-60, float32 a 48 kHz convertido a PCM24.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..25; asignación secuencial pendiente de contraste con el manual."],
    },
    "alesis_hr16a": {
        "folder": "Alesis HR16A",
        "bank": "Alesis_HR16A_Drums.abdbank",
        "id": "alesis_hr16a_drums",
        "name": "Alesis HR-16A Drum Machine",
        "author": "Alesis / ABDSynths",
        "description": "105 sonidos de la HR-16A: 56 muestras a 48 kHz / 24 bit y 49 a 44,1 kHz / 16 bit mono.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..56 y nombres descriptivos; mapa GM para los descritos."],
    },
    "boss_dr550": {
        "folder": "Boss DR-550",
        "bank": "Boss_DR550_Drums.abdbank",
        "id": "boss_dr550_drums",
        "name": "Boss DR-550 Rhythm Composer",
        "author": "Boss / ABDSynths",
        "description": "48 sonidos de la DR-550 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "kawai_r100": {
        "folder": "Kawai R-100",
        "bank": "Kawai_R100_Drums.abdbank",
        "id": "kawai_r100_drums",
        "name": "Kawai R-100 Rhythm Composer",
        "author": "Kawai / ABDSynths",
        "description": "24 sonidos de la R-100 a 48 kHz, float32 convertido a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con sufijo de canal; mapa GM."],
    },
    "korg_ddm110": {
        "folder": "Korg DDM110",
        "bank": "Korg_DDM110_Drums.abdbank",
        "id": "korg_ddm110_drums",
        "name": "Korg DDM-110 Dynamic Drum Module",
        "author": "Korg / ABDSynths",
        "description": "9 sonidos de la DDM-110 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres abreviados; mapa GM."],
    },
    "korg_ddm220": {
        "folder": "Korg DDM220",
        "bank": "Korg_DDM220_Drums.abdbank",
        "id": "korg_ddm220_drums",
        "name": "Korg DDM-220 Dynamic Drum Module",
        "author": "Korg / ABDSynths",
        "description": "9 sonidos de la DDM-220 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_kr55": {
        "folder": "Korg KR55",
        "bank": "Korg_KR55_Drums.abdbank",
        "id": "korg_kr55_drums",
        "name": "Korg KR-55 Rhythm Arranger",
        "author": "Korg / ABDSynths",
        "description": "10 sonidos de la KR-55 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "roland_tr1_proto": {
        "folder": "Roland TR-1 Prototype",
        "bank": "Roland_TR1_Prototype_Drums.abdbank",
        "id": "roland_tr1_proto_drums",
        "name": "Roland TR-1 Prototype",
        "author": "Roland / ABDSynths",
        "description": "19 sonidos del prototipo TR-1 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "roland_tr41_proto": {
        "folder": "Roland TR-41 Prototype",
        "bank": "Roland_TR41_Prototype_Drums.abdbank",
        "id": "roland_tr41_proto_drums",
        "name": "Roland TR-41 Prototype",
        "author": "Roland / ABDSynths",
        "description": "17 sonidos del prototipo TR-41 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_minipops": {
        "folder": "Korg Minipops",
        "bank": "Korg_Minipops_Drums.abdbank",
        "id": "korg_minipops_drums",
        "name": "Korg Minipops",
        "author": "Korg / ABDSynths",
        "description": "13 sonidos de la Minipops original a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "fairlight_cmi_iix": {
        "folder": "Fairlight CMI IIx",
        "bank": "Fairlight_CMIIx_Drums.abdbank",
        "id": "fairlight_cmi_iix_drums",
        "name": "Fairlight CMI IIx",
        "author": "Fairlight / ABDSynths",
        "description": "69 sonidos del Fairlight CMI IIx a 48 kHz, float32 convertido a PCM24 sin cambiar la frecuencia.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "emu_pro_cussion": {
        "folder": "EMU Pro-Cussion",
        "bank": "Emu_ProCussion_Drums.abdbank",
        "id": "emu_pro_cussion_drums",
        "name": "E-mu Pro-Cussion",
        "author": "E-mu / ABDSynths",
        "description": "71 muestras numeradas 01-71 del módulo Pro-Cussion, float32 a 48 kHz convertidas a PCM24.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..71; asignación secuencial pendiente de contraste con el manual."],
    },
    "cheetah_md16": {
        "folder": "Cheetah MD16",
        "bank": "Cheetah_MD16_Drums.abdbank",
        "id": "cheetah_md16_drums",
        "name": "Cheetah MD16 Drum Machine",
        "author": "Cheetah / ABDSynths",
        "description": "95 muestras numeradas 01-95 de la MD16 a 44,1 kHz / 16 bit mono; las que exceden 127 van a notas libres.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..95; asignación secuencial pendiente de contraste con el manual."],
    },
    "akai_mpc2000": {
        "folder": "Akai MPC2000",
        "bank": "Akai_MPC2000_Drums.abdbank",
        "id": "akai_mpc2000_drums",
        "name": "Akai MPC2000 Drum Kit",
        "author": "Akai / ABDSynths",
        "description": "42 sonidos del MPC2000 a 44,1 kHz / 16 bit, mono y estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos de los pads; mapa GM."],
    },
    "akai_xr10": {
        "folder": "Akai XR-10",
        "bank": "Akai_XR10_Drums.abdbank",
        "id": "akai_xr10_drums",
        "name": "Akai XR-10 Rhythm Composer",
        "author": "Akai / ABDSynths",
        "description": "57 sonidos de la XR-10 a 44,1 kHz / 16 bit estéreo, organizados por subdirectorio.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "boss_sp505": {
        "folder": "Boss SP-505",
        "bank": "Boss_SP505_Drums.abdbank",
        "id": "boss_sp505_drums",
        "name": "Boss SP-505 Sampler",
        "author": "Boss / ABDSynths",
        "description": "48 sonidos de la SP-505 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con referencias a cajas clásicas; mapa GM."],
    },
    "clavia_nord_drum": {
        "folder": "Clavia Nord-Drum",
        "bank": "Clavia_NordDrum_Drums.abdbank",
        "id": "clavia_nord_drum_drums",
        "name": "Clavia Nord Drum",
        "author": "Clavia / ABDSynths",
        "description": "35 sonidos del Nord Drum a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos y sintéticos; mapa GM."],
    },
    "electroharmonix_drm32": {
        "folder": "Electro-Harmonix DRM-32",
        "bank": "ElectroHarmonix_DRM32_Drums.abdbank",
        "id": "electroharmonix_drm32_drums",
        "name": "Electro-Harmonix DRM-32",
        "author": "Electro-Harmonix / ABDSynths",
        "description": "27 sonidos del DRM-32 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "fricke_mfb501": {
        "folder": "Fricke MFB 501",
        "bank": "Fricke_MFB501_Drums.abdbank",
        "id": "fricke_mfb501_drums",
        "name": "Fricke MFB 501",
        "author": "Fricke / ABDSynths",
        "description": "28 sonidos del MFB 501 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos/abreviados; mapa GM."],
    },
    "kawai_r50": {
        "folder": "Kawai R-50",
        "bank": "Kawai_R50_Drums.abdbank",
        "id": "kawai_r50_drums",
        "name": "Kawai R-50 Rhythm Composer",
        "author": "Kawai / ABDSynths",
        "description": "26 sonidos de la R-50 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres abreviados; mapa GM."],
    },
    "korg_sr120": {
        "folder": "Korg SR-120",
        "bank": "Korg_SR120_Drums.abdbank",
        "id": "korg_sr120_drums",
        "name": "Korg SR-120 Sequencer Rhythm",
        "author": "Korg / ABDSynths",
        "description": "17 muestras numeradas 01-17 del SR-120, float32 a 48 kHz convertidas a PCM24.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "sources": ["Códigos 01..17; asignación secuencial pendiente de contraste con el manual."],
    },
    "roland_sp606": {
        "folder": "Roland SP-606",
        "bank": "Roland_SP606_Drums.abdbank",
        "id": "roland_sp606_drums",
        "name": "Roland SP-606 Sampler",
        "author": "Roland / ABDSynths",
        "description": "46 sonidos de la SP-606 a 44,1 kHz / 16 bit mono, organizados en bancos.",
        "mode": "gm_standard",
        "sources": ["Nombres de banco y muestra; mapa GM."],
    },
    "simmons_sds5": {
        "folder": "Simmons SDS5",
        "bank": "Simmons_SDS5_Drums.abdbank",
        "id": "simmons_sds5_drums",
        "name": "Simmons SDS5 Electronic Drum Kit",
        "author": "Simmons / ABDSynths",
        "description": "109 sonidos de la SDS5, predominantemente a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos con sufijo de variante; mapa GM."],
    },
    "yamaha_ex7_drums": {
        "folder": "Yamaha EX7 Drums",
        "bank": "Yamaha_EX7_Drums.abdbank",
        "id": "yamaha_ex7_drums_drums",
        "name": "Yamaha EX7 Drum Kit",
        "author": "Yamaha / ABDSynths",
        "description": "81 sonidos Glexd01-Glexd81 del EX7, float32 a 48 kHz convertidos a PCM24.",
        "mode": "hardware_native",
        "numeric_base": 35,
        "numeric_regex": r"Glexd(\d+)\.WAV$",
        "sources": ["Códigos Glexd01..Glexd81; asignación secuencial pendiente de contraste con el manual."],
    },
    "yamaha_rm1x": {
        "folder": "Yamaha RM1X",
        "bank": "Yamaha_RM1X_Drums.abdbank",
        "id": "yamaha_rm1x_drums",
        "name": "Yamaha RM1x Groovebox",
        "author": "Yamaha / ABDSynths",
        "description": "69 sonidos de percusión del RM1x a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "yamaha_ry20": {
        "folder": "Yamaha RY20",
        "bank": "Yamaha_RY20_Drums.abdbank",
        "id": "yamaha_ry20_drums",
        "name": "Yamaha RY20 Rhythm Composer",
        "author": "Yamaha / ABDSynths",
        "description": "109 sonidos de la RY20 a 48 kHz / 24 bit, mono y estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "jomox_xbase09": {
        "folder": "Jomox Xbase09",
        "bank": "Jomox_Xbase09_Drums.abdbank",
        "id": "jomox_xbase09_drums",
        "name": "Jomox Xbase09",
        "author": "Jomox / ABDSynths",
        "description": "102 sonidos del Xbase09 a 48 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "vermona_drm1_mk3": {
        "folder": "Vermona DRM1-MK3",
        "bank": "Vermona_DRM1_MK3_Drums.abdbank",
        "id": "vermona_drm1_mk3_drums",
        "name": "Vermona DRM1 MK3",
        "author": "Vermona / ABDSynths",
        "description": "97 sonidos del DRM1 MK3 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "yamaha_su700": {
        "folder": "Yamaha SU700",
        "bank": "Yamaha_SU700_Drums.abdbank",
        "id": "yamaha_su700_drums",
        "name": "Yamaha SU700 Sampler",
        "author": "Yamaha / ABDSynths",
        "description": "95 sonidos de la SU700 a 44,1 kHz, 16 y 24 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos y por subdirectorio; mapa GM."],
    },
    "quasimidi_technox": {
        "folder": "Quasimidi-Technox",
        "bank": "Quasimidi_Technox_Drums.abdbank",
        "id": "quasimidi_technox_drums",
        "name": "Quasimidi Technox",
        "author": "Quasimidi / ABDSynths",
        "description": "94 sonidos del Technox a 44,1 kHz / 24 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "fairlight_cmi_iii": {
        "folder": "Fairlight CMI III",
        "bank": "Fairlight_CMI_III_Drums.abdbank",
        "id": "fairlight_cmi_iii_drums",
        "name": "Fairlight CMI III",
        "author": "Fairlight / ABDSynths",
        "description": "93 sonidos del CMI III, 91 a 44,1 kHz y 2 a 22,05 kHz, todos 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM. Se conserva la frecuencia original de cada muestra."],
    },
    "formanta_polivoks": {
        "folder": "Formanta-Radio-Plant Polivoks",
        "bank": "Formanta_Polivoks_Drums.abdbank",
        "id": "formanta_polivoks_drums",
        "name": "Formanta Polivoks",
        "author": "Formanta / ABDSynths",
        "description": "91 sonidos del Polivoks a 44,1 kHz; 26 muestras float32 estéreo convertidas a PCM24.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "roland_u110": {
        "folder": "Roland U110",
        "bank": "Roland_U110_Drums.abdbank",
        "id": "roland_u110_drums",
        "name": "Roland U-110",
        "author": "Roland / ABDSynths",
        "description": "87 sonidos de percusión del U-110 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "soundmaster_sm8": {
        "folder": "SoundMaster SM-8",
        "bank": "SoundMaster_SM8_Drums.abdbank",
        "id": "soundmaster_sm8_drums",
        "name": "SoundMaster SM-8",
        "author": "SoundMaster / ABDSynths",
        "description": "84 sonidos del SM-8 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "univox_sr95": {
        "folder": "Univox SR-95",
        "bank": "Univox_SR95_Drums.abdbank",
        "id": "univox_sr95_drums",
        "name": "Univox SR-95",
        "author": "Univox / ABDSynths",
        "description": "80 sonidos del SR-95 a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "tama_ts206": {
        "folder": "Tama TS-206",
        "bank": "Tama_TS206_Drums.abdbank",
        "id": "tama_ts206_drums",
        "name": "Tama TS-206",
        "author": "Tama / ABDSynths",
        "description": "79 sonidos del TS-206 a 44,1 kHz / 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "simmons_sdx": {
        "folder": "Simmons SDX",
        "bank": "Simmons_SDX_Drums.abdbank",
        "id": "simmons_sdx_drums",
        "name": "Simmons SDX",
        "author": "Simmons / ABDSynths",
        "description": "56 sonidos del SDX, predominantemente a 44,1 kHz / 16 bit mono; se conservan las frecuencias originales atípicas.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "fricke_schlagzwerg": {
        "folder": "Fricke Schlagzwerg",
        "bank": "Fricke_Schlagzwerg_Drums.abdbank",
        "id": "fricke_schlagzwerg_drums",
        "name": "Fricke Schlagzwerg",
        "author": "Fricke / ABDSynths",
        "description": "119 sonidos del Schlagzwerg a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "access_virus_b": {
        "folder": "Access Virus - B",
        "bank": "Access_Virus_B_Drums.abdbank",
        "id": "access_virus_b_drums",
        "name": "Access Virus B",
        "author": "Access / ABDSynths",
        "description": "119 sonidos de percusión del Virus B a 44,1 kHz, float32 estéreo convertidos a PCM24.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "roland_jv2080": {
        "folder": "Roland JV-2080",
        "bank": "Roland_JV2080_Drums.abdbank",
        "id": "roland_jv2080_drums",
        "name": "Roland JV-2080",
        "author": "Roland / ABDSynths",
        "description": "115 sonidos de percusión del JV-2080 a 44,1 kHz / 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "sony_dpsf7": {
        "folder": "Sony DPS-F7",
        "bank": "Sony_DPSF7_Drums.abdbank",
        "id": "sony_dpsf7_drums",
        "name": "Sony DPS-F7",
        "author": "Sony / ABDSynths",
        "description": "112 sonidos del DPS-F7 a 44,1 kHz / 16 bit mono, organizados por kit.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "roland_juno_d": {
        "folder": "Roland Juno-D",
        "bank": "Roland_JunoD_Drums.abdbank",
        "id": "roland_juno_d_drums",
        "name": "Roland Juno-D",
        "author": "Roland / ABDSynths",
        "description": "109 sonidos de percusión de la Juno-D a 44,1 kHz, 16 bit y una muestra a 24 bit, estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "korg_wavestation_sr": {
        "folder": "Korg Wavestation-SR",
        "bank": "Korg_Wavestation_SR_Drums.abdbank",
        "id": "korg_wavestation_sr_drums",
        "name": "Korg Wavestation SR",
        "author": "Korg / ABDSynths",
        "description": "103 sonidos del Wavestation SR a 48 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por banco de ondas; mapa GM."],
    },
    "korg_05rw": {
        "folder": "Korg 05R-W",
        "bank": "Korg_05RW_Drums.abdbank",
        "id": "korg_05rw_drums",
        "name": "Korg 05R/W",
        "author": "Korg / ABDSynths",
        "description": "98 sonidos del 05R/W a 44,1 kHz / 16 bit mono, organizados por subdirectorio.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "roland_s550": {
        "folder": "Roland S-550",
        "bank": "Roland_S550_Drums.abdbank",
        "id": "roland_s550_drums",
        "name": "Roland S-550",
        "author": "Roland / ABDSynths",
        "description": "86 sonidos del S-550, 78 a 30 kHz y 8 a 15 kHz, 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "fricke_mfb502": {
        "folder": "Fricke MFB 502",
        "bank": "Fricke_MFB502_Drums.abdbank",
        "id": "fricke_mfb502_drums",
        "name": "Fricke MFB 502",
        "author": "Fricke / ABDSynths",
        "description": "79 sonidos de la MFB 502 a 44,1 kHz / 16 bit, mono y estéreo, organizados por kit.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "kurzweil_k2500": {
        "folder": "Kurzweil K2500",
        "bank": "Kurzweil_K2500_Drums.abdbank",
        "id": "kurzweil_k2500_drums",
        "name": "Kurzweil K2500",
        "author": "Kurzweil / ABDSynths",
        "description": "72 sonidos de percusión del K2500 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "vermona_drm2": {
        "folder": "Vermona DRM2",
        "bank": "Vermona_DRM2_Drums.abdbank",
        "id": "vermona_drm2_drums",
        "name": "Vermona DRM2",
        "author": "Vermona / ABDSynths",
        "description": "53 sonidos del DRM2 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "stylophone_beatbox": {
        "folder": "Stylophone Beatbox",
        "bank": "Stylophone_Beatbox_Drums.abdbank",
        "id": "stylophone_beatbox_drums",
        "name": "Stylophone Beatbox",
        "author": "Stylophone / ABDSynths",
        "description": "51 sonidos del Beatbox a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "pollard_syndrum178": {
        "folder": "Pollard Syndrum-178",
        "bank": "Pollard_Syndrum178_Drums.abdbank",
        "id": "pollard_syndrum178_drums",
        "name": "Pollard Syndrum 178",
        "author": "Pollard / ABDSynths",
        "description": "123 sonidos del Syndrum 178 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "star_synare3": {
        "folder": "Star-Instruments Synare-3",
        "bank": "Star_Synare3_Drums.abdbank",
        "id": "star_synare3_drums",
        "name": "Star Instruments Synare 3",
        "author": "Star Instruments / ABDSynths",
        "description": "120 sonidos del Synare 3 a 48 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "access_virus_ti": {
        "folder": "Access Virus - TI",
        "bank": "Access_Virus_TI_Drums.abdbank",
        "id": "access_virus_ti_drums",
        "name": "Access Virus TI",
        "author": "Access / ABDSynths",
        "description": "102 sonidos de percusión del Virus TI a 44,1 kHz, 16 y 24 bit, mono y estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "clavia_nord_modular": {
        "folder": "Clavia Nord-Modular",
        "bank": "Clavia_NordModular_Drums.abdbank",
        "id": "clavia_nord_modular_drums",
        "name": "Clavia Nord Modular",
        "author": "Clavia / ABDSynths",
        "description": "102 sonidos de percusión del Nord Modular a 44,1 kHz / 16 bit, mono y estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por parche; mapa GM."],
    },
    "cwejman_s1_mk2": {
        "folder": "Cwejman S1 MK2",
        "bank": "Cwejman_S1_MK2_Drums.abdbank",
        "id": "cwejman_s1_mk2_drums",
        "name": "Cwejman S1 MK2",
        "author": "Cwejman / ABDSynths",
        "description": "93 sonidos del S1 MK2 a 48 kHz / 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "boss_dr550_mk2": {
        "folder": "Boss DR-550 MK2",
        "bank": "Boss_DR550_MK2_Drums.abdbank",
        "id": "boss_dr550_mk2_drums",
        "name": "Boss DR-550 MK2",
        "author": "Boss / ABDSynths",
        "description": "91 sonidos de la DR-550 MK2 a 48 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_s3": {
        "folder": "Korg S3",
        "bank": "Korg_S3_Drums.abdbank",
        "id": "korg_s3_drums",
        "name": "Korg S3",
        "author": "Korg / ABDSynths",
        "description": "88 sonidos del S3 a 44,1 kHz / 16 bit, mono y estéreo, por banco.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "casio_ctk5000": {
        "folder": "Casio CTK-5000",
        "bank": "Casio_CTK5000_Drums.abdbank",
        "id": "casio_ctk5000_drums",
        "name": "Casio CTK-5000",
        "author": "Casio / ABDSynths",
        "description": "86 sonidos de la CTK-5000 a 16 bit estéreo: 57 a 48 kHz y 29 a 44,1 kHz.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "yamaha_dx7": {
        "folder": "Yamaha DX7",
        "bank": "Yamaha_DX7_Drums.abdbank",
        "id": "yamaha_dx7_drums",
        "name": "Yamaha DX7",
        "author": "Yamaha / ABDSynths",
        "description": "74 sonidos de percusión del DX7 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_z1": {
        "folder": "Korg Z1",
        "bank": "Korg_Z1_Drums.abdbank",
        "id": "korg_z1_drums",
        "name": "Korg Z1",
        "author": "Korg / ABDSynths",
        "description": "71 sonidos de percusión del Z1 a 48 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "msc_dl909": {
        "folder": "MSC DL-909",
        "bank": "MSC_DL909_Drums.abdbank",
        "id": "msc_dl909_drums",
        "name": "MSC DL-909",
        "author": "MSC / ABDSynths",
        "description": "70 sonidos del DL-909 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "vermona_drm1_mk2": {
        "folder": "Vermona DRM1-MK2",
        "bank": "Vermona_DRM1_MK2_Drums.abdbank",
        "id": "vermona_drm1_mk2_drums",
        "name": "Vermona DRM1 MK2",
        "author": "Vermona / ABDSynths",
        "description": "63 sonidos del DRM1 MK2 a 96 kHz / 24 bit estéreo, organizados por subdirectorio.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos por subdirectorio; mapa GM."],
    },
    "yamaha_motif_es8": {
        "folder": "Yamaha Motif-ES8",
        "bank": "Yamaha_Motif_ES8_Drums.abdbank",
        "id": "yamaha_motif_es8_drums",
        "name": "Yamaha Motif ES8",
        "author": "Yamaha / ABDSynths",
        "description": "127 sonidos de percusión del Motif ES8 a 44,1 kHz / 16 bit mono; nombres de archivo numéricos.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "roland_tr808_hifi": {
        "folder": "Roland TR808 hifi set",
        "bank": "Roland_TR808_HiFi_Drums.abdbank",
        "id": "roland_tr808_hifi_drums",
        "name": "Roland TR-808 HiFi Set",
        "author": "Roland / ABDSynths",
        "description": "116 sonidos de la TR-808 a 44,1 kHz / 16 bit mono, con etiquetas de instrumento y variación.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_x5": {
        "folder": "Korg X5",
        "bank": "Korg_X5_Drums.abdbank",
        "id": "korg_x5_drums",
        "name": "Korg X5",
        "author": "Korg / ABDSynths",
        "description": "109 sonidos de percusión del X5 a 44,1 kHz / 16 bit mono; nombres de archivo numéricos.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "akai_mpc1000": {
        "folder": "Akai MPC1000",
        "bank": "Akai_MPC1000_Drums.abdbank",
        "id": "akai_mpc1000_drums",
        "name": "Akai MPC1000",
        "author": "Akai / ABDSynths",
        "description": "108 sonidos de la MPC1000 a 44,1 kHz, 91 mono y 16 estéreo, más una muestra a 32,075 kHz; frecuencias conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "syncussion_zapp": {
        "folder": "Syncussion Zapp",
        "bank": "Syncussion_Zapp_Drums.abdbank",
        "id": "syncussion_zapp_drums",
        "name": "Syncussion Zapp",
        "author": "Syncussion / ABDSynths",
        "description": "104 sonidos del Zapp a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "korg_volca_sample": {
        "folder": "Korg Volca Sample",
        "bank": "Korg_Volca_Sample_Drums.abdbank",
        "id": "korg_volca_sample_drums",
        "name": "Korg Volca Sample",
        "author": "Korg / ABDSynths",
        "description": "99 sonidos del Volca Sample a 48 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "analog_solutions_concussor": {
        "folder": "Analog-Solutions Concussor",
        "bank": "Analog_Solutions_Concussor_Drums.abdbank",
        "id": "analog_solutions_concussor_drums",
        "name": "Analog Solutions Concussor",
        "author": "Analog Solutions / ABDSynths",
        "description": "98 sonidos del Concussor a 44,1 kHz / 16 bit mono, con etiquetas de instrumento y variación.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "korg_es1_mkii": {
        "folder": "Korg ES-1 MKII",
        "bank": "Korg_ES1_MKII_Drums.abdbank",
        "id": "korg_es1_mkii_drums",
        "name": "Korg ES-1 MKII",
        "author": "Korg / ABDSynths",
        "description": "86 sonidos del ES-1 MKII a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "yamaha_an200": {
        "folder": "Yamaha AN200",
        "bank": "Yamaha_AN200_Drums.abdbank",
        "id": "yamaha_an200_drums",
        "name": "Yamaha AN200",
        "author": "Yamaha / ABDSynths",
        "description": "81 sonidos de percusión del AN200 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "jomox_xbase888": {
        "folder": "Jomox Xbase888",
        "bank": "Jomox_Xbase888_Drums.abdbank",
        "id": "jomox_xbase888_drums",
        "name": "Jomox Xbase888",
        "author": "Jomox / ABDSynths",
        "description": "74 sonidos del Xbase888 a 48 kHz / 24 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "pearl_sy1": {
        "folder": "Pearl SY-1",
        "bank": "Pearl_SY1_Drums.abdbank",
        "id": "pearl_sy1_drums",
        "name": "Pearl SY-1",
        "author": "Pearl / ABDSynths",
        "description": "74 sonidos del SY-1 a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "korg_monopoly": {
        "folder": "Korg Monopoly",
        "bank": "Korg_Monopoly_Drums.abdbank",
        "id": "korg_monopoly_drums",
        "name": "Korg Monopoly",
        "author": "Korg / ABDSynths",
        "description": "68 sonidos de percusión del Monopoly a 44,1 kHz / 24 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "korg_trident": {
        "folder": "Korg Trident",
        "bank": "Korg_Trident_Drums.abdbank",
        "id": "korg_trident_drums",
        "name": "Korg Trident",
        "author": "Korg / ABDSynths",
        "description": "66 sonidos de percusión del Trident a 44,1 kHz / 16 bit estéreo.",
        "mode": "gm_standard",
        "sources": ["Nombres numéricos de archivo; mapa GM por posición."],
    },
    "polyvox_analog_drums": {
        "folder": "Polyvox Analog Synthesizer Drums",
        "bank": "Polyvox_Analog_Drums.abdbank",
        "id": "polyvox_analog_drums",
        "name": "Polyvox Analog Synthesizer Drums",
        "author": "Polyvox / ABDSynths",
        "description": "65 sonidos analógicos de percusión a 44,1 kHz / 16 bit mono.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM."],
    },
    "sonic_core_eds16_v2": {
        "folder": "Sonic-Core EDS16-V2",
        "bank": "Sonic_Core_EDS16_V2_Drums.abdbank",
        "id": "sonic_core_eds16_v2_drums",
        "name": "Sonic Core EDS16 V2",
        "author": "Sonic / ABDSynths",
        "description": "65 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_jd_990": {
        "folder": "Roland JD-990",
        "bank": "Roland_JD_990_Drums.abdbank",
        "id": "roland_jd_990_drums",
        "name": "Roland JD 990",
        "author": "Roland / ABDSynths",
        "description": "62 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_js_5": {
        "folder": "Boss JS-5",
        "bank": "Boss_JS_5_Drums.abdbank",
        "id": "boss_js_5_drums",
        "name": "Boss JS 5",
        "author": "Boss / ABDSynths",
        "description": "61 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_k4": {
        "folder": "Kawai K4",
        "bank": "Kawai_K4_Drums.abdbank",
        "id": "kawai_k4_drums",
        "name": "Kawai K4",
        "author": "Kawai / ABDSynths",
        "description": "61 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_d_10_l_a": {
        "folder": "Roland D-10 L.A",
        "bank": "Roland_D_10_L_A_Drums.abdbank",
        "id": "roland_d_10_l_a_drums",
        "name": "Roland D 10 L.A",
        "author": "Roland / ABDSynths",
        "description": "61 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "electron_sidstation": {
        "folder": "Electron Sidstation",
        "bank": "Electron_Sidstation_Drums.abdbank",
        "id": "electron_sidstation_drums",
        "name": "Electron Sidstation",
        "author": "Electron / ABDSynths",
        "description": "60 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "quintronics_drum_buddy": {
        "folder": "Quintronics Drum-Buddy",
        "bank": "Quintronics_Drum_Buddy_Drums.abdbank",
        "id": "quintronics_drum_buddy_drums",
        "name": "Quintronics Drum Buddy",
        "author": "Quintronics / ABDSynths",
        "description": "60 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "jen_sx1000": {
        "folder": "Jen SX1000",
        "bank": "Jen_SX1000_Drums.abdbank",
        "id": "jen_sx1000_drums",
        "name": "Jen SX1000",
        "author": "Jen / ABDSynths",
        "description": "59 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_ds_10": {
        "folder": "Korg DS-10",
        "bank": "Korg_DS_10_Drums.abdbank",
        "id": "korg_ds_10_drums",
        "name": "Korg DS 10",
        "author": "Korg / ABDSynths",
        "description": "59 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_sy22": {
        "folder": "Yamaha SY22",
        "bank": "Yamaha_SY22_Drums.abdbank",
        "id": "yamaha_sy22_drums",
        "name": "Yamaha SY22",
        "author": "Yamaha / ABDSynths",
        "description": "59 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ry_10": {
        "folder": "Yamaha RY-10",
        "bank": "Yamaha_RY_10_Drums.abdbank",
        "id": "yamaha_ry_10_drums",
        "name": "Yamaha RY 10",
        "author": "Yamaha / ABDSynths",
        "description": "57 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "fairlight_cmi_iic": {
        "folder": "Fairlight CMI IIc",
        "bank": "Fairlight_CMI_IIc_Drums.abdbank",
        "id": "fairlight_cmi_iic_drums",
        "name": "Fairlight CMI IIc",
        "author": "Fairlight / ABDSynths",
        "description": "54 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_motif_es6": {
        "folder": "Yamaha Motif-ES6",
        "bank": "Yamaha_Motif_ES6_Drums.abdbank",
        "id": "yamaha_motif_es6_drums",
        "name": "Yamaha Motif ES6",
        "author": "Yamaha / ABDSynths",
        "description": "54 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_wavestation": {
        "folder": "Korg Wavestation",
        "bank": "Korg_Wavestation_Drums.abdbank",
        "id": "korg_wavestation_drums",
        "name": "Korg Wavestation",
        "author": "Korg / ABDSynths",
        "description": "51 sonidos de percussion a 48 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_tg_33": {
        "folder": "Yamaha TG-33",
        "bank": "Yamaha_TG_33_Drums.abdbank",
        "id": "yamaha_tg_33_drums",
        "name": "Yamaha TG 33",
        "author": "Yamaha / ABDSynths",
        "description": "51 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "oberheim_matrix_1000": {
        "folder": "Oberheim Matrix 1000",
        "bank": "Oberheim_Matrix_1000_Drums.abdbank",
        "id": "oberheim_matrix_1000_drums",
        "name": "Oberheim Matrix 1000",
        "author": "Oberheim / ABDSynths",
        "description": "50 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mutable_instruments_anushry": {
        "folder": "Mutable-Instruments Anushry",
        "bank": "Mutable_Instruments_Anushry_Drums.abdbank",
        "id": "mutable_instruments_anushry_drums",
        "name": "Mutable Instruments Anushry",
        "author": "Mutable / ABDSynths",
        "description": "47 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mpc_dsm_2": {
        "folder": "MPC DSM-2",
        "bank": "MPC_DSM_2_Drums.abdbank",
        "id": "mpc_dsm_2_drums",
        "name": "MPC DSM 2",
        "author": "MPC / ABDSynths",
        "description": "46 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "new_england_digital_synclavier": {
        "folder": "New-England Digital-Synclavier",
        "bank": "New_England_Digital_Synclavier_Drums.abdbank",
        "id": "new_england_digital_synclavier_drums",
        "name": "New England Digital Synclavier",
        "author": "New / ABDSynths",
        "description": "46 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_jd_800": {
        "folder": "Roland JD-800",
        "bank": "Roland_JD_800_Drums.abdbank",
        "id": "roland_jd_800_drums",
        "name": "Roland JD 800",
        "author": "Roland / ABDSynths",
        "description": "46 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_rapman": {
        "folder": "Casio Rapman",
        "bank": "Casio_Rapman_Drums.abdbank",
        "id": "casio_rapman_drums",
        "name": "Casio Rapman",
        "author": "Casio / ABDSynths",
        "description": "45 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "simmons_mtx9": {
        "folder": "Simmons MTX9",
        "bank": "Simmons_MTX9_Drums.abdbank",
        "id": "simmons_mtx9_drums",
        "name": "Simmons MTX9",
        "author": "Simmons / ABDSynths",
        "description": "45 sonidos de percussion por subdirectorio a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "wersi_wm_24": {
        "folder": "Wersi WM 24",
        "bank": "Wersi_WM_24_Drums.abdbank",
        "id": "wersi_wm_24_drums",
        "name": "Wersi WM 24",
        "author": "Wersi / ABDSynths",
        "description": "45 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_m1": {
        "folder": "Korg M1",
        "bank": "Korg_M1_Drums.abdbank",
        "id": "korg_m1_drums",
        "name": "Korg M1",
        "author": "Korg / ABDSynths",
        "description": "44 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_r_50e": {
        "folder": "Kawai R-50e",
        "bank": "Kawai_R_50e_Drums.abdbank",
        "id": "kawai_r_50e_drums",
        "name": "Kawai R 50e",
        "author": "Kawai / ABDSynths",
        "description": "40 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_mc09": {
        "folder": "Roland MC09",
        "bank": "Roland_MC09_Drums.abdbank",
        "id": "roland_mc09_drums",
        "name": "Roland MC09",
        "author": "Roland / ABDSynths",
        "description": "40 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "simmons_sds2000": {
        "folder": "Simmons SDS2000",
        "bank": "Simmons_SDS2000_Drums.abdbank",
        "id": "simmons_sds2000_drums",
        "name": "Simmons SDS2000",
        "author": "Simmons / ABDSynths",
        "description": "40 sonidos de percussion por subdirectorio a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "visco_space_drum": {
        "folder": "Visco Space Drum",
        "bank": "Visco_Space_Drum_Drums.abdbank",
        "id": "visco_space_drum_drums",
        "name": "Visco Space Drum",
        "author": "Visco / ABDSynths",
        "description": "40 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_12": {
        "folder": "Yamaha DD-12",
        "bank": "Yamaha_DD_12_Drums.abdbank",
        "id": "yamaha_dd_12_drums",
        "name": "Yamaha DD 12",
        "author": "Yamaha / ABDSynths",
        "description": "40 sonidos de percussion a 44,1 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "drumfire_df_500": {
        "folder": "Drumfire DF-500",
        "bank": "Drumfire_DF_500_Drums.abdbank",
        "id": "drumfire_df_500_drums",
        "name": "Drumfire DF 500",
        "author": "Drumfire / ABDSynths",
        "description": "39 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "ketron_sd_5": {
        "folder": "Ketron SD-5",
        "bank": "Ketron_SD_5_Drums.abdbank",
        "id": "ketron_sd_5_drums",
        "name": "Ketron SD 5",
        "author": "Ketron / ABDSynths",
        "description": "39 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mam_adx_1": {
        "folder": "MAM ADX-1",
        "bank": "MAM_ADX_1_Drums.abdbank",
        "id": "mam_adx_1_drums",
        "name": "MAM ADX 1",
        "author": "MAM / ABDSynths",
        "description": "38 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "simmons_sds1000": {
        "folder": "Simmons SDS1000",
        "bank": "Simmons_SDS1000_Drums.abdbank",
        "id": "simmons_sds1000_drums",
        "name": "Simmons SDS1000",
        "author": "Simmons / ABDSynths",
        "description": "38 sonidos de percussion por subdirectorio a 44,1 kHz / 16 bit y 24 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "dave_smith_instruments": {
        "folder": "Dave Smith Instruments",
        "bank": "Dave_Smith_Instruments_Drums.abdbank",
        "id": "dave_smith_instruments_drums",
        "name": "Dave Smith Instruments",
        "author": "Dave / ABDSynths",
        "description": "37 sonidos de percussion por subdirectorio a 44,1 kHz / 16 bit y 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "technics_ax5": {
        "folder": "Technics AX5",
        "bank": "Technics_AX5_Drums.abdbank",
        "id": "technics_ax5_drums",
        "name": "Technics AX5",
        "author": "Technics / ABDSynths",
        "description": "37 sonidos de percussion a 22,05 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "wiard_300_series_modular": {
        "folder": "Wiard 300-Series-Modular",
        "bank": "Wiard_300_Series_Modular_Drums.abdbank",
        "id": "wiard_300_series_modular_drums",
        "name": "Wiard 300 Series Modular",
        "author": "Wiard / ABDSynths",
        "description": "37 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_emr_1": {
        "folder": "Yamaha EMR-1",
        "bank": "Yamaha_EMR_1_Drums.abdbank",
        "id": "yamaha_emr_1_drums",
        "name": "Yamaha EMR 1",
        "author": "Yamaha / ABDSynths",
        "description": "37 sonidos de percussion a 96 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "zoom_rt_234": {
        "folder": "Zoom RT-234",
        "bank": "Zoom_RT_234_Drums.abdbank",
        "id": "zoom_rt_234_drums",
        "name": "Zoom RT 234",
        "author": "Zoom / ABDSynths",
        "description": "37 sonidos de percussion por subdirectorio a 48 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "hammond_auto_vari64": {
        "folder": "Hammond Auto-Vari64",
        "bank": "Hammond_Auto_Vari64_Drums.abdbank",
        "id": "hammond_auto_vari64_drums",
        "name": "Hammond Auto Vari64",
        "author": "Hammond / ABDSynths",
        "description": "36 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_w_30": {
        "folder": "Roland W-30",
        "bank": "Roland_W_30_Drums.abdbank",
        "id": "roland_w_30_drums",
        "name": "Roland W 30",
        "author": "Roland / ABDSynths",
        "description": "36 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ptx8": {
        "folder": "Yamaha PTX8",
        "bank": "Yamaha_PTX8_Drums.abdbank",
        "id": "yamaha_ptx8_drums",
        "name": "Yamaha PTX8",
        "author": "Yamaha / ABDSynths",
        "description": "36 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "noise_engineering_basimilus_iteritas": {
        "folder": "Noise-Engineering Basimilus-Iteritas",
        "bank": "Noise_Engineering_Basimilus_Iteritas_Drums.abdbank",
        "id": "noise_engineering_basimilus_iteritas_drums",
        "name": "Noise Engineering Basimilus Iteritas",
        "author": "Noise / ABDSynths",
        "description": "35 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_sa_10": {
        "folder": "Casio SA-10",
        "bank": "Casio_SA_10_Drums.abdbank",
        "id": "casio_sa_10_drums",
        "name": "Casio SA 10",
        "author": "Casio / ABDSynths",
        "description": "34 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "daytone_drum_synthe_rds": {
        "folder": "Daytone Drum-Synthe-RDS",
        "bank": "Daytone_Drum_Synthe_RDS_Drums.abdbank",
        "id": "daytone_drum_synthe_rds_drums",
        "name": "Daytone Drum Synthe RDS",
        "author": "Daytone / ABDSynths",
        "description": "33 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "gulbransen_sar_1": {
        "folder": "Gulbransen SAR-1",
        "bank": "Gulbransen_SAR_1_Drums.abdbank",
        "id": "gulbransen_sar_1_drums",
        "name": "Gulbransen SAR 1",
        "author": "Gulbransen / ABDSynths",
        "description": "33 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "hammond_rhythm2": {
        "folder": "Hammond Rhythm2",
        "bank": "Hammond_Rhythm2_Drums.abdbank",
        "id": "hammond_rhythm2_drums",
        "name": "Hammond Rhythm2",
        "author": "Hammond / ABDSynths",
        "description": "33 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_e10": {
        "folder": "Roland E10",
        "bank": "Roland_E10_Drums.abdbank",
        "id": "roland_e10_drums",
        "name": "Roland E10",
        "author": "Roland / ABDSynths",
        "description": "33 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_fs1r": {
        "folder": "Yamaha FS1R",
        "bank": "Yamaha_FS1R_Drums.abdbank",
        "id": "yamaha_fs1r_drums",
        "name": "Yamaha FS1R",
        "author": "Yamaha / ABDSynths",
        "description": "33 sonidos de percussion a 48 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "akai_xe8": {
        "folder": "Akai XE8",
        "bank": "Akai_XE8_Drums.abdbank",
        "id": "akai_xe8_drums",
        "name": "Akai XE8",
        "author": "Akai / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_ma_101": {
        "folder": "Casio MA-101",
        "bank": "Casio_MA_101_Drums.abdbank",
        "id": "casio_ma_101_drums",
        "name": "Casio MA 101",
        "author": "Casio / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kay_drm1": {
        "folder": "Kay DRM1",
        "bank": "Kay_DRM1_Drums.abdbank",
        "id": "kay_drm1_drums",
        "name": "Kay DRM1",
        "author": "Varios / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_radias": {
        "folder": "Korg Radias",
        "bank": "Korg_Radias_Drums.abdbank",
        "id": "korg_radias_drums",
        "name": "Korg Radias",
        "author": "Korg / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "pearl_drx_1": {
        "folder": "Pearl DRX-1",
        "bank": "Pearl_DRX_1_Drums.abdbank",
        "id": "pearl_drx_1_drums",
        "name": "Pearl DRX 1",
        "author": "Pearl / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_m_oc1": {
        "folder": "Roland M-OC1",
        "bank": "Roland_M_OC1_Drums.abdbank",
        "id": "roland_m_oc1_drums",
        "name": "Roland M OC1",
        "author": "Roland / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "star_instruments_synare_ps_1": {
        "folder": "Star-Instruments Synare-PS-1",
        "bank": "Star_Instruments_Synare_PS_1_Drums.abdbank",
        "id": "star_instruments_synare_ps_1_drums",
        "name": "Star Instruments Synare PS 1",
        "author": "Star / ABDSynths",
        "description": "32 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "elka_drumstar_80": {
        "folder": "Elka Drumstar-80",
        "bank": "Elka_Drumstar_80_Drums.abdbank",
        "id": "elka_drumstar_80_drums",
        "name": "Elka Drumstar 80",
        "author": "Elka / ABDSynths",
        "description": "31 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_mc_808": {
        "folder": "Roland MC-808",
        "bank": "Roland_MC_808_Drums.abdbank",
        "id": "roland_mc_808_drums",
        "name": "Roland MC 808",
        "author": "Roland / ABDSynths",
        "description": "31 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "clavia_micro_modular": {
        "folder": "Clavia Micro-Modular",
        "bank": "Clavia_Micro_Modular_Drums.abdbank",
        "id": "clavia_micro_modular_drums",
        "name": "Clavia Micro Modular",
        "author": "Clavia / ABDSynths",
        "description": "30 sonidos de percussion a 48 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "elka_x1000": {
        "folder": "Elka X1000",
        "bank": "Elka_X1000_Drums.abdbank",
        "id": "elka_x1000_drums",
        "name": "Elka X1000",
        "author": "Elka / ABDSynths",
        "description": "30 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_mt32": {
        "folder": "Roland MT32",
        "bank": "Roland_MT32_Drums.abdbank",
        "id": "roland_mt32_drums",
        "name": "Roland MT32",
        "author": "Roland / ABDSynths",
        "description": "30 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_sh3a": {
        "folder": "Roland SH3A",
        "bank": "Roland_SH3A_Drums.abdbank",
        "id": "roland_sh3a_drums",
        "name": "Roland SH3A",
        "author": "Roland / ABDSynths",
        "description": "30 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "eli_cr_7030": {
        "folder": "ELI CR-7030",
        "bank": "ELI_CR_7030_Drums.abdbank",
        "id": "eli_cr_7030_drums",
        "name": "ELI CR 7030",
        "author": "ELI / ABDSynths",
        "description": "29 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "elgam_carousel": {
        "folder": "Elgam Carousel",
        "bank": "Elgam_Carousel_Drums.abdbank",
        "id": "elgam_carousel_drums",
        "name": "Elgam Carousel",
        "author": "Varios / ABDSynths",
        "description": "29 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "alesis_fx": {
        "folder": "Alesis FX",
        "bank": "Alesis_FX_Drums.abdbank",
        "id": "alesis_fx_drums",
        "name": "Alesis FX",
        "author": "Alesis / ABDSynths",
        "description": "28 sonidos de percussion a 39,063 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_mt_500": {
        "folder": "Casio MT-500",
        "bank": "Casio_MT_500_Drums.abdbank",
        "id": "casio_mt_500_drums",
        "name": "Casio MT 500",
        "author": "Casio / ABDSynths",
        "description": "28 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_mt_18": {
        "folder": "Casio MT-18",
        "bank": "Casio_MT_18_Drums.abdbank",
        "id": "casio_mt_18_drums",
        "name": "Casio MT 18",
        "author": "Casio / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "deepsky_drumbox": {
        "folder": "DeepSky Drumbox",
        "bank": "DeepSky_Drumbox_Drums.abdbank",
        "id": "deepsky_drumbox_drums",
        "name": "DeepSky Drumbox",
        "author": "DeepSky / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "eminent_solina_rhitmix": {
        "folder": "Eminent-Solina Rhitmix",
        "bank": "Eminent_Solina_Rhitmix_Drums.abdbank",
        "id": "eminent_solina_rhitmix_drums",
        "name": "Eminent Solina Rhitmix",
        "author": "Eminent / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_t3": {
        "folder": "Korg T3",
        "bank": "Korg_T3_Drums.abdbank",
        "id": "korg_t3_drums",
        "name": "Korg T3",
        "author": "Korg / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_11": {
        "folder": "Yamaha DD-11",
        "bank": "Yamaha_DD_11_Drums.abdbank",
        "id": "yamaha_dd_11_drums",
        "name": "Yamaha DD 11",
        "author": "Yamaha / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "zoom_mrt_3": {
        "folder": "Zoom MRT-3",
        "bank": "Zoom_MRT_3_Drums.abdbank",
        "id": "zoom_mrt_3_drums",
        "name": "Zoom MRT 3",
        "author": "Zoom / ABDSynths",
        "description": "27 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "lei_psr": {
        "folder": "Lei PSR",
        "bank": "Lei_PSR_Drums.abdbank",
        "id": "lei_psr_drums",
        "name": "Lei PSR",
        "author": "Varios / ABDSynths",
        "description": "26 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_50": {
        "folder": "Yamaha DD-50",
        "bank": "Yamaha_DD_50_Drums.abdbank",
        "id": "yamaha_dd_50_drums",
        "name": "Yamaha DD 50",
        "author": "Yamaha / ABDSynths",
        "description": "26 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "novation_bass_station_2": {
        "folder": "Novation Bass-Station-2",
        "bank": "Novation_Bass_Station_2_Drums.abdbank",
        "id": "novation_bass_station_2_drums",
        "name": "Novation Bass Station 2",
        "author": "Novation / ABDSynths",
        "description": "25 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_td10": {
        "folder": "Roland TD10",
        "bank": "Roland_TD10_Drums.abdbank",
        "id": "roland_td10_drums",
        "name": "Roland TD10",
        "author": "Roland / ABDSynths",
        "description": "25 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "solton_disco_64": {
        "folder": "Solton Disco-64",
        "bank": "Solton_Disco_64_Drums.abdbank",
        "id": "solton_disco_64_drums",
        "name": "Solton Disco 64",
        "author": "Solton / ABDSynths",
        "description": "25 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "tama_rockstar": {
        "folder": "Tama RockStar",
        "bank": "Tama_RockStar_Drums.abdbank",
        "id": "tama_rockstar_drums",
        "name": "Tama RockStar",
        "author": "Tama / ABDSynths",
        "description": "25 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_10": {
        "folder": "Yamaha DD-10",
        "bank": "Yamaha_DD_10_Drums.abdbank",
        "id": "yamaha_dd_10_drums",
        "name": "Yamaha DD 10",
        "author": "Yamaha / ABDSynths",
        "description": "25 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_mr_10": {
        "folder": "Yamaha MR-10",
        "bank": "Yamaha_MR_10_Drums.abdbank",
        "id": "yamaha_mr_10_drums",
        "name": "Yamaha MR 10",
        "author": "Yamaha / ABDSynths",
        "description": "25 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_rz1_2": {
        "folder": "Casio RZ1",
        "bank": "Casio_RZ1_Drums_2.abdbank",
        "id": "casio_rz1_2_drums",
        "name": "Casio RZ1",
        "author": "Casio / ABDSynths",
        "description": "24 sonidos de percussion a 44,1 kHz / 16 bit y 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "rsf_dd_30": {
        "folder": "RSF DD-30",
        "bank": "RSF_DD_30_Drums.abdbank",
        "id": "rsf_dd_30_drums",
        "name": "RSF DD 30",
        "author": "Varios / ABDSynths",
        "description": "24 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_ddr_30": {
        "folder": "Roland DDR-30",
        "bank": "Roland_DDR_30_Drums.abdbank",
        "id": "roland_ddr_30_drums",
        "name": "Roland DDR 30",
        "author": "Roland / ABDSynths",
        "description": "24 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_tr808_lofi_set": {
        "folder": "Roland TR808 lofi set",
        "bank": "Roland_TR808_lofi_set_Drums.abdbank",
        "id": "roland_tr808_lofi_set_drums",
        "name": "Roland TR808 lofi set",
        "author": "Roland / ABDSynths",
        "description": "24 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acidlab_miami": {
        "folder": "AcidLab Miami",
        "bank": "AcidLab_Miami_Drums.abdbank",
        "id": "acidlab_miami_drums",
        "name": "AcidLab Miami",
        "author": "Varios / ABDSynths",
        "description": "23 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_prophecy": {
        "folder": "Korg Prophecy",
        "bank": "Korg_Prophecy_Drums.abdbank",
        "id": "korg_prophecy_drums",
        "name": "Korg Prophecy",
        "author": "Korg / ABDSynths",
        "description": "23 sonidos de percussion a 44,1 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "technics_u90": {
        "folder": "Technics U90",
        "bank": "Technics_U90_Drums.abdbank",
        "id": "technics_u90_drums",
        "name": "Technics U90",
        "author": "Technics / ABDSynths",
        "description": "23 sonidos de percussion a 44,1 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "emu_proteus3": {
        "folder": "EMU Proteus3",
        "bank": "EMU_Proteus3_Drums.abdbank",
        "id": "emu_proteus3_drums",
        "name": "EMU Proteus3",
        "author": "Varios / ABDSynths",
        "description": "22 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "sakata_dpm48": {
        "folder": "Sakata DPM48",
        "bank": "Sakata_DPM48_Drums.abdbank",
        "id": "sakata_dpm48_drums",
        "name": "Sakata DPM48",
        "author": "Sakata / ABDSynths",
        "description": "22 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "wersi_prisma_dx5": {
        "folder": "Wersi Prisma-DX5",
        "bank": "Wersi_Prisma_DX5_Drums.abdbank",
        "id": "wersi_prisma_dx5_drums",
        "name": "Wersi Prisma DX5",
        "author": "Wersi / ABDSynths",
        "description": "22 sonidos de percussion a 22,05 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "electro_harmonix_spacedrum": {
        "folder": "Electro-Harmonix Spacedrum",
        "bank": "Electro_Harmonix_Spacedrum_Drums.abdbank",
        "id": "electro_harmonix_spacedrum_drums",
        "name": "Electro Harmonix Spacedrum",
        "author": "Electro / ABDSynths",
        "description": "21 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "forat_f_9000": {
        "folder": "Forat F-9000",
        "bank": "Forat_F_9000_Drums.abdbank",
        "id": "forat_f_9000_drums",
        "name": "Forat F 9000",
        "author": "Forat / ABDSynths",
        "description": "21 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_xd_5": {
        "folder": "Kawai XD-5",
        "bank": "Kawai_XD_5_Drums.abdbank",
        "id": "kawai_xd_5_drums",
        "name": "Kawai XD 5",
        "author": "Kawai / ABDSynths",
        "description": "21 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kurzweil_k2000": {
        "folder": "Kurzweil K2000",
        "bank": "Kurzweil_K2000_Drums.abdbank",
        "id": "kurzweil_k2000_drums",
        "name": "Kurzweil K2000",
        "author": "Kurzweil / ABDSynths",
        "description": "21 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "novation_nova": {
        "folder": "Novation Nova",
        "bank": "Novation_Nova_Drums.abdbank",
        "id": "novation_nova_drums",
        "name": "Novation Nova",
        "author": "Novation / ABDSynths",
        "description": "21 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_sy35": {
        "folder": "Yamaha SY35",
        "bank": "Yamaha_SY35_Drums.abdbank",
        "id": "yamaha_sy35_drums",
        "name": "Yamaha SY35",
        "author": "Yamaha / ABDSynths",
        "description": "21 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "austin_arb_6": {
        "folder": "Austin ARB-6",
        "bank": "Austin_ARB_6_Drums.abdbank",
        "id": "austin_arb_6_drums",
        "name": "Austin ARB 6",
        "author": "Austin / ABDSynths",
        "description": "20 sonidos de percussion a 48 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_mt_800": {
        "folder": "Casio MT-800",
        "bank": "Casio_MT_800_Drums.abdbank",
        "id": "casio_mt_800_drums",
        "name": "Casio MT 800",
        "author": "Casio / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_sk1": {
        "folder": "Casio SK1",
        "bank": "Casio_SK1_Drums.abdbank",
        "id": "casio_sk1_drums",
        "name": "Casio SK1",
        "author": "Casio / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit y 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kent_k_200": {
        "folder": "Kent K-200",
        "bank": "Kent_K_200_Drums.abdbank",
        "id": "kent_k_200_drums",
        "name": "Kent K 200",
        "author": "Kent / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_prowave": {
        "folder": "Korg ProWave",
        "bank": "Korg_ProWave_Drums.abdbank",
        "id": "korg_prowave_drums",
        "name": "Korg ProWave",
        "author": "Korg / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_t1": {
        "folder": "Korg T1",
        "bank": "Korg_T1_Drums.abdbank",
        "id": "korg_t1_drums",
        "name": "Korg T1",
        "author": "Korg / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_d_70_l_a": {
        "folder": "Roland D-70 L.A",
        "bank": "Roland_D_70_L_A_Drums.abdbank",
        "id": "roland_d_70_l_a_drums",
        "name": "Roland D 70 L.A",
        "author": "Roland / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "simmons_sds400": {
        "folder": "Simmons SDS400",
        "bank": "Simmons_SDS400_Drums.abdbank",
        "id": "simmons_sds400_drums",
        "name": "Simmons SDS400",
        "author": "Simmons / ABDSynths",
        "description": "20 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "bme_rattlesnake_parametric_percussion_system": {
        "folder": "BME Rattlesnake Parametric-Percussion-System",
        "bank": "BME_Rattlesnake_Parametric_Percussion_System_Drums.abdbank",
        "id": "bme_rattlesnake_parametric_percussion_system_drums",
        "name": "BME Rattlesnake Parametric Percussion System",
        "author": "Varios / ABDSynths",
        "description": "19 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_6": {
        "folder": "Yamaha DD-6",
        "bank": "Yamaha_DD_6_Drums.abdbank",
        "id": "yamaha_dd_6_drums",
        "name": "Yamaha DD 6",
        "author": "Yamaha / ABDSynths",
        "description": "19 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_pc_2": {
        "folder": "Boss PC-2",
        "bank": "Boss_PC_2_Drums.abdbank",
        "id": "boss_pc_2_drums",
        "name": "Boss PC 2",
        "author": "Boss / ABDSynths",
        "description": "18 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "coron_rds": {
        "folder": "Coron RDS",
        "bank": "Coron_RDS_Drums.abdbank",
        "id": "coron_rds_drums",
        "name": "Coron RDS",
        "author": "Coron / ABDSynths",
        "description": "18 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_k1": {
        "folder": "Kawai K1",
        "bank": "Kawai_K1_Drums.abdbank",
        "id": "kawai_k1_drums",
        "name": "Kawai K1",
        "author": "Kawai / ABDSynths",
        "description": "18 sonidos de percussion a 39,063 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kay_r8": {
        "folder": "Kay R8",
        "bank": "Kay_R8_Drums.abdbank",
        "id": "kay_r8_drums",
        "name": "Kay R8",
        "author": "Varios / ABDSynths",
        "description": "18 sonidos de percussion por subdirectorio a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "roland_d_110_l_a": {
        "folder": "Roland D-110 L.A",
        "bank": "Roland_D_110_L_A_Drums.abdbank",
        "id": "roland_d_110_l_a_drums",
        "name": "Roland D 110 L.A",
        "author": "Roland / ABDSynths",
        "description": "18 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_ps_2": {
        "folder": "Boss PS-2",
        "bank": "Boss_PS_2_Drums.abdbank",
        "id": "boss_ps_2_drums",
        "name": "Boss PS 2",
        "author": "Boss / ABDSynths",
        "description": "17 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_mt_100": {
        "folder": "Casio MT-100",
        "bank": "Casio_MT_100_Drums.abdbank",
        "id": "casio_mt_100_drums",
        "name": "Casio MT 100",
        "author": "Casio / ABDSynths",
        "description": "17 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "emu_proteus1": {
        "folder": "EMU Proteus1",
        "bank": "EMU_Proteus1_Drums.abdbank",
        "id": "emu_proteus1_drums",
        "name": "EMU Proteus1",
        "author": "Varios / ABDSynths",
        "description": "17 sonidos de percussion a 22,05 kHz y 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "moog_voyager": {
        "folder": "Moog Voyager",
        "bank": "Moog_Voyager_Drums.abdbank",
        "id": "moog_voyager_drums",
        "name": "Moog Voyager",
        "author": "Moog / ABDSynths",
        "description": "17 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "univox_microrhytmer12": {
        "folder": "Univox MicroRhytmer12",
        "bank": "Univox_MicroRhytmer12_Drums.abdbank",
        "id": "univox_microrhytmer12_drums",
        "name": "Univox MicroRhytmer12",
        "author": "Univox / ABDSynths",
        "description": "17 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acetone_rhythm_ace": {
        "folder": "Acetone Rhythm-Ace",
        "bank": "Acetone_Rhythm_Ace_Drums.abdbank",
        "id": "acetone_rhythm_ace_drums",
        "name": "Acetone Rhythm Ace",
        "author": "Acetone / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "crb_rhythmboy_480": {
        "folder": "CRB RhythmBoy-480",
        "bank": "CRB_RhythmBoy_480_Drums.abdbank",
        "id": "crb_rhythmboy_480_drums",
        "name": "CRB RhythmBoy 480",
        "author": "Varios / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_kr_33": {
        "folder": "Korg KR-33",
        "bank": "Korg_KR_33_Drums.abdbank",
        "id": "korg_kr_33_drums",
        "name": "Korg KR 33",
        "author": "Korg / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_kr_mini": {
        "folder": "Korg KR-Mini",
        "bank": "Korg_KR_Mini_Drums.abdbank",
        "id": "korg_kr_mini_drums",
        "name": "Korg KR Mini",
        "author": "Korg / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_mp7": {
        "folder": "Korg MP7",
        "bank": "Korg_MP7_Drums.abdbank",
        "id": "korg_mp7_drums",
        "name": "Korg MP7",
        "author": "Korg / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "nasta_hit_stix2": {
        "folder": "Nasta Hit-Stix2",
        "bank": "Nasta_Hit_Stix2_Drums.abdbank",
        "id": "nasta_hit_stix2_drums",
        "name": "Nasta Hit Stix2",
        "author": "Varios / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "technics_pcm_dp50": {
        "folder": "Technics PCM DP50",
        "bank": "Technics_PCM_DP50_Drums.abdbank",
        "id": "technics_pcm_dp50_drums",
        "name": "Technics PCM DP50",
        "author": "Technics / ABDSynths",
        "description": "16 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "teenage_engineering_po_12": {
        "folder": "Teenage-Engineering  PO-12",
        "bank": "Teenage_Engineering_PO_12_Drums.abdbank",
        "id": "teenage_engineering_po_12_drums",
        "name": "Teenage Engineering PO 12",
        "author": "Varios / ABDSynths",
        "description": "16 sonidos de percussion a 48 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_rx_21l": {
        "folder": "Yamaha RX-21L",
        "bank": "Yamaha_RX_21L_Drums.abdbank",
        "id": "yamaha_rx_21l_drums",
        "name": "Yamaha RX 21L",
        "author": "Yamaha / ABDSynths",
        "description": "16 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "amdek_pck_100": {
        "folder": "Amdek PCK-100",
        "bank": "Amdek_PCK_100_Drums.abdbank",
        "id": "amdek_pck_100_drums",
        "name": "Amdek PCK 100",
        "author": "Amdek / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "conn_min_o_matic": {
        "folder": "Conn Min-O-Matic",
        "bank": "Conn_Min_O_Matic_Drums.abdbank",
        "id": "conn_min_o_matic_drums",
        "name": "Conn Min O Matic",
        "author": "Conn / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "drb_hm_b_hmat_s": {
        "folder": "DrBöhm Böhmat-S",
        "bank": "DrB_hm_B_hmat_S_Drums.abdbank",
        "id": "drb_hm_b_hmat_s_drums",
        "name": "DrBöhm Böhmat S",
        "author": "DrBöhm / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "electro_harmonix_drm_15": {
        "folder": "Electro-Harmonix DRM-15",
        "bank": "Electro_Harmonix_DRM_15_Drums.abdbank",
        "id": "electro_harmonix_drm_15_drums",
        "name": "Electro Harmonix DRM 15",
        "author": "Electro / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_pss_50": {
        "folder": "Korg PSS-50",
        "bank": "Korg_PSS_50_Drums.abdbank",
        "id": "korg_pss_50_drums",
        "name": "Korg PSS 50",
        "author": "Korg / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "tama_ts_500": {
        "folder": "Tama TS-500",
        "bank": "Tama_TS_500_Drums.abdbank",
        "id": "tama_ts_500_drums",
        "name": "Tama TS 500",
        "author": "Tama / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_tg_55": {
        "folder": "Yamaha TG-55",
        "bank": "Yamaha_TG_55_Drums.abdbank",
        "id": "yamaha_tg_55_drums",
        "name": "Yamaha TG 55",
        "author": "Yamaha / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_tx16w_typhoon_os": {
        "folder": "Yamaha TX16W Typhoon-OS",
        "bank": "Yamaha_TX16W_Typhoon_OS_Drums.abdbank",
        "id": "yamaha_tx16w_typhoon_os_drums",
        "name": "Yamaha TX16W Typhoon OS",
        "author": "Yamaha / ABDSynths",
        "description": "15 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "arp_axxe": {
        "folder": "ARP Axxe",
        "bank": "ARP_Axxe_Drums.abdbank",
        "id": "arp_axxe_drums",
        "name": "ARP Axxe",
        "author": "ARP / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acetone_rhythm_ace_fr_7l": {
        "folder": "Acetone Rhythm-Ace-FR-7L",
        "bank": "Acetone_Rhythm_Ace_FR_7L_Drums.abdbank",
        "id": "acetone_rhythm_ace_fr_7l_drums",
        "name": "Acetone Rhythm Ace FR 7L",
        "author": "Acetone / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_hc_2": {
        "folder": "Boss HC-2",
        "bank": "Boss_HC_2_Drums.abdbank",
        "id": "boss_hc_2_drums",
        "name": "Boss HC 2",
        "author": "Boss / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "electronica_rhythm": {
        "folder": "Electronica Rhythm",
        "bank": "Electronica_Rhythm_Drums.abdbank",
        "id": "electronica_rhythm_drums",
        "name": "Electronica Rhythm",
        "author": "Varios / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "fricke_mfb_712": {
        "folder": "Fricke MFB 712",
        "bank": "Fricke_MFB_712_Drums.abdbank",
        "id": "fricke_mfb_712_drums",
        "name": "Fricke MFB 712",
        "author": "Fricke / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "hohner_rhythm_80k": {
        "folder": "Hohner Rhythm-80K",
        "bank": "Hohner_Rhythm_80K_Drums.abdbank",
        "id": "hohner_rhythm_80k_drums",
        "name": "Hohner Rhythm 80K",
        "author": "Hohner / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_sx_240": {
        "folder": "Kawai SX-240",
        "bank": "Kawai_SX_240_Drums.abdbank",
        "id": "kawai_sx_240_drums",
        "name": "Kawai SX 240",
        "author": "Kawai / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_tr33": {
        "folder": "Roland TR33",
        "bank": "Roland_TR33_Drums.abdbank",
        "id": "roland_tr33_drums",
        "name": "Roland TR33",
        "author": "Roland / ABDSynths",
        "description": "14 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "srb_600": {
        "folder": "SRB 600",
        "bank": "SRB_600_Drums.abdbank",
        "id": "srb_600_drums",
        "name": "SRB 600",
        "author": "Varios / ABDSynths",
        "description": "14 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "alesis_andromeda_a6": {
        "folder": "Alesis Andromeda-A6",
        "bank": "Alesis_Andromeda_A6_Drums.abdbank",
        "id": "alesis_andromeda_a6_drums",
        "name": "Alesis Andromeda A6",
        "author": "Alesis / ABDSynths",
        "description": "13 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "keytek_mdp_40": {
        "folder": "Keytek MDP-40",
        "bank": "Keytek_MDP_40_Drums.abdbank",
        "id": "keytek_mdp_40_drums",
        "name": "Keytek MDP 40",
        "author": "Keytek / ABDSynths",
        "description": "13 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kurzweil_electrodrum_prototype": {
        "folder": "Kurzweil ElectroDrum Prototype",
        "bank": "Kurzweil_ElectroDrum_Prototype_Drums.abdbank",
        "id": "kurzweil_electrodrum_prototype_drums",
        "name": "Kurzweil ElectroDrum Prototype",
        "author": "Kurzweil / ABDSynths",
        "description": "13 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_cz_230s": {
        "folder": "Casio CZ-230S",
        "bank": "Casio_CZ_230S_Drums.abdbank",
        "id": "casio_cz_230s_drums",
        "name": "Casio CZ 230S",
        "author": "Casio / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_pt_30": {
        "folder": "Casio PT-30",
        "bank": "Casio_PT_30_Drums.abdbank",
        "id": "casio_pt_30_drums",
        "name": "Casio PT 30",
        "author": "Casio / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_pt_82": {
        "folder": "Casio PT-82",
        "bank": "Casio_PT_82_Drums.abdbank",
        "id": "casio_pt_82_drums",
        "name": "Casio PT 82",
        "author": "Casio / ABDSynths",
        "description": "12 sonidos de percussion a 32 kHz y 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "drb_hm_s_78": {
        "folder": "DrBöhm S-78",
        "bank": "DrB_hm_S_78_Drums.abdbank",
        "id": "drb_hm_s_78_drums",
        "name": "DrBöhm S 78",
        "author": "DrBöhm / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "eko_musicbox_12": {
        "folder": "EKO MusicBox-12",
        "bank": "EKO_MusicBox_12_Drums.abdbank",
        "id": "eko_musicbox_12_drums",
        "name": "EKO MusicBox 12",
        "author": "EKO / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "hing_hon_ek001": {
        "folder": "Hing-Hon EK001",
        "bank": "Hing_Hon_EK001_Drums.abdbank",
        "id": "hing_hon_ek001_drums",
        "name": "Hing Hon EK001",
        "author": "Hing / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_krz": {
        "folder": "Korg KRZ",
        "bank": "Korg_KRZ_Drums.abdbank",
        "id": "korg_krz_drums",
        "name": "Korg KRZ",
        "author": "Korg / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "lei_dr_8": {
        "folder": "Lei Dr-8",
        "bank": "Lei_Dr_8_Drums.abdbank",
        "id": "lei_dr_8_drums",
        "name": "Lei Dr 8",
        "author": "Varios / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mxr_185": {
        "folder": "MXR 185",
        "bank": "MXR_185_Drums.abdbank",
        "id": "mxr_185_drums",
        "name": "MXR 185",
        "author": "MXR / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "rhodes_polaris": {
        "folder": "Rhodes Polaris",
        "bank": "Rhodes_Polaris_Drums.abdbank",
        "id": "rhodes_polaris_drums",
        "name": "Rhodes Polaris",
        "author": "Rhodes / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_dd_5": {
        "folder": "Yamaha DD-5",
        "bank": "Yamaha_DD_5_Drums.abdbank",
        "id": "yamaha_dd_5_drums",
        "name": "Yamaha DD 5",
        "author": "Yamaha / ABDSynths",
        "description": "12 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_220a": {
        "folder": "Boss DR-220A",
        "bank": "Boss_DR_220A_Drums.abdbank",
        "id": "boss_dr_220a_drums",
        "name": "Boss DR 220A",
        "author": "Boss / ABDSynths",
        "description": "11 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_220e": {
        "folder": "Boss DR-220E",
        "bank": "Boss_DR_220E_Drums.abdbank",
        "id": "boss_dr_220e_drums",
        "name": "Boss DR 220E",
        "author": "Boss / ABDSynths",
        "description": "11 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "jomox_mbase01": {
        "folder": "Jomox Mbase01",
        "bank": "Jomox_Mbase01_Drums.abdbank",
        "id": "jomox_mbase01_drums",
        "name": "Jomox Mbase01",
        "author": "Jomox / ABDSynths",
        "description": "11 sonidos de percussion a 48 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kawai_acr20": {
        "folder": "Kawai ACR20",
        "bank": "Kawai_ACR20_Drums.abdbank",
        "id": "kawai_acr20_drums",
        "name": "Kawai ACR20",
        "author": "Kawai / ABDSynths",
        "description": "11 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "sonor_mini_mammut_module": {
        "folder": "Sonor Mini-Mammut-Module",
        "bank": "Sonor_Mini_Mammut_Module_Drums.abdbank",
        "id": "sonor_mini_mammut_module_drums",
        "name": "Sonor Mini Mammut Module",
        "author": "Sonor / ABDSynths",
        "description": "11 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ps_55": {
        "folder": "Yamaha PS-55",
        "bank": "Yamaha_PS_55_Drums.abdbank",
        "id": "yamaha_ps_55_drums",
        "name": "Yamaha PS 55",
        "author": "Yamaha / ABDSynths",
        "description": "11 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "ajk_percussion_synth": {
        "folder": "AJK Percussion-Synth",
        "bank": "AJK_Percussion_Synth_Drums.abdbank",
        "id": "ajk_percussion_synth_drums",
        "name": "AJK Percussion Synth",
        "author": "AJK / ABDSynths",
        "description": "10 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acetone_rhythm_ace_fr6": {
        "folder": "Acetone Rhythm-Ace-FR6",
        "bank": "Acetone_Rhythm_Ace_FR6_Drums.abdbank",
        "id": "acetone_rhythm_ace_fr6_drums",
        "name": "Acetone Rhythm Ace FR6",
        "author": "Acetone / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acetone_rhythm_king": {
        "folder": "Acetone Rhythm-King",
        "bank": "Acetone_Rhythm_King_Drums.abdbank",
        "id": "acetone_rhythm_king_drums",
        "name": "Acetone Rhythm King",
        "author": "Acetone / ABDSynths",
        "description": "10 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_ct_310": {
        "folder": "Casio CT-310",
        "bank": "Casio_CT_310_Drums.abdbank",
        "id": "casio_ct_310_drums",
        "name": "Casio CT 310",
        "author": "Casio / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "denon_crb_90": {
        "folder": "Denon CRB-90",
        "bank": "Denon_CRB_90_Drums.abdbank",
        "id": "denon_crb_90_drums",
        "name": "Denon CRB 90",
        "author": "Denon / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "fricke_mfb_301": {
        "folder": "Fricke MFB 301",
        "bank": "Fricke_MFB_301_Drums.abdbank",
        "id": "fricke_mfb_301_drums",
        "name": "Fricke MFB 301",
        "author": "Fricke / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "fricke_mfb_512": {
        "folder": "Fricke MFB 512",
        "bank": "Fricke_MFB_512_Drums.abdbank",
        "id": "fricke_mfb_512_drums",
        "name": "Fricke MFB 512",
        "author": "Fricke / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "keio_checkmate": {
        "folder": "Keio Checkmate",
        "bank": "Keio_Checkmate_Drums.abdbank",
        "id": "keio_checkmate_drums",
        "name": "Keio Checkmate",
        "author": "Keio / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "nintendo_game_boy_advance_sp": {
        "folder": "Nintendo Game-Boy-Advance-SP",
        "bank": "Nintendo_Game_Boy_Advance_SP_Drums.abdbank",
        "id": "nintendo_game_boy_advance_sp_drums",
        "name": "Nintendo Game Boy Advance SP",
        "author": "Varios / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_electronic_drum_pad_edp1": {
        "folder": "Roland Electronic-Drum-Pad-EDP1",
        "bank": "Roland_Electronic_Drum_Pad_EDP1_Drums.abdbank",
        "id": "roland_electronic_drum_pad_edp1_drums",
        "name": "Roland Electronic Drum Pad EDP1",
        "author": "Roland / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "siel_mdp_40": {
        "folder": "Siel MDP-40",
        "bank": "Siel_MDP_40_Drums.abdbank",
        "id": "siel_mdp_40_drums",
        "name": "Siel MDP 40",
        "author": "Siel / ABDSynths",
        "description": "10 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_cs_5": {
        "folder": "Yamaha CS-5",
        "bank": "Yamaha_CS_5_Drums.abdbank",
        "id": "yamaha_cs_5_drums",
        "name": "Yamaha CS 5",
        "author": "Yamaha / ABDSynths",
        "description": "10 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_ct_403": {
        "folder": "Casio CT-403",
        "bank": "Casio_CT_403_Drums.abdbank",
        "id": "casio_ct_403_drums",
        "name": "Casio CT 403",
        "author": "Casio / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mti_ao_1": {
        "folder": "MTI AO-1",
        "bank": "MTI_AO_1_Drums.abdbank",
        "id": "mti_ao_1_drums",
        "name": "MTI AO 1",
        "author": "Varios / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "monacor_rhythmical_choice": {
        "folder": "Monacor Rhythmical-Choice",
        "bank": "Monacor_Rhythmical_Choice_Drums.abdbank",
        "id": "monacor_rhythmical_choice_drums",
        "name": "Monacor Rhythmical Choice",
        "author": "Monacor / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_mc_202": {
        "folder": "Roland MC-202",
        "bank": "Roland_MC_202_Drums.abdbank",
        "id": "roland_mc_202_drums",
        "name": "Roland MC 202",
        "author": "Roland / ABDSynths",
        "description": "9 sonidos de percussion a 22,05 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "vermona_er_9": {
        "folder": "Vermona ER-9",
        "bank": "Vermona_ER_9_Drums.abdbank",
        "id": "vermona_er_9_drums",
        "name": "Vermona ER 9",
        "author": "Vermona / ABDSynths",
        "description": "9 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "wurlitzer_swinging_rhythm": {
        "folder": "Wurlitzer Swinging-Rhythm",
        "bank": "Wurlitzer_Swinging_Rhythm_Drums.abdbank",
        "id": "wurlitzer_swinging_rhythm_drums",
        "name": "Wurlitzer Swinging Rhythm",
        "author": "Wurlitzer / ABDSynths",
        "description": "9 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_cs_40m": {
        "folder": "Yamaha CS-40M",
        "bank": "Yamaha_CS_40M_Drums.abdbank",
        "id": "yamaha_cs_40m_drums",
        "name": "Yamaha CS 40M",
        "author": "Yamaha / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_el_605_electone_c_605p": {
        "folder": "Yamaha EL-605 Electone C-605P",
        "bank": "Yamaha_EL_605_Electone_C_605P_Drums.abdbank",
        "id": "yamaha_el_605_electone_c_605p_drums",
        "name": "Yamaha EL 605 Electone C 605P",
        "author": "Yamaha / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ps_1": {
        "folder": "Yamaha PS-1",
        "bank": "Yamaha_PS_1_Drums.abdbank",
        "id": "yamaha_ps_1_drums",
        "name": "Yamaha PS 1",
        "author": "Yamaha / ABDSynths",
        "description": "9 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "aria_diamond": {
        "folder": "Aria Diamond",
        "bank": "Aria_Diamond_Drums.abdbank",
        "id": "aria_diamond_drums",
        "name": "Aria Diamond",
        "author": "Aria / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_pt_1": {
        "folder": "Casio PT-1",
        "bank": "Casio_PT_1_Drums.abdbank",
        "id": "casio_pt_1_drums",
        "name": "Casio PT 1",
        "author": "Casio / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_pt_68": {
        "folder": "Casio PT-68",
        "bank": "Casio_PT_68_Drums.abdbank",
        "id": "casio_pt_68_drums",
        "name": "Casio PT 68",
        "author": "Casio / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_sk5": {
        "folder": "Casio SK5",
        "bank": "Casio_SK5_Drums.abdbank",
        "id": "casio_sk5_drums",
        "name": "Casio SK5",
        "author": "Casio / ABDSynths",
        "description": "8 sonidos de percussion a 48 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "coron_drum_synce_ds_7": {
        "folder": "Coron Drum-Synce DS-7",
        "bank": "Coron_Drum_Synce_DS_7_Drums.abdbank",
        "id": "coron_drum_synce_ds_7_drums",
        "name": "Coron Drum Synce DS 7",
        "author": "Coron / ABDSynths",
        "description": "8 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "eko_ritmo20": {
        "folder": "EKO Ritmo20",
        "bank": "EKO_Ritmo20_Drums.abdbank",
        "id": "eko_ritmo20_drums",
        "name": "EKO Ritmo20",
        "author": "EKO / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "estradin_pulsar": {
        "folder": "Estradin Pulsar",
        "bank": "Estradin_Pulsar_Drums.abdbank",
        "id": "estradin_pulsar_drums",
        "name": "Estradin Pulsar",
        "author": "Estradin / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "farfisa_rhythm10": {
        "folder": "Farfisa Rhythm10",
        "bank": "Farfisa_Rhythm10_Drums.abdbank",
        "id": "farfisa_rhythm10_drums",
        "name": "Farfisa Rhythm10",
        "author": "Farfisa / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "gem_drum15": {
        "folder": "GEM Drum15",
        "bank": "GEM_Drum15_Drums.abdbank",
        "id": "gem_drum15_drums",
        "name": "GEM Drum15",
        "author": "GEM / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "maestro_g2": {
        "folder": "Maestro G2",
        "bank": "Maestro_G2_Drums.abdbank",
        "id": "maestro_g2_drums",
        "name": "Maestro G2",
        "author": "Maestro / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz y 96 kHz / 16 bit y 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_arr": {
        "folder": "Roland ARR",
        "bank": "Roland_ARR_Drums.abdbank",
        "id": "roland_arr_drums",
        "name": "Roland ARR",
        "author": "Roland / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "sequential_circuits_tom": {
        "folder": "Sequential Circuits Tom",
        "bank": "Sequential_Circuits_Tom_Drums.abdbank",
        "id": "sequential_circuits_tom_drums",
        "name": "Sequential Circuits Tom",
        "author": "Sequential / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "serge_modular": {
        "folder": "Serge Modular",
        "bank": "Serge_Modular_Drums.abdbank",
        "id": "serge_modular_drums",
        "name": "Serge Modular",
        "author": "Serge / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "simmons_sds200": {
        "folder": "Simmons SDS200",
        "bank": "Simmons_SDS200_Drums.abdbank",
        "id": "simmons_sds200_drums",
        "name": "Simmons SDS200",
        "author": "Simmons / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "sound_auto_drummer": {
        "folder": "Sound Auto-Drummer",
        "bank": "Sound_Auto_Drummer_Drums.abdbank",
        "id": "sound_auto_drummer_drums",
        "name": "Sound Auto Drummer",
        "author": "Sound / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "video_tech_rythmic10": {
        "folder": "Video-Tech Rythmic10",
        "bank": "Video_Tech_Rythmic10_Drums.abdbank",
        "id": "video_tech_rythmic10_drums",
        "name": "Video Tech Rythmic10",
        "author": "Video / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_cs15d": {
        "folder": "Yamaha CS15D",
        "bank": "Yamaha_CS15D_Drums.abdbank",
        "id": "yamaha_cs15d_drums",
        "name": "Yamaha CS15D",
        "author": "Yamaha / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_psr_6300": {
        "folder": "Yamaha PSR-6300",
        "bank": "Yamaha_PSR_6300_Drums.abdbank",
        "id": "yamaha_psr_6300_drums",
        "name": "Yamaha PSR 6300",
        "author": "Yamaha / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_shs200": {
        "folder": "Yamaha SHS200",
        "bank": "Yamaha_SHS200_Drums.abdbank",
        "id": "yamaha_shs200_drums",
        "name": "Yamaha SHS200",
        "author": "Yamaha / ABDSynths",
        "description": "8 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "acetone_rhythm_master": {
        "folder": "Acetone Rhythm-Master",
        "bank": "Acetone_Rhythm_Master_Drums.abdbank",
        "id": "acetone_rhythm_master_drums",
        "name": "Acetone Rhythm Master",
        "author": "Acetone / ABDSynths",
        "description": "7 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "antonelli_2377": {
        "folder": "Antonelli 2377",
        "bank": "Antonelli_2377_Drums.abdbank",
        "id": "antonelli_2377_drums",
        "name": "Antonelli 2377",
        "author": "Antonelli / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_55": {
        "folder": "Boss DR-55",
        "bank": "Boss_DR_55_Drums.abdbank",
        "id": "boss_dr_55_drums",
        "name": "Boss DR 55",
        "author": "Boss / ABDSynths",
        "description": "7 sonidos de percussion a 22,05 kHz y 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "eko_ritmo_12": {
        "folder": "EKO Ritmo-12",
        "bank": "EKO_Ritmo_12_Drums.abdbank",
        "id": "eko_ritmo_12_drums",
        "name": "EKO Ritmo 12",
        "author": "EKO / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "farfisa_rhythm_maker_16": {
        "folder": "Farfisa Rhythm-Maker-16",
        "bank": "Farfisa_Rhythm_Maker_16_Drums.abdbank",
        "id": "farfisa_rhythm_maker_16_drums",
        "name": "Farfisa Rhythm Maker 16",
        "author": "Farfisa / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "luxor_passat": {
        "folder": "Luxor Passat",
        "bank": "Luxor_Passat_Drums.abdbank",
        "id": "luxor_passat_drums",
        "name": "Luxor Passat",
        "author": "Luxor / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "mattel_electronics_synsonics_drm": {
        "folder": "Mattel Electronics Synsonics DRM",
        "bank": "Mattel_Electronics_Synsonics_DRM_Drums.abdbank",
        "id": "mattel_electronics_synsonics_drm_drums",
        "name": "Mattel Electronics Synsonics DRM",
        "author": "Mattel / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "roland_rhythmplus_pb_300": {
        "folder": "Roland RhythmPlus PB-300",
        "bank": "Roland_RhythmPlus_PB_300_Drums.abdbank",
        "id": "roland_rhythmplus_pb_300_drums",
        "name": "Roland RhythmPlus PB 300",
        "author": "Roland / ABDSynths",
        "description": "7 sonidos de percussion a 48 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "seeburg_rhythm_prince": {
        "folder": "Seeburg Rhythm Prince",
        "bank": "Seeburg_Rhythm_Prince_Drums.abdbank",
        "id": "seeburg_rhythm_prince_drums",
        "name": "Seeburg Rhythm Prince",
        "author": "Seeburg / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "sony_drp_1": {
        "folder": "Sony DRP-1",
        "bank": "Sony_DRP_1_Drums.abdbank",
        "id": "sony_drp_1_drums",
        "name": "Sony DRP 1",
        "author": "Sony / ABDSynths",
        "description": "7 sonidos de percussion a 96 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "soundmaster_sr88": {
        "folder": "SoundMaster SR88",
        "bank": "SoundMaster_SR88_Drums.abdbank",
        "id": "soundmaster_sr88_drums",
        "name": "SoundMaster SR88",
        "author": "SoundMaster / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "soundmaster_stix_st_305": {
        "folder": "SoundMaster Stix ST-305",
        "bank": "SoundMaster_Stix_ST_305_Drums.abdbank",
        "id": "soundmaster_stix_st_305_drums",
        "name": "SoundMaster Stix ST 305",
        "author": "SoundMaster / ABDSynths",
        "description": "7 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_pad_drp_i": {
        "folder": "Boss DR-Pad DRP-I",
        "bank": "Boss_DR_Pad_DRP_I_Drums.abdbank",
        "id": "boss_dr_pad_drp_i_drums",
        "name": "Boss DR Pad DRP I",
        "author": "Boss / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_pad_drp_ii": {
        "folder": "Boss DR-Pad DRP-II",
        "bank": "Boss_DR_Pad_DRP_II_Drums.abdbank",
        "id": "boss_dr_pad_drp_ii_drums",
        "name": "Boss DR Pad DRP II",
        "author": "Boss / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "boss_dr_pad_drp_iii": {
        "folder": "Boss DR-Pad DRP-III",
        "bank": "Boss_DR_Pad_DRP_III_Drums.abdbank",
        "id": "boss_dr_pad_drp_iii_drums",
        "name": "Boss DR Pad DRP III",
        "author": "Boss / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_rapman_ii": {
        "folder": "Casio Rapman-II",
        "bank": "Casio_Rapman_II_Drums.abdbank",
        "id": "casio_rapman_ii_drums",
        "name": "Casio Rapman II",
        "author": "Casio / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_sk_1": {
        "folder": "Casio SK-1",
        "bank": "Casio_SK_1_Drums.abdbank",
        "id": "casio_sk_1_drums",
        "name": "Casio SK 1",
        "author": "Casio / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_vl_tone": {
        "folder": "Casio VL-Tone",
        "bank": "Casio_VL_Tone_Drums.abdbank",
        "id": "casio_vl_tone_drums",
        "name": "Casio VL Tone",
        "author": "Casio / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "doepfer_ms_404": {
        "folder": "Doepfer MS-404",
        "bank": "Doepfer_MS_404_Drums.abdbank",
        "id": "doepfer_ms_404_drums",
        "name": "Doepfer MS 404",
        "author": "Doepfer / ABDSynths",
        "description": "6 sonidos de percussion a 48 kHz / 24 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "korg_poly_800": {
        "folder": "Korg Poly-800",
        "bank": "Korg_Poly_800_Drums.abdbank",
        "id": "korg_poly_800_drums",
        "name": "Korg Poly 800",
        "author": "Korg / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "melosonic_350": {
        "folder": "Melosonic 350",
        "bank": "Melosonic_350_Drums.abdbank",
        "id": "melosonic_350_drums",
        "name": "Melosonic 350",
        "author": "Melosonic / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "panasonic_rd_9844": {
        "folder": "Panasonic RD-9844",
        "bank": "Panasonic_RD_9844_Drums.abdbank",
        "id": "panasonic_rd_9844_drums",
        "name": "Panasonic RD 9844",
        "author": "Panasonic / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "seeburg_select_a_rhythm": {
        "folder": "Seeburg Select-A-Rhythm",
        "bank": "Seeburg_Select_A_Rhythm_Drums.abdbank",
        "id": "seeburg_select_a_rhythm_drums",
        "name": "Seeburg Select A Rhythm",
        "author": "Seeburg / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "watford_electronics_rhythm_generator": {
        "folder": "Watford-Electronics Rhythm-Generator",
        "bank": "Watford_Electronics_Rhythm_Generator_Drums.abdbank",
        "id": "watford_electronics_rhythm_generator_drums",
        "name": "Watford Electronics Rhythm Generator",
        "author": "Watford / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ps_3": {
        "folder": "Yamaha PS-3",
        "bank": "Yamaha_PS_3_Drums.abdbank",
        "id": "yamaha_ps_3_drums",
        "name": "Yamaha PS 3",
        "author": "Yamaha / ABDSynths",
        "description": "6 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "emu_modular": {
        "folder": "EMU Modular",
        "bank": "EMU_Modular_Drums.abdbank",
        "id": "emu_modular_drums",
        "name": "EMU Modular",
        "author": "Varios / ABDSynths",
        "description": "5 sonidos de percussion a 44,1 kHz / 16 bit estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_pss_140": {
        "folder": "Yamaha PSS-140",
        "bank": "Yamaha_PSS_140_Drums.abdbank",
        "id": "yamaha_pss_140_drums",
        "name": "Yamaha PSS 140",
        "author": "Yamaha / ABDSynths",
        "description": "5 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_vss_100": {
        "folder": "Yamaha VSS-100",
        "bank": "Yamaha_VSS_100_Drums.abdbank",
        "id": "yamaha_vss_100_drums",
        "name": "Yamaha VSS 100",
        "author": "Yamaha / ABDSynths",
        "description": "5 sonidos de percussion a 44,1 kHz / 24 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "4_in_the_floor_percussion_combo": {
        "folder": "4-In-The-Floor Percussion-Combo",
        "bank": "4_In_The_Floor_Percussion_Combo_Drums.abdbank",
        "id": "4_in_the_floor_percussion_combo_drums",
        "name": "4 In The Floor Percussion Combo",
        "author": "Varios / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "bontempi_hf222": {
        "folder": "Bontempi HF222",
        "bank": "Bontempi_HF222_Drums.abdbank",
        "id": "bontempi_hf222_drums",
        "name": "Bontempi HF222",
        "author": "Bontempi / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_vl_1": {
        "folder": "Casio VL-1",
        "bank": "Casio_VL_1_Drums.abdbank",
        "id": "casio_vl_1_drums",
        "name": "Casio VL 1",
        "author": "Casio / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "casio_vl1": {
        "folder": "Casio VL1",
        "bank": "Casio_VL1_Drums.abdbank",
        "id": "casio_vl1_drums",
        "name": "Casio VL1",
        "author": "Casio / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "chaser_pr_80": {
        "folder": "Chaser PR-80",
        "bank": "Chaser_PR_80_Drums.abdbank",
        "id": "chaser_pr_80_drums",
        "name": "Chaser PR 80",
        "author": "Chaser / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "digitech_rp200": {
        "folder": "DigiTech RP200",
        "bank": "DigiTech_RP200_Drums.abdbank",
        "id": "digitech_rp200_drums",
        "name": "DigiTech RP200",
        "author": "DigiTech / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "kinsman_rhythm_prince": {
        "folder": "Kinsman Rhythm-Prince",
        "bank": "Kinsman_Rhythm_Prince_Drums.abdbank",
        "id": "kinsman_rhythm_prince_drums",
        "name": "Kinsman Rhythm Prince",
        "author": "Kinsman / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "maestro_rhythm_jester": {
        "folder": "Maestro Rhythm-Jester",
        "bank": "Maestro_Rhythm_Jester_Drums.abdbank",
        "id": "maestro_rhythm_jester_drums",
        "name": "Maestro Rhythm Jester",
        "author": "Maestro / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_ps_2": {
        "folder": "Yamaha PS-2",
        "bank": "Yamaha_PS_2_Drums.abdbank",
        "id": "yamaha_ps_2_drums",
        "name": "Yamaha PS 2",
        "author": "Yamaha / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono y estereo; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_psr_16": {
        "folder": "Yamaha PSR-16",
        "bank": "Yamaha_PSR_16_Drums.abdbank",
        "id": "yamaha_psr_16_drums",
        "name": "Yamaha PSR 16",
        "author": "Yamaha / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "yamaha_pss_130": {
        "folder": "Yamaha PSS-130",
        "bank": "Yamaha_PSS_130_Drums.abdbank",
        "id": "yamaha_pss_130_drums",
        "name": "Yamaha PSS 130",
        "author": "Yamaha / ABDSynths",
        "description": "4 sonidos de percussion a 44,1 kHz / 16 bit mono; frecuencias originales conservadas.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM."],
    },
    "zoom_rt123": {
        "folder": "Zoom RT-123",
        "bank": "Zoom_RT123_Drums.abdbank",
        "id": "zoom_rt123_drums",
        "name": "Zoom RT-123",
        "author": "Zoom / ABDSynths",
        "description": "38 sonidos de percussion a 48 kHz / 24 bit estereo; cabecera WAVE_FORMAT_EXTENSIBLE PCM normalizada a PCM.",
        "mode": "gm_standard",
        "sources": ["Nombres descriptivos; mapa GM. Solo se normaliza la cabecera fmt."],
    },
    "korg_ms10": {
        "folder": "Korg MS-10",
        "bank": "Korg_MS10_Drums.abdbank",
        "id": "korg_ms10_drums",
        "name": "Korg MS-10",
        "author": "Korg / ABDSynths",
        "description": "10 sonidos de percussion a 44,1 kHz / 16 bit mono; una muestra etiquetada erroneamente como float32 corregida a PCM16.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM. Solo se corrige la etiqueta fmt."],
    },
    "casio_ca100": {
        "folder": "Casio CA-100",
        "bank": "Casio_CA100_Drums.abdbank",
        "id": "casio_ca100_drums",
        "name": "Casio CA-100",
        "author": "Casio / ABDSynths",
        "description": "48 sonidos del CA-100 a 44,1 kHz / 24 bit mono, organizados en variantes limpias y sucias; banco de sonidos mas que de percusion.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo por subdirectorio; mapa GM."],
    },
    "multimoog": {
        "folder": "MultiMoog",
        "bank": "MultiMoog_Drums.abdbank",
        "id": "multimoog_drums",
        "name": "MultiMoog",
        "author": "Moog / ABDSynths",
        "description": "55 sonidos de percussion del MultiMoog a 44,1 kHz / 16 bit; se excluye una muestra PCM8 que el motor no puede cargar.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM. Violent Snare.aiff excluida por ser PCM8."],
        "exclude": ["Violent Snare.aiff"],
    },
    "tama_ts305": {
        "folder": "Tama TS-305",
        "bank": "Tama_TS305_Drums.abdbank",
        "id": "tama_ts305_drums",
        "name": "Tama TS-305",
        "author": "Tama / ABDSynths",
        "description": "17 sonidos de percussion del TS-305 a 44,1 kHz / 16 bit estereo; se excluyen 13 muestras ADPCM4 que el motor no puede cargar.",
        "mode": "gm_standard",
        "sources": ["Nombres de archivo; mapa GM. Muestras ADPCM4 excluidas."],
        "exclude": [
            "BassDrum_1.wav", "BassDrum_2.wav", "BassDrum_3.wav",
            "BassDrum_4.wav", "BassDrum_5.wav", "BassDrum_6.wav",
            "BassDrum_7.wav", "HiHat_1.wav", "Tom-1.wav", "Tom-2.wav",
            "Tom-5.wav", "Tom-6.wav", "Tom-7.wav",
        ],
    },
}

# ---------------------------------------------------------------------------
# Clasificación de nombres -> familia de percusión
# ---------------------------------------------------------------------------
FAMILY_PATTERNS = [
    ("hh_open", r"ophh|ohh|oht|\boh\b|hat[ _-]?o|hh[ _-]?op|hh[ _-]?o\b|open[ _-]?(hat|hh|hi)"),
    ("hh_pedal", r"pedal|pdl|hat[ _-]?p\b|(?<!o)phh"),
    ("hh_closed", r"cl[ _-]?hat|med[ _-]?hat|hihat|cht|cl[ _-]?hh|hat[ _-]?c|hat[ _-]?\d|clhh|chh|closed|hh[ _-]?cl|hh[ _-]?c\b"),
    ("cowbell", r"cow|cowbl|cowbell"),
    ("clap", r"clap|claps|hcp|clp|_cp\b"),
    ("rim", r"rim|\brs\b|sidestick"),
    ("snare", r"snare|snr|\bsd\b|sd\d*|sst|heavy[ _-]?s"),
    ("kick", r"kick|kik|\bbd\b|bd\d*|bassdrum|bass drum|bass|heavy[ _-]?k"),
    ("tom", r"tom|etom|\bht\b|\blt\b|\bmt\b|heavy[ _-]?t"),
    ("conga", r"conga|cga"),
    ("timbale", r"timbale|timb"),
    ("bongo", r"bongo"),
    ("agogo", r"agogo|ago[ _-]?go"),
    ("clave", r"clave|castan"),
    ("cabasa", r"cabasa"),
    ("tambourine", r"tamb|tamborine|\btam\b"),
    ("maracas", r"maracas"),
    ("shaker", r"shaker|chekere|shake"),
    ("guiro", r"guiro"),
    ("triangle", r"triangle"),
    ("cuica", r"cuica"),
    ("whistle", r"whistle"),
    ("vibra", r"vibra|vibraslp"),
    ("crash", r"crash|\bcrs\b|\bcrsh\b|cymbl|cymbal|\bcymb\b|\bcym\b|china|splash|mallet"),
    ("ride", r"ride|\brid\b"),
    ("perc", r"per|fmperc|fwperc|glass|edge|cup|metal|boing|knock|noise|noiz"),
]

GM_NOTES = {
    "kick": [36, 35], "snare": [38, 40], "clap": [39], "rim": [37],
    "cowbell": [56], "hh_closed": [42, 44], "hh_open": [46], "hh_pedal": [44],
    "tom": [41, 43, 45, 47, 48, 50], "conga": [60, 61, 62, 63, 64],
    "timbale": [65, 66], "bongo": [60, 61], "agogo": [67, 68],
    "clave": [75], "cabasa": [69], "tambourine": [54], "maracas": [70],
    "shaker": [82, 83], "guiro": [73, 74], "triangle": [80, 81],
    "cuica": [78, 79], "whistle": [71, 72], "vibra": [58],
    "crash": [49, 57, 52], "ride": [51, 59], "perc": [77, 76, 27, 28],
}

NATIVE_NOTES = {
    "roland_tr808": {
        "kick": [36, 35], "snare": [38, 40], "rim": [37], "clap": [39],
        "cowbell": [56], "hh_closed": [42, 44], "hh_open": [46],
        "tom": [41, 43, 45, 48], "conga": [43, 47, 50, 60, 61],
        "crash": [49], "ride": [51], "clave": [75], "shaker": [82, 83],
    },
    "roland_tr909_lofi": {
        "kick": [35, 36], "snare": [38, 40], "rim": [37], "clap": [39],
        "hh_closed": [42, 44], "hh_open": [46], "tom": [41, 43, 45, 47, 48, 50],
        "crash": [49], "ride": [51], "perc": [52, 53],
    },
    "roland_tr606": {
        "kick": [36, 35], "snare": [38, 40], "hh_closed": [42],
        "hh_open": [46], "hh_pedal": [44], "tom": [41, 43, 45, 47, 48, 50],
        "crash": [49], "ride": [51],
    },
    "roland_tr707": {
        "kick": [36, 35], "snare": [38, 40], "rim": [37], "clap": [39],
        "cowbell": [56], "hh_closed": [42], "hh_open": [46],
        "tom": [41, 43, 45, 47, 48, 50], "crash": [49], "ride": [51],
        "tambourine": [54],
    },
    "roland_tr505": {
        "kick": [36, 35], "snare": [38, 40], "rim": [37], "clap": [39],
        "cowbell": [56, 77, 76], "hh_closed": [42], "hh_open": [46],
        "tom": [41, 43, 45, 47, 48, 50], "crash": [49], "ride": [51],
        "conga": [60, 61, 62, 63, 64], "timbale": [65, 66],
    },
}

# Variantes: primero los huecos contiguos utilizables (24..35), luego el rango
# alto (84..127) y solo como ultimo recurso el extremo inferior (1..23).
# La nota 0 queda reservada como ultimisimo recurso (ver map_for).
SPARE_NOTES = list(range(24, 36)) + list(range(84, 128)) + list(range(1, 24))


def classify(name: str) -> str | None:
    low = name.lower()
    for fam, pat in FAMILY_PATTERNS:
        if re.search(pat, low):
            return fam
    return None


def clean_display(name: str) -> str:
    stem = Path(name).stem
    stem = re.sub(r"[_-]+", " ", stem)
    stem = re.sub(r"\s+", " ", stem).strip()
    return stem.title()


PRIORITY_TOKENS = {
    "kick": ("kick", "kik", "bd", "bass"), "snare": ("snare", "snr", "sd", "sst"),
    "clap": ("clap", "hcp", "clp"), "rim": ("rim",), "cowbell": ("cow",),
    "hh_closed": ("clhh", "chh", "cht", "cl hh", "cl hat", "hihat", "hat_c", "hat c", "hat ", "hh cl"),
    "hh_open": ("ophh", "ohh", "oh ", "oht", "hat_o", "hat o", "hh op", "open hat", "open hi"),
    "hh_pedal": ("pedal", "pdl", "hat p"), "tom": ("tom", "ht", "lt", "mt"),
    "conga": ("conga", "cga"), "timbale": ("timbale", "timb", "timbl"),
    "bongo": ("bongo",), "agogo": ("agogo", "ago go", "ago_go"),
    "clave": ("clave", "castan"), "cabasa": ("cabasa",),
    "tambourine": ("tamb", "tam"), "maracas": ("maracas",), "shaker": ("shaker", "chekere"),
    "guiro": ("guiro",), "triangle": ("triangle",), "cuica": ("cuica",),
    "whistle": ("whistle",), "vibra": ("vibra",),
    "crash": ("crash", "crs", "crsh", "cym", "china", "splash"),
    "ride": ("ride", "rid"),
}


def family_priority(name: str, fam: str | None) -> int:
    low = Path(name).name.lower()
    tokens = PRIORITY_TOKENS.get(fam or "", ())
    return 0 if any(low.startswith(t) for t in tokens) else 1


def wav_chunks(data: bytes):
    if len(data) < 12 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError("no es WAV RIFF")
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        yield cid, data[pos + 8:pos + 8 + min(size, len(data) - pos - 8)]
        pos += 8 + size + (size & 1)


def wav_info(data: bytes) -> dict:
    info = {"format": None, "channels": None, "sampleRate": None, "bits": None, "dataBytes": 0}
    for cid, body in wav_chunks(data):
        if cid == b"fmt " and len(body) >= 16:
            info["format"], info["channels"], info["sampleRate"], _br, _ba, info["bits"] = \
                struct.unpack_from("<HHIIHH", body, 0)
        elif cid == b"data":
            info["dataBytes"] = len(body)
    return info


def float32_to_pcm24(data: bytes) -> bytes:
    fmt = None
    pcm = None
    for cid, body in wav_chunks(data):
        if cid == b"fmt " and len(body) >= 16:
            fmt = struct.unpack_from("<HHIIHH", body, 0)
        elif cid == b"data":
            pcm = body
    if fmt is None or pcm is None:
        raise ValueError("WAV float sin fmt/data")
    audio_tag, channels, rate, _br, _ba, bits = fmt
    if audio_tag != 3 or bits != 32:
        raise ValueError("no es float32")
    n = len(pcm) // 4
    floats = struct.unpack("<" + "f" * n, pcm[:n * 4])
    out = bytearray()
    for v in floats:
        v = max(-1.0, min(1.0, v))
        val = int(round(v * 8388607.0))
        if val < 0:
            val += 1 << 24
        out += bytes((val & 0xFF, (val >> 8) & 0xFF, (val >> 16) & 0xFF))
    byte_rate = rate * channels * 3
    fmt_out = struct.pack("<HHIIHH", 1, channels, rate, byte_rate, channels * 3, 24)
    body = b"fmt " + struct.pack("<I", len(fmt_out)) + fmt_out
    body += b"data" + struct.pack("<I", len(out)) + bytes(out)
    return b"RIFF" + struct.pack("<I", len(body) + 4) + b"WAVE" + body


def pcm32_to_pcm24(data: bytes) -> bytes:
    fmt = None
    pcm = None
    for cid, body in wav_chunks(data):
        if cid == b"fmt " and len(body) >= 16:
            fmt = struct.unpack_from("<HHIIHH", body, 0)
        elif cid == b"data":
            pcm = body
    if fmt is None or pcm is None:
        raise ValueError("WAV PCM32 sin fmt/data")
    audio_tag, channels, rate, _br, _ba, bits = fmt
    if audio_tag != 1 or bits != 32:
        raise ValueError("no es PCM32 entero")
    n = len(pcm) // 4
    values = struct.unpack("<" + "i" * n, pcm[:n * 4])
    out = bytearray()
    for v in values:
        v = max(-8388608, min(8388607, v >> 8))
        if v < 0:
            v += 1 << 24
        out += bytes((v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF))
    byte_rate = rate * channels * 3
    fmt_out = struct.pack("<HHIIHH", 1, channels, rate, byte_rate, channels * 3, 24)
    body = b"fmt " + struct.pack("<I", len(fmt_out)) + fmt_out
    body += b"data" + struct.pack("<I", len(out)) + bytes(out)
    return b"RIFF" + struct.pack("<I", len(body) + 4) + b"WAVE" + body


def ieee80_big_endian(raw: bytes) -> int:
    """IEEE-80 extendido big-endian del chunk COMM de AIFF (WavAiffDecoder.ts)."""
    if len(raw) < 10:
        raise ValueError("COMM IEEE-80 truncado")
    expon, hi, lo = struct.unpack_from(">HII", raw, 0)
    if expon == 0 and hi == 0 and lo == 0:
        return 0
    mantissa = hi * 2 ** -31 + lo * 2 ** -63
    return round(mantissa * 2 ** ((expon & 0x7fff) - 16383))


def aiff_to_wav(data: bytes) -> bytes:
    """
    Conversation FORM/AIFF (COMM IEEE-80 + SSND) a RIFF/WAVE PCM sin tocar Hz,
    canales ni bits. Misma logica que ABDShared/Code/NeuronFormats/WavAiffDecoder.ts
    (`decodeAiff` + `encodeWavPcm16/24`), adaptada al pipeline Python.
    """
    if len(data) < 12 or data[:4] != b"FORM" or data[8:12] not in (b"AIFF", b"AIFC"):
        raise ValueError("no es FORM/AIFF")
    chunks = {}
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4]
        size = struct.unpack_from(">I", data, pos + 4)[0]
        body = pos + 8
        if size > len(data) - body:
            raise ValueError("chunk AIFF fuera de rango")
        chunks.setdefault(cid, data[body:body + size])
        pos = body + size + (size & 1)

    comm = chunks.get(b"COMM")
    ssnd = chunks.get(b"SSND")
    if comm is None or len(comm) < 18 or ssnd is None or len(ssnd) < 8:
        raise ValueError("AIFF sin COMM/SSND valido")
    channels, _frames, bits = struct.unpack_from(">HIH", comm, 0)
    rate = ieee80_big_endian(comm[8:18])
    comp = comm[18:22] if len(comm) >= 22 else b"NONE"
    if comp not in (b"NONE", b"sowt", b"\x00\x00\x00\x00"):
        raise ValueError(f"compression AIFF no soportada: {comp!r}")
    offset = struct.unpack_from(">I", ssnd, 0)[0]
    pcm = ssnd[8 + offset:]
    pcm = pcm[:len(pcm) - (len(pcm) % (bits // 8))]

    # AIFF guarda big-endian; sowt ya viene little-endian.
    if comp != b"sowt" and bits in (16, 24, 32):
        width = bits // 8
        pcm = b"".join(pcm[i:i + width][::-1] for i in range(0, len(pcm), width))
    elif bits not in (8, 16, 24, 32):
        raise ValueError(f"bits AIFF no soportados: {bits}")
    if bits == 8:
        # AIFF 8 bit es sign-magnitude; WAV 8 bit es unsigned.
        pcm = bytes((v ^ 0x80) & 0xFF for v in pcm)

    byte_rate = rate * channels * (bits // 8)
    fmt = struct.pack("<HHIIHH", 1, channels, rate, byte_rate,
                      channels * (bits // 8), bits)
    body = b"fmt " + struct.pack("<I", len(fmt)) + fmt
    body += b"data" + struct.pack("<I", len(pcm)) + pcm
    return b"RIFF" + struct.pack("<I", len(body) + 4) + b"WAVE" + body


PCM_GUID = bytes.fromhex("0100000000001000800000aa00389b71")


def patch_wav_format_tag(data: bytes, new_tag: int) -> bytes:
    """Reescribe solo el wFormatTag del chunk fmt; no toca las muestras."""
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        return data
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        if size > len(data) - pos - 8:
            break
        if cid == b"fmt " and size >= 16:
            out = bytearray(data)
            struct.pack_into("<H", out, pos + 8, new_tag)
            return bytes(out)
        pos += 8 + size + (size & 1)
    return data


def _wav_fmt_body(data: bytes) -> bytes | None:
    for cid, body in wav_chunks(data):
        if cid == b"fmt ":
            return body
    return None


def normalize_wav(data: bytes) -> tuple[bytes, str]:
    if data[:4] == b"FORM":
        wav, how = normalize_wav(aiff_to_wav(data))
        return wav, "aiff->wav" if how == "copia" else f"aiff->wav+{how}"
    info = wav_info(data)
    fmt = _wav_fmt_body(data)
    # WAVE_FORMAT_EXTENSIBLE con subformato PCM: misma definicion que PCM,
    # solo cambia la cabecera (240/24 bit, sin conversion de audio).
    if (info["format"] == 65534 and fmt is not None and len(fmt) >= 40
            and fmt[24:40] == PCM_GUID
            and struct.unpack_from("<H", fmt, 18)[0] == info["bits"]):
        return patch_wav_format_tag(data, 1), "extensible-pcm->pcm"
    # Algunas ROMs etiquetan PCM16 como float32 (tag 3 con 16 bit).
    if info["format"] == 3 and info["bits"] != 32:
        return patch_wav_format_tag(data, 1), "tag-float-corregido"
    if info["format"] == 3 and info["bits"] == 32:
        return float32_to_pcm24(data), "float32->pcm24"
    if info["format"] == 1 and info["bits"] == 32:
        return pcm32_to_pcm24(data), "pcm32->pcm24"
    return data, "copia"


def source_files(machine_key: str) -> list[Path]:
    cfg = MACHINES[machine_key]
    folder = SOURCE_ROOT / cfg["folder"]
    excludes = {str(x).replace("\\", "/").lower() for x in cfg.get("exclude", [])}
    files = [p for p in folder.rglob("*")
             if p.is_file() and p.suffix.lower() in (".wav", ".aif", ".aiff")
             and str(p.relative_to(folder)).replace("\\", "/").lower() not in excludes]
    return sorted(files, key=lambda p: str(p.relative_to(folder)).lower())


def draft_for(machine_key: str) -> dict:
    folder = MACHINES[machine_key]["folder"]
    files = source_files(machine_key)
    items = []
    for p in files:
        rel = str(p.relative_to(SOURCE_ROOT / folder)).replace("\\", "/")
        try:
            info = wav_info(normalize_wav(p.read_bytes())[0])
        except Exception as exc:
            info = {"error": str(exc)}
        items.append({
            "file": rel,
            "family": classify(p.name),
            "display": clean_display(p.name),
            "wav": info,
        })
    return {
        "machine": machine_key,
        "folder": folder,
        "mode": MACHINES[machine_key]["mode"],
        "sources": MACHINES[machine_key]["sources"],
        "items": items,
    }


def map_for(machine_key: str) -> dict:
    cfg = MACHINES[machine_key]
    native = NATIVE_NOTES.get(machine_key, {})
    used: set[int] = set()
    assignments = []

    items = draft_for(machine_key)["items"]
    ordered = sorted(
        enumerate(items),
        key=lambda pair: (family_priority(pair[1]["file"], pair[1]["family"]), pair[0]),
    )
    for _original_index, item in ordered:
        rel = item["file"]
        name = Path(rel).name
        fam = item["family"]
        note = None

        # Mapas numerados nativos
        m = re.fullmatch(r"(\d+)\.wav", name, re.I)
        if machine_key == "emu_sp12" and m:
            note = 36 + int(m.group(1))
            fam = fam or "perc"
        elif machine_key == "oberheim_dmx" and m and 1 <= int(m.group(1)) <= 12:
            note = 35 + int(m.group(1))
        elif machine_key == "roland_cr78":
            m78 = re.search(r"(\d+)", name)
            if m78:
                note = 35 + int(m78.group(1))
                fam = fam or "perc"
        elif m and "numeric_base" in cfg:
            note = cfg["numeric_base"] + int(m.group(1))
            fam = fam or "perc"
        elif "numeric_regex" in cfg and "numeric_base" in cfg:
            mnum = re.search(cfg["numeric_regex"], name, re.I)
            if mnum:
                note = cfg["numeric_base"] + int(mnum.group(1))
                fam = fam or "perc"

        if note is not None and not 0 <= note <= 127:
            note = None
        if note is not None and note in used:
            note = None
        if note is None:
            candidates = (native.get(fam) or GM_NOTES.get(fam) or GM_NOTES["perc"])
            for cand in candidates:
                if cand not in used:
                    note = cand
                    break
        if note is None:
            for cand in SPARE_NOTES:
                if cand not in used:
                    note = cand
                    break
        if note is None:
            for cand in range(1, 128):
                if cand not in used:
                    note = cand
                    break
        if note is None and 0 not in used:
            note = 0
        if note is None:
            raise RuntimeError(f"sin nota libre para {rel}")
        used.add(note)

        mute_group = 1 if fam in ("hh_closed", "hh_open", "hh_pedal") else 0
        assignments.append({
            "file": rel,
            "note": note,
            "family": fam or "perc",
            "name": item["display"],
            "muteGroup": mute_group,
            "triggerMode": "one_shot",
        })

    return {
        "machine": machine_key,
        "folder": cfg["folder"],
        "bank": cfg["bank"],
        "id": cfg["id"],
        "bankId": cfg["id"],
        "bankName": cfg["name"],
        "name": cfg["name"],
        "author": cfg["author"],
        "description": cfg["description"],
        "mode": cfg["mode"],
        "sources": cfg["sources"],
        "assignments": sorted(assignments, key=lambda a: a["note"]),
    }


def save_json(path: Path, obj: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=2), encoding="utf-8")


def load_map(machine_key: str) -> dict:
    path = MAP_DIR / f"{machine_key}.json"
    if not path.exists():
        raise SystemExit(f"Falta {path}. Ejecuta primero: map {machine_key}")
    return json.loads(path.read_text(encoding="utf-8"))


def build_manifest(m: dict, waves: list[dict], slots: list[dict], cover: str | None = None) -> str:
    manifest = {
        "schemaVersion": "1.0.0",
        "formatId": "abd_structured_rompler",
        "bankId": m["bankId"],
        "bankName": m["bankName"],
        "author": m["author"],
        "wavePool": waves,
        "tones": [],
        "drumKits": [{
            "id": f"kit_{m['id']}",
            "name": m["name"],
            "drumMapMode": m["mode"],
            "slots": slots,
        }],
    }
    if cover:
        embed_cover(manifest, cover)
    normalize_manifest(
        manifest,
        filename=m["bank"],
        wav_names=[f"samples/{w['id']}.wav" for w in waves],
    )
    # Compacto: el loader legacy escanea literalmente '{"id":' en cada onda.
    return json.dumps(manifest, ensure_ascii=False, separators=(",", ":"))


def build(machine_key: str, install: bool = False) -> Path:
    m = load_map(machine_key)
    folder = SOURCE_ROOT / m["folder"]
    waves: list[dict] = []
    slots: list[dict] = []
    entries: list[tuple[str, bytes]] = []
    seen: dict[str, str] = {}
    conversions: dict[str, int] = {}
    idx = 0

    for a in sorted(m["assignments"], key=lambda x: x["note"]):
        src = folder / a["file"]
        raw = src.read_bytes()
        data, how = normalize_wav(raw)
        conversions[how] = conversions.get(how, 0) + 1
        digest = hashlib.sha256(data).hexdigest()
        if digest in seen:
            wid = seen[digest]
        else:
            idx += 1
            wid = f"w_{idx:04d}"
            seen[digest] = wid
            info = wav_info(data)
            waves.append({
                "id": wid,
                "name": a["name"],
                "rootKey": a["note"],
                "fineTuneCents": 0.0,
                "loopStartFrame": 0,
                "loopEndFrame": 0,
                "playMode": "oneshot",
            })
            entries.append((f"samples/{wid}.wav", data))
        slots.append({
            "midiNote": a["note"],
            "name": a["name"],
            "toneId": wid,
            "muteGroup": a.get("muteGroup", 0),
            "cutoffHzOverride": 16000.0,
            "triggerMode": a.get("triggerMode", "one_shot"),
        })

    cover = make_cover_data_url(
        [data for _, data in entries],
        m["bankName"],
        9 if "fx" in m["id"] or "hits" in m["id"] else 8,
    )
    manifest = build_manifest(m, waves, slots, cover)
    out_dir = BANK_DIR if install else PENDING_DIR
    out_dir.mkdir(parents=True, exist_ok=True)
    out = out_dir / m["bank"]
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_STORED) as zf:
        zf.writestr("manifest.json", manifest.encode("utf-8"))
        for path, data in entries:
            zf.writestr(path, data)

    if install and INDEX_JSON.exists():
        register_index(m)

    print(f"{out.relative_to(PROJECT_ROOT)}: {len(entries)} ondas, {len(slots)} slots, "
          f"{out.stat().st_size:,} bytes, audio={conversions}")
    return out


def register_index(m: dict) -> None:
    if not INDEX_JSON.exists():
        return
    index = json.loads(INDEX_JSON.read_text(encoding="utf-8"))
    if not any(x.get("id") == m["id"] for x in index):
        index.append({
            "id": m["id"], "name": m["name"], "filename": m["bank"],
            "author": m["author"], "description": m["description"],
        })
        INDEX_JSON.write_text(json.dumps(index, ensure_ascii=False, indent=2), encoding="utf-8")


def unregister_index(m: dict) -> None:
    if not INDEX_JSON.exists():
        return
    index = json.loads(INDEX_JSON.read_text(encoding="utf-8"))
    kept = [x for x in index if x.get("id") != m["id"]]
    if len(kept) != len(index):
        INDEX_JSON.write_text(json.dumps(kept, ensure_ascii=False, indent=2), encoding="utf-8")


def promote(machine_key: str) -> None:
    m = load_map(machine_key)
    src = PENDING_DIR / m["bank"]
    if not src.exists():
        raise SystemExit(f"No está en PENDING: {src}")
    BANK_DIR.mkdir(parents=True, exist_ok=True)
    shutil.move(str(src), str(BANK_DIR / m["bank"]))
    register_index(m)
    print(f"promovido: {m['bank']}")


def demote(machine_key: str) -> None:
    m = load_map(machine_key)
    src = BANK_DIR / m["bank"]
    if not src.exists():
        print(f"No estaba instalado: {m['bank']}")
        return
    PENDING_DIR.mkdir(parents=True, exist_ok=True)
    shutil.move(str(src), str(PENDING_DIR / m["bank"]))
    unregister_index(m)
    print(f"retirado a PENDING: {m['bank']}")


def verify(machine_key: str) -> None:
    m = load_map(machine_key)
    bank = PENDING_DIR / m["bank"]
    if not bank.exists():
        bank = BANK_DIR / m["bank"]
    with zipfile.ZipFile(bank) as zf:
        infos = zf.infolist()
        bad = [i.filename for i in infos if i.compress_type != zipfile.ZIP_STORED]
        manifest_text = zf.read("manifest.json").decode("utf-8")
        manifest = json.loads(manifest_text)
        waves = manifest["wavePool"]
        slots = [s for k in manifest["drumKits"] for s in k["slots"]]
        wave_ids = {w["id"] for w in waves}
        referenced = {s["toneId"] for s in slots}
        orphan = wave_ids - referenced
        missing = referenced - wave_ids
        files = {i.filename for i in infos if i.filename.endswith(".wav")}
        no_file = {f"samples/{w}.wav" for w in wave_ids} - files
        rates: dict[tuple, int] = {}
        unsupported = []
        for name in sorted(files):
            info = wav_info(zf.read(name))
            key = (info["sampleRate"], info["channels"], info["bits"], info["format"])
            rates[key] = rates.get(key, 0) + 1
            if (info["format"], info["bits"]) not in ((1, 16), (1, 24), (3, 32)):
                unsupported.append(name)
    compact_ok = '{"id":' in manifest_text
    problems = []
    if bad: problems.append(f"comprimidos: {bad}")
    problems.extend(contract_problems(manifest))
    if orphan: problems.append(f"ondas huérfanas: {sorted(orphan)}")
    if missing: problems.append(f"slots sin onda: {sorted(missing)}")
    if no_file: problems.append(f"ondas sin WAV: {sorted(no_file)}")
    if not compact_ok: problems.append("manifiesto no compatible con el loader (falta {\"id\":)")
    if unsupported: problems.append(f"WAV no soportados por el motor: {unsupported[:5]}")
    notes = [s["midiNote"] for s in slots]
    if len(notes) != len(set(notes)): problems.append("notas duplicadas")
    print(f"VERIFY {m['bank']}: {'OK' if not problems else 'FALLOS'}")
    print(f"  ondas={len(waves)} slots={len(slots)} notas={min(notes)}..{max(notes)}")
    print(f"  formatos={rates}")
    for p in problems:
        print("  !", p)
    if problems:
        raise SystemExit(1)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("command", choices=["inspect", "map", "build", "verify", "all",
                                        "promote", "demote"])
    ap.add_argument("machines", nargs="*", help=f"Claves: {', '.join(MACHINES)}")
    ap.add_argument("--install", action="store_true",
                    help="build: escribir en banks/ y registrar en index.json (por defecto va a PENDING)")
    args = ap.parse_args()
    keys = args.machines or list(MACHINES)
    for k in keys:
        if k not in MACHINES:
            raise SystemExit(f"Máquina desconocida: {k}")
        if args.command in ("inspect", "all"):
            draft = draft_for(k)
            save_json(MAP_DIR / f"{k}.draft.json", draft)
            print(f"inspect {k}: {len(draft['items'])} archivos -> {k}.draft.json")
        if args.command in ("map", "all"):
            m = map_for(k)
            save_json(MAP_DIR / f"{k}.json", m)
            print(f"map {k}: {len(m['assignments'])} asignaciones -> {k}.json")
        if args.command in ("build", "all"):
            build(k, install=args.install)
        if args.command in ("verify", "all"):
            verify(k)
        if args.command == "promote":
            promote(k)
        if args.command == "demote":
            demote(k)


if __name__ == "__main__":
    main()
