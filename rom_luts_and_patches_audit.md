# Auditoría de ROMs Roland reales: descriptores de patch, LUTs físicas y bancos activos

> **Estado:** análisis **solo lectura**. No se ha modificado ningún `.cpp`, `.h`, motor, banco activo ni
> generador. No se han hecho commits ni pushes. Los cambios preexistentes del árbol de trabajo se han
> conservado tal cual.
> **Fecha:** 2026-11-23.
> **Único archivo escrito en el repositorio:** este documento
> (`D:\desarrollos\ABDSynths\ABDMCX0X\rom_luts_and_patches_audit.md`).
> **Objetivo:** dejar evidencia verificable para un futuro *modo exacto de chip* en
> `ABDShared\Code\SynthEngines\StructuredRompler\`, sin promover bancos ni tocar el código actual.

---

## 0. Metodología y fuentes

1. **ROMs reales en disco.** Los ZIP originales se leyeron desde
   `D:\desarrollos\ABDSynths\_RESOURCES\roland\...` y se extrajeron a
   `C:\Users\ajaba\AppData\Local\Temp\opencode\roms2\`. El inventario con SHA1 está en
   `roms2\manifest.json` (28 entradas, reproducidas en §1). Ninguna ROM se modificó.
2. **Código leído (sin editar):**
   - `Scripts\extract_and_build_sc55_bank.py` (constantes del formato SC-55 y parser).
   - `Scripts\extract_and_build_jd800_bank.py`, `extract_and_build_d70_bank.py`,
     `extract_and_build_u110_bank.py`, `la_rom_common.py` (desenscramblers y referencia de ondas).
   - Código Munt en `D:\desarrollos\ABDSynths\_RESOURCES\roland\D-50\github\munt-master\mt32emu\src\`
     (`ROMInfo.cpp`, `Synth.cpp`, `Structures.h`, `Tables.cpp`, `TVP.cpp`,
     `LA32FloatWaveGenerator.cpp`, `BReverbModel.cpp`, `d5_voice.h`).
   - Motor `D:\desarrollos\ABDSynths\ABDShared\Code\SynthEngines\LinearArithmetic\`.
3. **Informe LA32 autoritativo previo:** `la32_family_luts.md` (2026-11-23). La Parte 3 de este
   documento reutiliza su evidencia y añade la verificación del estado actual del motor.
4. **Bancos activos contrastados (solo lectura):**
   - `WebUI\public\banks\Roland_SC55_GM.abdbank`
   - `WebUI\public\banks\Roland_SC55_MKII_GM.abdbank`
   - `WebUI\public\banks\Roland_JD800_V101.abdbank`, `Roland_D70_V110.abdbank`,
     `Roland_U110_U220.abdbank` (referencia de estructura; no se promovió nada).
5. **Volcados temporales de evidencia** (todos en `C:\Users\ajaba\AppData\Local\Temp\opencode\`;
   los `.out`/`.txt` redirigidos desde PowerShell son UTF-16LE y se copiaron a `*.utf8` solo en temp):
   `sc55_analysis.out`, `sc55_luts.out`, `sc55_lut_dump.out`, `patch_detail.txt`, `lut_dump2.txt`,
   `lut_scan_jd_d70.txt`, `d70_scan.txt`, `u220_scan.txt`, `rom_analyze1.out` … `rom_analyze6.out`.
   Los scripts que los generaron están junto a ellos (`sc55_analysis.py`, `sc55_luts.py`,
   `sc55_lut_dump.py`, `patch_detail.py`, `lut_dump2.py`, `lut_scan_jd_d70.py`, `d70_scan.py`,
   `u220_scan.py`, `u220_shift.py`, `rom_analyze1.py` … `rom_analyze6.py`).
6. **Convención:** offsets hexadecimales relativos al inicio del archivo ROM indicado; `n` = número de
   entradas; `u16 BE` = entero de 16 bits big-endian. Las tablas se transcriben con sus valores
   exactos tal como aparecen en la ROM. Cuando el significado semántico no está demostrado se marca
   **PROVISIONAL**; cuando lo está, **CONFIRMADO**.

---

## 1. Inventario verificado (SHA1)

| Archivo extraído | Tamaño | SHA1 | ZIP de origen |
|---|---:|---|---|
| `roland_r15209363.ic23` | 262144 | `9c17f85e784dc1549ac1f98d457b353393331f6b` | Roland sc55 v 1.21.zip |
| `SCB-55_R15279828_(program).BIN` | 262144 | `84d063df8afd13b88498eafb96c7346049d379bc` | Roland SCB55_MKII.zip |
| `sc55mkII.bin` | 524288 | `078cb5feea05e80bb9a1bb857a2163ee434fd053` | Roland SC55mkII.zip |
| `SCC1_R15279809 GSS.PGM.A2_V2_(Program).BIN` | 262144 | `32e76286a626cf960b6665792e53dce3d51170d1` | Roland SCC1-SCC1A_Roms.zip |
| `SCC1_R15279812 GSS2_v3_(program).BIN` | 262144 | `b288cef2aa2df60cbaa2c084a77a68b298de9567` | Roland SCC1-SCC1A_Roms.zip |
| `SCC1A_R00128567_GS4-PRM_v4_(program).BIN` | 262144 | `8f744c7b9eadd4056f4611c9f703f7d6bdcbbd62` | Roland SCC1-SCC1A_Roms.zip |
| `roland_jd800_program_v1_01.bin` | 262144 | `08c0fdc79e6d8d1b5cd3261c977da0244428057c` | roland_jd-800_waveroms.zip |
| `roland_jd800_roms.txt` | 2754 | `a734eae380a4ecc473c037a881d9e536262b1df8` | roland_jd-800_waveroms.zip |
| `j800_101.BIN` | 262144 | `08c0fdc79e6d8d1b5cd3261c977da0244428057c` | roland jd800 v1.01.zip |
| `roland_d70/roland_d70_v110_combined.bin` | 131072 | `87d7196888edec65c9feddd16d4c715f6992abc7` | roland_d70.zip |
| `roland_d70/roland_d70.txt` | 873 | `eca5ef52441cbc6fab6b9df8dc04b0843e96e825` | roland_d70.zip |
| `roland_u110_u220/roland_u110_pgm_(15179960).bin` | 65536 | `ec0d76d325f27eddd7d8ac5530221137dbde6db1` | roland_u110_u220.zip |
| `roland_u110_u220/roland_u220_pgm_v1-02_(15209245_LH530847).bin` | 131072 | `9d72b1688a173505b5e1c5ddac01efa78ee76c7f` | roland_u110_u220.zip |
| `roland_u110_u220/roland_u220_pgm_v1-00.bin` | 131072 | `e1c6f1ee29cebe8663cb0c6989b8faebb3d841fd` | roland_u110_u220.zip |
| `roland_u110_u220/roland_u220_pgm_v1-01.bin` | 131072 | `d0b66c0ea0e3af284a1806226aed79d8da2f3dd4` | roland_u110_u220.zip |
| `roland_u110_u220/roland_u110.txt` | 170 | `d00d99d14e5e9a39c2c74beaaf24a08aa723c00d` | roland_u110_u220.zip |
| `roland_u110_u220/roland_u220.txt` | 703 | `e484b5d4dde598b260e36e02d304a9e9f08577b8` | roland_u110_u220.zip |
| `Roland_U-20_v3.03.bin` | 131072 | `d4186a7034a0646e1c76a3a7f5c3cf5f165ace80` | Roland_U-20_v3.03.zip |
| `d-110.v1.10.ic19.bin` | 32768 | `28635510f30d6c1fb88e00da03e5b4e045c380cb` | Roland D110 (v1.06, v1.10 OS + extra ROMs).zip |
| `r15179873-lh5310-97.ic12.bin` | 131072 | `05587a0542b01625dcde37de5bb339880e47eb93` | Roland D110 (v1.06, v1.10 OS + extra ROMs).zip |
| `r15179879.ic6.bin` | 32768 | `17bd2887711c5c5458aba6d3be5972b2096eb450` | Roland D110 (v1.06, v1.10 OS + extra ROMs).zip |
| `roland_ra50_cm32l_v100.BIN` | 65536 | `73683d585cd6948cc19547942ca0e14a0319456d` | roland_ra50.zip |
| `roland_ra50_pgm_v100.BIN` | 65536 | `7bce2a06f095bf7a57bbb1db6f8899c3ade84d49` | roland_ra50.zip |
| `roland_ra50.txt` | 230 | `7e01f20545ebe7cbc9887401d9469dcbca93e2f0` | roland_ra50.zip |
| `Roland - D-10 - OSv1.06 ROM-A [ AM27c256 ].BIN` | 32768 | `1689b47210e4033b922816a1817c430358d96641` | Roland D-10_OSv1.06.BIN.zip |
| `Roland - D-10 - OSv1.06 ROM-B [ AM27c256 ].BIN` | 32768 | `f6063c2e3000e08a0dc3e45c8ee9400916f5493c` | Roland D-10_OSv1.06.BIN.zip |
| `gr-50 A EVEN(1.14).BIN` | 65536 | `04b47ac07f1d8db5998a16e1bf1ea0fa406f2504` | Roland GR-50 v1.14.zip |
| `gr-50 B ODD(1.14).BIN` | 65536 | `9632ad1a51da25c4a00bd9475b548fa803c1bffa` | Roland GR-50 v1.14.zip |

Los nombres de la columna primera son los registrados en `roms2\manifest.json` (conservan los
prefijos de carpeta originales del ZIP); las copias de trabajo en `roms2\` son planas, sin esos
prefijos. Los offsets de este informe se refieren siempre al contenido binario de cada archivo.

Notas de autenticidad:

- `roland_jd800_program_v1_01.bin` y `j800_101.BIN` son **byte-idénticos** (mismo SHA1).
- `roland_ra50_cm32l_v100.BIN` es **byte-idéntico** a `ctrl_cm32l_1_00.rom` de Munt (SHA1
  `73683d585c…`), verificado en la Parte 3.
- Las regiones de LUT de U-220 v1.00/v1.01/v1.02 son byte-idénticas; SHA1 de la región
  `0x19000..0x19700` = `59696b608ce202bcc4c58368132eacc0010b8a59`.

---

# PARTE 1 — SC-55 / SCB-55 / SCC-1: descriptor, kit y LUTs

## 2. Formato del control ROM (`Scripts\extract_and_build_sc55_bank.py:80-98`)

```
AA = (2,0,3,4,1,9,13,10,18,17,6,15,11,16,8,5,12,7,14,19)
DD = (2,0,4,5,7,6,3,1)
CHIP_SIZE = 0x100000
BANKS = (0x10000, 0x1BD00, 0x1DEC0, 0x20000, 0x2BD00, 0x2DEC0, 0x30000, 0x38080)
SZ_INSTRUMENT, SZ_PART, SZ_SAMPLE, SZ_VAR, SZ_KIT = 0xD8, 0x3C, 0x10, 0x100, 0x48C
NUM_INST, NUM_PARTS, NUM_SAMPLES = 448, 288, 1064
NUM_VARIATIONS, NUM_DRUMS = 128, 14
RATE = 32000
MKI_CONTROL = "roland_r15209363.ic23"
MKII_CONTROL = "SCB-55_R15279828_(program).BIN"
```

`parse_control_rom()` (`:147`) devuelve, para **ic23**, **scb55**, **scc1_a2**, **scc1_gss2** y
**scc1a_gs4**, exactamente:

```
instruments=448 parts=288 samples=1064 kits=14
```

Es decir, las cinco ROMs de control comparten la misma geometría lógica.

## 3. Descriptor de instrumento, 0xD8 bytes (**CONFIRMADO**)

- Nombre: `+0x00 .. +0x0B` (12 bytes, ASCII relleno con `0x20`).
- Punteros u16: `+0x22` y `+0x7E`. En `ins[0]` valen `0x0000` y `0xFFFF` (segundo = ausente).
- Dos bloques de partial de 102 B: `+0x0C` (partial A) y `+0x72` (partial B).

Volcado real de `ic23`, `ins[0] = 'Piano 1'` (`part0=0`, `part1=65535`):

```
+0x00: 50 69 61 6E 6F 20 31 20 20 20 20 20 6E 11 00 34 00 4F 01 01 FF FF FF FF FF FF
+0x1A: 00 00 00 00 00 00 00 40 00 00 00 00 00 00 FF 40 40 40 00 4A 01 00 00 00 40 40
+0x34: 40 40 40 00 00 00 00 00 40 00 00 00 40 40 40 40 00 3E 40 00 01 3F 00 00 42 7F
+0x4C: 72 5F 4F 45 00 1F 34 3A 32 40 00 00 00 36 37 4A 40 3F 00 00 0A 7F 7F 7F 00
+0x60: 40 00 00 7F 7B 00 00 80 A1 77 02 35 7F 0B 01 01 45 43 40 3D 00 00 40 FF FF
+0x7E: 00 00 00 00 FF 40 40 40 00 4A 00 00 00 00 40 40 40 40 40 00 00 00 00 00 40 00
+0x98: 00 00 00 40 40 40 40 40 00 00 00 7F 7F 00 00 40 00 00 7F 7F 7F 7F 80 80 00 00
```

Los 102 bytes del partial en `+0x0C` y los de `+0x72` se transcriben íntegramente en
`sc55_analysis.out.utf8`, sección A2:

```
base 0x0C: 6E 11 00 34 00 4F 01 01 FF FF FF FF FF FF 00 00 00 00 00 00 00 40 00 00
           00 00 00 00 FF 40 40 40 00 4A 01 00 00 00 40 40 40 40 40 00 00 00 00 00
           40 00 00 00 40 40 40 40 00 3E 40 00 01 3F 00 00 42 7F 72 5F 4F 45 00 1F
           34 3A 32 40 00 00 00 36 37 4A 40 3F 00 00 0A 7F 7F 7F 00 40 00 00 7F 7B
           00 00 80 A1 77 02
base 0x72: 35 7F 0B 01 01 45 43 40 3D 00 00 40 FF FF 00 00 00 00 FF 40 40 40 00 4A
           00 00 00 00 40 40 40 40 40 00 00 00 00 00 40 00 00 00 40 40 40 40 40 00
           00 00 03 00 40 00 00 00 40 40 40 40 40 00 00 00 00 00 40 00 00 00 40 40
           40 40 40 00 00 00 7F 7F 00 00 40 00 00 7F 7F 7F 7F 80 80 00 00 09 00 00
           00 00 40 40 40 40 00
```

La correspondencia con la semántica del convertidor externo (`enum partial_bytes` de
`SC55_Soundfont/main.c`) es **CONFIRMADA** para los campos verificados: `panpot = +5`,
`course_pitch = +6`, `fine_pitch = +7`, `random_pitch = +8`, `note_range = +9`,
`vibrato_depth = +10`, `part_attenuation = +65`, `lfo_depth = +68`, `tva_p1..p4_vol = +70..73`,
`tva_p1..p5_len = +74..78`. Las cabeceras de instrumento usan `attenuation = +0`,
`note_flags = +1`, `reverb = +3`, `chorus = +4`, `panpot = +5`, `partial_en = +6`.

Ejemplo comparativo (`scb55`, `ins[1] = 'Piano 1w'`, `part0=0`, `part1=0`): punteros `+0x22 = 0x0000`,
`+0x7E = 0x0000`; `+0x0C = 5A 13 00 34 00 4F 03 01 …`, `+0x67 = 2C`. Confirma que el segundo
partial aparece cuando el puntero es distinto de `0xFFFF`.

## 4. Kit de batería, 0x48C bytes (**CONFIRMADO**)

Estructura del kit 0 (`STANDARD`, en `0x38080` para la tabla `BANKS`):

| Rango | Tamaño | Contenido |
|---|---:|---|
| `+0x000 .. +0x0FF` | 0x100 | 128 índices de instrumento, u16 BE. `0xFFFF` = sin asignar; primeros asignados en `+0x036` (índice 27): `013D 013E 013F 0140 0141` en `ic23` (`0162 0163 0164 0165 0166` en `scb55`) |
| `+0x100 .. +0x17F` | 0x80 | volumen por nota (127 por defecto; `79,107,87,91,115` en las primeras notas asignadas) |
| `+0x180 .. +0x1FF` | 0x80 | key/root (0 por defecto; `60` en las primeras asignadas) |
| `+0x200 .. +0x27F` | 0x80 | mute group (`7` en las primeras asignadas) |
| `+0x280 .. +0x37F` | 0x100 | pan / parámetro derivado (64 por defecto; `49,49,54,54,64` en las primeras asignadas) |
| `+0x380 .. +0x3FF` | 0x80 | flags (127, 127, 63, 63, 63 en las primeras asignadas; bit 0 = `gated` en el generador) |
| `+0x400 .. +0x47F` | 0x80 | bloque / banco (16 en las primeras asignadas) |
| final | — | nombre ASCII relleno con espacios: `STANDARD    ` |

El generador usa `kit["preset"][note]` para notas `27..108`, `mute_group` y `flags & 0x01`
(`extract_and_build_sc55_bank.py:350-372`).

## 5. LUTs físicas encontradas en ROMs SC-55/SCB-55/SCC-1

### 5.1 Búsqueda de patrones LA32 conocidos — resultado negativo

```
=== Known LA32 LUT patterns in SC-55 control ROMs (whole file) ===
  ic23       {}
  scb55      {}
  sc55mkII   {}
```

Ninguna de las tablas byte-exactas de `Tables.cpp` (`levelToAmpSubtraction`, `envLogarithmicTime`,
`pulseWidth100To255`, `keyfollowMult21`, `biasLevelToAmpSubtractionCoeff`, …) aparece en las ROMs de
control SC-55. **No se puede reutilizar el `LinearArithmetic` LA32 como motor del SC-55.**

### 5.2 Tablas monótonas de 8 bits (región `0x00000..0x0FFFF`)

| ROM | Offset | n | Primeros | Últimos |
|---|---:|---:|---|---|
| `scb55` | `0x0380E` | 128 | `0,1,2,3,4,5,6,7,8,9` | `183,186,189,192,196,200` |
| `scc1_a2` | `0x0348A` | 128 | `0,1,2,3,4,5,6,7,8,9` | `183,186,189,192,196,200` |
| `scc1_gss2` | `0x0348A` | 128 | igual | igual |
| `scc1a_gs4` | `0x03454` | 128 | igual | igual |
| `ic23` | — | — | **0 tablas de este tipo** | — |

Es la misma curva de 128 bytes `0..200` con desplazamientos de posición entre modelos.

### 5.3 Tablas monótonas de 16 bits big-endian

| ROM | Rango | n | Rango de valores |
|---|---|---:|---|
| `ic23` | `0x084B2..0x088B0` | 511 | 28..26724 |
| `scb55` | `0x0340C..0x0350E` | 129 | 0..24000 |
| `scb55` | `0x0350E..0x0360E` | 128 | 11..16000 |
| `scb55` | `0x0360E..0x0370E` | 128 | 0..600 |
| `scb55` | `0x0370E..0x0380E` | 128 | 0..2400 |
| `scb55` | `0x0388E..0x03990` | 129 | 0..24064 |
| `sc55mkII` | `0x0BD96..0x0C190` | 509 | 28..2024 |
| `sc55mkII` | `0x0C190..0x0C59A` | 517 | 0..65535 |
| `sc55mkII` | `0x0C59A..0x0C962` | 484 | 0..65023 |

### 5.4 Valores exactos de las LUTs SCB-55

`scb@0x340C`, n=129 (u16 BE):

```
[0, 0, 4, 8, 15, 31, 40, 49, 58, 68, 78, 88, 99, 110, 122, 134, 146, 159, 173, 187, 202, 217, 233,
 249, 266, 284, 302, 321, 341, 362, 383, 406, 429, 453, 478, 504, 531, 559, 588, 618, 650, 682,
 716, 751, 788, 826, 866, 907, 949, 994, 1040, 1088, 1137, 1189, 1243, 1298, 1356, 1416, 1479,
 1544, 1611, 1681, 1754, 1830, 1909, 1990, 2075, 2163, 2255, 2350, 2449, 2552, 2658, 2769, 2885,
 3004, 3129, 3258, 3392, 3531, 3676, 3827, 3983, 4146, 4315, 4490, 4672, 4862, 5058, 5263, 5475,
 5695, 5925, 6163, 6410, 6667, 6934, 7211, 7500, 7799, 8110, 8433, 8769, 9118, 9480, 9857, 10248,
 10655, 11077, 11516, 11972, 12445, 12937, 13448, 13980, 14531, 15105, 15700, 16319, 16962, 17630,
 18324, 19045, 19794, 20572, 21380, 22220, 23093, 24000]
```

`scb@0x350E`, n=128 (u16 BE) — **único punto de coincidencia con los bancos activos**:

```
[11, 11, 12, 13, 14, 14, 15, 16, 17, 18, 19, 21, 22, 23, 24, 26, 28, 29, 31, 33, 35, 37, 39, 41,
 44, 46, 49, 52, 55, 58, 62, 65, 69, 73, 78, 82, 87, 92, 98, 104, 110, 117, 123, 131, 139, 147,
 156, 165, 175, 185, 196, 208, 220, 233, 247, 262, 277, 294, 311, 330, 349, 370, 392, 415, 440,
 466, 494, 523, 554, 587, 622, 659, 698, 740, 784, 831, 880, 932, 988, 1047, 1109, 1175, 1245,
 1319, 1397, 1480, 1568, 1661, 1760, 1865, 1976, 2093, 2217, 2349, 2489, 2637, 2794, 2960, 3136,
 3322, 3520, 3729, 3951, 4186, 4435, 4699, 4978, 5274, 5588, 5920, 6272, 6645, 7040, 7459, 7902,
 8372, 8870, 9397, 9956, 10548, 11175, 11840, 12544, 13290, 14080, 14917, 15804, 16000]
```

`scb@0x360E`, n=128 (u16 BE):

```
[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73,
 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97,
 98, 99, 100, 104, 108, 112, 116, 120, 125, 129, 133, 137, 141, 145, 150, 168, 187, 206, 225, 244,
 263, 282, 301, 343, 386, 429, 471, 514, 557, 600]
```

`scb@0x370E`, n=128 (u16 BE):

```
[0, 3, 6, 10, 13, 16, 19, 22, 26, 29, 32, 35, 38, 41, 45, 48, 51, 54, 57, 60, 63, 66, 70, 73, 76,
 79, 82, 85, 88, 91, 94, 98, 101, 104, 107, 110, 113, 116, 119, 122, 125, 128, 131, 134, 137, 140,
 143, 146, 149, 152, 155, 158, 161, 164, 167, 170, 173, 176, 179, 182, 185, 188, 191, 194, 197,
 200, 203, 206, 209, 212, 215, 218, 221, 224, 227, 229, 232, 235, 238, 241, 244, 247, 250, 253,
 255, 258, 261, 264, 267, 270, 273, 276, 278, 281, 284, 287, 290, 293, 295, 298, 301, 304, 307,
 311, 316, 323, 332, 343, 357, 374, 395, 419, 448, 482, 522, 572, 632, 704, 792, 896, 1019, 1160,
 1320, 1498, 1696, 1912, 2147, 2400]
```

`scb@0x388E`, n=129 (u16 BE):

```
[0, 8, 16, 24, 32, 40, 48, 56, 64, 72, 80, 88, 96, 104, 112, 120, 128, 136, 144, 152, 160, 168,
 176, 184, 192, 200, 208, 216, 224, 232, 240, 248, 256, 272, 288, 304, 320, 336, 352, 368, 384,
 400, 416, 432, 448, 464, 480, 496, 512, 528, 544, 560, 576, 592, 608, 624, 640, 656, 672, 688,
 704, 720, 736, 752, 768, 784, 800, 816, 832, 848, 864, 880, 896, 912, 928, 944, 960, 976, 992,
 1008, 1024, 1056, 1088, 1120, 1152, 1184, 1216, 1248, 1280, 1312, 1344, 1376, 1408, 1440, 1472,
 1504, 1536, 1600, 1664, 1728, 1792, 1856, 1920, 1984, 2048, 2176, 2304, 2432, 2560, 2688, 2816,
 2944, 3072, 3264, 3456, 3648, 3840, 4032, 4224, 4416, 4608, 4800, 5000, 6000, 7000, 8000, 9000,
 10000, 24064]
```

`ic@0x84B2`, n=511 (u16 BE): empieza
`28, 32, 36, 40, 45, 49, 53, 57, 61, 65, 70, 74, 78, 82, 86, 90, 95, 99, …`; tramo central
`… 1962, 1966, 1970, 1973, 1977, 1981, 1984, 1988, 1992, 1996, 1999, 2003, 2007, 2010, 2014, 2018,
2022, 2024, 19796, 26724`. Es la tabla más larga y termina con un salto (`2024 → 19796 → 26724`),
por lo que **no es una curva de cutoff continua**. El volcado completo está en
`sc55_lut_dump.out.utf8`, sección `=== ic@84B2 n=511 ===`.

### 5.5 Comparación con los valores de los bancos activos

```
=== Compare tables: find active-bank cutoff values ===
  scb@340C: {}
  scb@350E: {16000: [127]}
  scb@360E: {}
  scb@370E: {}
  scb@388E: {}
  ic@84B2: {}
```

- La mayoría de `cutoffHz` activos siguen la cuantización `126*N − 1` (p. ej. `8315 = 126*66 − 1`;
  `6677 = 126*53 − 1`; `8063 = 126*64 − 1`; `9953 = 126*79 − 1`).
- **Ninguna LUT leída de ROM reproduce esa fórmula**; la única coincidencia exacta es
  `16000` en `scb@0x350E`, índice 127.
- Tampoco aparece ninguna tabla con la forma `freq = 16·2^(x/k)` buscada:

```
=== B6. Search for GS known cutoff formula table freq=16*2^(x/?) ===
  ic23: []
  scb55: []
```

Conclusión: los `cutoffHz`/`resonance` de los bancos activos **no pueden derivarse hoy de las LUTs
físicas identificadas**; hay que tratarlos como datos de la plantilla curada hasta disponer de la
descompilación del cálculo de TVF del firmware.

## 6. Bancos activos SC-55 y límite del generador actual

Distribución medida (`sc55_analysis.out.utf8`, sección A5):

| Banco | tones | cutoff distintos | resonance distintos | `filterEnvOctaves` distintos |
|---|---:|---:|---:|---:|
| `Roland_SC55_GM.abdbank` | 386 | 47 | 26 | 48 |
| `Roland_SC55_MKII_GM.abdbank` | 426 | 49 | 30 | 48 |

Valores más frecuentes (GM / MKII):

```
cutoff Hz      16000: 328 / 343      8315: 248 / 280      6677: 28 / 32
               8063:  13 / 18        5039:  11 / 13       9953: 10 / 10
resonance      0.504: 599 / 654      0.0: 85 / 82        0.299: 15 / 16
filterEnvOct.  0.0: 349 / 369       -0.989: 158 / 181     -0.779: 47 / 56
env4 más común (0.49, 97.26, 97.26, 22.96) → 34 / 36 partials
```

`resonance*127` da enteros (`0.504*127 ≈ 64`), coherente con un byte `0..127` del firmware.
`author` de ambos bancos: `"Roland / ABDSynths (Nuked-SC55 format)"`.

**Límite del generador (`extract_and_build_sc55_bank.py:340-372`):** `collect_content()` emite tones con
`structureMode: 0`, `outputCharacter: 1`, `waveId` y `program`; para las 82 notas del kit emite
`cutoffHzOverride: 16000.0`. **No emite los partiales detallados** (`cutoffHz`, `resonance`,
`filterEnvOctaves`, `ampEnv4T4L`, `filterEnv4T4L`, `pitchEnv4T4L`) que sí están en el banco curado.
Por tanto, un banco regenerado desde ROM hoy **no reproduce la semántica completa** del activo.

**Implicación para `StructuredRomplerEngine`:** el modo exacto SC-55 necesita (a) el parser de
descriptor `0xD8` y kit `0x48C` ya documentado, (b) la decodificación de los 102 B de partial, y
(c) una ruta de parámetros que hoy no existe en el generador. Ninguno de esos cambios se ha hecho.

---

# PARTE 2 — Patches y LUTs de JD-800, D-70, U-110 y U-220

## 7. JD-800 (ROM `roland_jd800_program_v1_01.bin`, 262144 B)

### 7.1 Banco de 64 patches — **CONFIRMADO**

```
base  = 0x21670
stride = 0x17E (382 bytes)
name  = base + 0x0C, 16 bytes ASCII
count = 64       (último: 0x27472)
```

Nombres leídos directamente (los 64, en orden):

```
00 Millennium       16 Sci-Fi Groove    32 Hearts of Space  48 1974!
01 Massive Pad      17 Mr.Brass!        33 Analog Brass     49 Polysynth
02 Crystal Rhodes   18 Bruiser Tines    34 Ac.Piano 1       50 Metallic Rhodes
03 Synthadelic Bass 19 Wet Bass         35 Modular Bass     51 Face Bass
04 Wailing Guitar   20 Throaty Clav     36 Clavinut         52 Velo-Crunch
05 Fantasia 90's    21 Rockin' Wire     37 Vocostrat        53 Stack Attack!
06 Spun Glass       22 Iceman           38 Invocation       54 Girlish Vox
07 Mother Afrika!   23 Ming Dynasty     39 Ethnic Logs      55 Shakuflute
08 Swimotion        24 Planetarium      40 2-way Slide      56 Aurora Borealis
09 Classic Sweeper  25 Pulse Pad        41 Macho Swell      57 Pulsation
10 LA MIDI'ed Piano 26 All Stops Out    42 Sunday Best      58 Waveola Keys
11 Meaty Bass       27 Fusion Solo      43 Synth Pipe Solo  59 Tekno Funk Bass
12 Stratomaster     28 MIDI Guitar      44 Nylon Choir      60 Backwards *60's
13 Perc-Vox Stack   29 Pain&Injury Keyz 45 Scrapeing Bone   61 Chinkvox/Bass
14 Killer Pad       30 Deep Breath Pad  46 Hybrid Strings   62 Bottle It
15 Waveblower       31 Harlequin        47 JD-bells 1       63 Doo Pipes
```

Hexdump del patch 0 (`0x21670..0x217EE`) completo en `patch_detail.txt.utf8`, sección JD-800.
Cabecera:

```
0x21670  28 23 0F 00 31 64 04 00 08 0D 19 28 4D 69 6C 6C  (#??1d?????(Mill
0x21680  65 6E 6E 69 75 6D 20 20 20 20 20 20 64 00 7F 00  (ennium      d???
```

El campo de nombre termina en `0x21688`; a partir de `0x2168C` (`64 00 7F 00 7F 00 7F 00 7F …`)
comienza el bloque de parámetros. El byte-diff entre patch 0 y 1 muestra que los cambios se
concentran en `+0x00..+0x0B` (cabecera), `+0x0D..+0x1C` (nombre) y `+0x27` en adelante (bloques de
4–16 bytes), patrón coherente con 4–6 bloques de parámetros de 0x40 B.

### 7.2 LUTs candidatas — **CONFIRMADA su existencia; PROVISIONAL su semántica**

Rachas monótonas de 8 bits en la región de código:

| Offset | n | Etiqueta de trabajo | Primero | Último |
|---|---:|---|---:|---:|
| `0x1ED0B` | 127 | JD LUT A | 2 | 127 |
| `0x1ED8A` | 128 | JD LUT B | 0 | 127 |
| `0x1EE0A` | 128 | JD LUT C | 0 | 127 |
| `0x1EE8A` | 128 | JD LUT D | 0 | 127 |
| `0x1EF0A` | 128 | JD LUT E | 0 | 127 (saturada desde índice ~113) |
| `0x1EF8A` | 102 | JD LUT F | 0 | 255 |

Valores exactos:

```
A @0x1ED0B: [2,3,4,6,7,8,10,11,12,13,15,16,17,18,20,21,22,23,25,26,27,29,30,31,32,34,35,36,37,
 39,40,41,42,44,45,46,48,49,50,51,53,54,55,56,58,59,60,61,63,63,64,64,64,64,64,64,64,64,64,64,
 64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,65,65,67,68,69,70,72,73,74,75,77,78,79,80,82,83,
 84,86,87,88,89,91,92,93,94,96,97,98,99,101,102,103,105,106,107,108,110,111,112,113,115,116,117,
 118,120,121,122,124,125,126,127]

B @0x1ED8A: [0,1,2,4,5,6,7,8,9,10,11,13,14,15,16,17,18,19,20,22,23,24,26,27,28,30,31,32,33,35,
 36,37,38,40,41,41,41,41,41,41,41,41,41,41,41,41,42,44,45,46,48,49,50,52,53,54,56,57,58,59,60,
 61,62,63,64,65,67,68,69,71,72,74,75,76,78,79,80,81,82,83,84,86,87,88,89,90,91,93,94,94,94,
 94,94,94,94,94,94,94,94,94,95,97,98,99,100,101,102,104,105,106,108,109,110,112,113,115,116,
 117,119,120,121,123,124,125,126,127]

C @0x1EE0A: [0,1,3,4,5,6,8,9,10,11,13,14,15,16,18,19,20,22,23,24,25,27,28,29,30,32,33,33,33,
 33,33,33,33,33,33,33,34,35,36,37,38,39,40,41,43,44,45,46,47,48,49,50,51,52,53,55,56,57,58,
 59,60,61,62,63,64,65,67,68,69,70,71,72,73,74,75,76,77,79,80,81,82,83,84,85,86,87,88,89,90,
 91,92,93,94,95,95,95,95,95,95,95,95,95,95,96,98,99,100,101,103,104,105,106,108,109,110,112,
 113,114,115,117,118,119,121,122,123,124,126,127]

D @0x1EE8A: [0,2,3,5,6,7,9,10,11,13,14,15,17,17,18,19,20,22,23,24,26,27,28,30,31,32,32,34,35,
 36,38,39,40,42,43,44,46,47,48,48,49,51,52,53,55,56,57,59,60,61,63,64,64,64,64,64,64,64,64,
 64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,65,67,68,69,71,72,73,75,76,77,79,80,
 80,81,82,84,85,86,88,89,90,92,93,94,96,96,97,98,100,101,102,104,105,106,108,109,110,112,112,
 113,114,115,117,118,119,121,122,123,125,126,127]

E @0x1EF0A: [0,1,2,3,5,6,7,8,9,10,11,12,13,15,16,17,18,19,20,21,22,23,25,26,27,28,29,30,31,
 32,33,35,36,37,38,39,40,41,42,43,45,46,47,48,49,50,51,52,53,55,56,57,58,59,60,61,62,63,65,
 66,67,68,69,70,71,72,73,75,76,77,78,79,80,81,82,83,85,86,87,88,89,90,91,92,93,95,96,97,98,
 99,100,101,102,103,105,106,107,108,109,110,111,112,113,115,116,117,118,119,120,121,122,123,
 125,126,127,127,127,127,127,127,127,127,127,127,127,127,127,127]

F @0x1EF8A: [0,2,5,7,10,12,15,17,20,22,25,27,29,32,34,37,39,42,44,47,49,52,54,57,59,62,64,
 67,69,72,74,77,79,82,85,87,90,92,95,97,100,102,105,107,110,112,115,117,120,122,125,128,130,
 133,135,138,140,143,145,148,150,153,156,158,161,163,166,168,171,174,176,179,181,184,186,189,
 192,194,197,199,202,204,207,210,212,215,217,220,223,225,228,230,233,236,238,241,243,246,249,
 251,254,255]
```

A modo de anclas de verificación (`índice → valor`):

| Tabla | 0 | 8 | 16 | 32 | 48 | 64 | 80 | 96 | 112 | 126/101 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| A | 2 | 12 | 22 | 42 | 63 | 64 | 69 | 89 | 110 | 127 |
| B | 0 | 9 | 18 | 38 | 44 | 63 | 83 | 94 | 108 | 126 |
| C | 0 | 10 | 20 | 33 | 47 | 64 | 82 | 95 | 108 | 126 |
| D | 0 | 11 | 20 | 40 | 60 | 64 | 69 | 89 | 109 | 126 |
| E | 0 | 9 | 18 | 36 | 53 | 71 | 89 | 107 | 125 | 127 |
| F | 0 | 20 | 39 | 79 | 120 | 161 | 202 | 243 | — | 255 (índice 101) |

**Estado semántico PROVISIONAL.** Las curvas A–D presentan mesetas en valores `64`/`41`/`33`/`94`
y E satura en `127`; F es casi lineal `0..255`. Son candidatas a tiempo/level de envolvente y a
curva de salida, pero **no hay evidencia de código** que asocie cada tabla con cutoff, resonance o
envolvente concreta. No se debe etiquetar como "cutoff JD-800" sin esa prueba.

### 7.3 Relación con los generadores existentes

`Scripts\extract_and_build_jd800_bank.py` regenera solo las ondas FCE-DPCM desde las tres waveroms de
1 MB; la estructura de tonos/kits se hereda del banco validado. Las LUT de arriba **no se usan** en
ningún generador actual.

## 8. D-70 (ROM `roland_d70_v110_combined.bin`, 131072 B)

### 8.1 Banco de tonos — **PROVISIONAL**

Hipótesis de mayor evidencia:

```
base   = 0x1C550
stride = 0x56 (86 bytes)
count  = 128       (último registro 0x1EFFA)
name   = base + 0x0A, 10 bytes (con al menos una excepción en +0x09)
```

Los 9 primeros nombres son legibles sin ambigüedad; a partir del registro 9 la misma columna deja de
ser ASCII:

```
000 0x1C550 +0A 'A.PIANO 4 '    005 0x1C6FE +0A 'E.ORGAN 1 '
001 0x1C5A6 +0A 'SYN.TRI   '    006 0x1C754 +0A 'EP WAVE   '
002 0x1C5FC +0A 'NOISE 2   '    007 0x1C7AA +0A 'PAN PIPES '
003 0x1C652 +0A 'SYN.SAW 2 '    008 0x1C800 +09 'KSYN.VOX 2'
004 0x1C6A8 +0A 'R.ORGAN   '
```

El escaneo independiente de cadenas imprimibles (`:1c55a`, `:1c5b0`, `:1c606`, `:1c65c`, `:1c6b2`,
`:1c708`, `:1c75e`, `:1c7b4`, `:1c809`) confirma esas posiciones y el desplazamiento del noveno.
El resumen de strides del escaneo global es `[(18,11),(16,10),(86,7),(36,6),…]`: el stride 86 aparece,
pero no domina; por eso la extensión a 128 registros es **PROVISIONAL**.

Hexdump del registro 0 (`0x1C550..0x1C5B6`):

```
0x1c550  40 00 00 00 7F 00 7F 5A 00 0D 41 2E 50 49 41 4E
0x1c560  4F 20 34 20 00 23 2C 34 3A 44 50 5D 65 FF FF FF
0x1c570  09 0A 0B 0C 0D 0E 0F 10 11 FF FF FF 00 00 00 00
0x1c580  00 00 00 41 19 F5 80 04 2D 5E 2C 00 14 00 14 40
0x1c590  73 00 40 40 40 04 24 54 67 48 37 00 00 04 7F 00
0x1c5a0  7F 15 00 11 7F 14 40 00 05 00 7F 00 7F 00 7F 00
```

### 8.2 LUTs candidatas — **CONFIRMADA su existencia; PROVISIONAL su semántica**

| Offset | n | Etiqueta | Primero | Último | Nota |
|---|---:|---|---:|---:|---|
| `0x195A1` | 127 | D70 A | 1 | 127 | identidad desplazada (`i+1`) |
| `0x19620` | 128 | D70 B | 0 | 127 | curva cóncava |
| `0x196A0` | 128 | D70 C | 0 | 127 | muchas mesetas bajas |
| `0x19720` | 128 | D70 D | 0 | 127 | meseta `10..22` al inicio |
| `0x197A0` | 128 | D70 E | 0 | 127 | **identidad exacta** |
| `0x19820` | 128 | D70 F | 0 | 127 | **idéntica a B** |
| `0x198A0` | 128 | D70 G | 0 | 127 | curva convexa |
| `0x19920` | 128 | D70 H | 0 | 127 | mesetas de 4 |
| `0x19C24` | 128 | D70 I | 0 | 252 | escala `~2·i`, no 0..127 |
| `0x1A066` | 112 | D70 J | 110 | 10 | tabla descendente por bloques de 8 |
| `0x1A0E0` | 126 | D70 K | 1 | 127 | curva suave |

Volcados exactos (fuente: `lut_dump2.txt.utf8`):

```
A @0x195A1: [1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,
 31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,
 62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,
 93,94,95,96,97,98,99,100,101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,117,
 118,119,120,121,122,123,124,125,126,127]

B @0x19620: [0,1,1,1,1,2,2,2,3,3,3,4,4,4,5,5,5,6,6,7,7,8,8,8,9,9,10,10,11,11,12,12,13,13,14,
 14,15,15,16,16,17,18,18,19,19,20,21,21,22,23,23,24,25,25,26,27,27,28,29,30,31,31,32,33,34,
 35,36,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,52,53,54,55,56,58,59,60,61,63,64,65,67,
 68,70,71,72,74,75,77,79,80,82,83,85,87,88,90,92,94,96,97,99,101,103,105,107,109,111,114,116,
 118,120,122,125,127]

C @0x196A0: [0,0,0,0,0,0,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,4,4,4,4,4,5,5,5,5,5,5,6,6,6,8,9,
 11,13,14,16,18,19,21,23,25,26,28,30,31,33,35,36,38,40,41,43,45,46,48,50,51,53,55,56,58,60,
 62,63,65,67,68,70,72,73,75,77,78,80,82,83,85,87,88,90,92,94,95,97,99,100,102,104,105,107,
 110,110,111,111,112,112,113,113,114,115,115,116,116,117,117,118,118,119,120,120,121,121,122,
 122,123,123,124,125,125,126,127,127]

D @0x19720: [0,10,10,10,10,11,11,11,12,12,12,13,13,13,14,14,14,15,15,15,16,16,16,17,17,17,18,
 18,18,19,19,19,20,20,20,21,21,21,22,22,22,23,24,25,26,28,29,30,31,33,34,35,36,38,39,40,41,
 43,44,45,46,48,49,50,51,53,54,55,56,58,59,60,61,63,64,65,66,68,69,70,72,74,76,78,80,82,84,
 86,88,90,92,94,96,98,100,102,104,106,108,110,112,114,116,118,120,123,123,123,123,123,123,
 124,124,124,124,124,125,125,125,125,125,125,126,126,126,126,127,127]

E @0x197A0: identity 0..127  (tabla completa en lut_dump2.txt.utf8)

F @0x19820: idéntica a B (misma secuencia de 128 bytes)

G @0x198A0: [0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,2,3,3,3,3,3,
 3,4,4,4,4,4,5,5,5,5,5,6,6,6,6,7,7,7,8,8,8,9,9,10,10,10,11,11,12,12,13,13,14,14,15,16,
 16,17,18,18,19,20,21,21,22,23,24,25,26,27,28,29,31,32,33,34,36,37,39,40,42,43,45,47,49,
 51,53,55,57,59,62,64,66,69,72,75,77,80,84,87,90,94,97,101,105,109,114,118,123,127]

H @0x19920: [0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,6,6,6,6,7,7,7,7,8,8,8,8,9,9,
 9,9,10,10,10,10,11,11,11,11,12,14,16,18,20,22,25,27,29,31,33,35,38,40,42,44,46,48,51,53,
 55,57,59,61,64,66,68,70,72,74,77,79,81,83,85,87,90,92,94,96,98,100,103,103,104,104,105,
 106,106,107,108,108,109,110,110,111,112,112,113,114,114,115,115,116,117,117,118,119,119,
 120,121,121,122,123,123,124,125,125,126,127]

I @0x19C24: [0,2,4,6,8,9,11,13,15,17,19,21,23,25,26,28,30,32,34,36,38,40,42,44,45,47,49,51,
 53,55,57,59,61,63,65,67,69,71,72,74,76,78,80,82,84,86,88,90,92,94,96,98,100,102,104,106,
 108,110,112,114,116,118,120,122,123,125,127,129,131,133,135,137,139,141,143,145,147,149,
 151,153,155,158,160,162,164,166,168,170,172,174,176,178,180,182,184,186,188,190,192,194,
 196,198,200,202,204,206,208,211,213,215,217,219,221,223,225,227,229,231,233,235,238,240,
 242,244,246,248,250,252]

J @0x1A066: [110×8, 105×8, 100×8, 95×8, 90×8, 85×8, 80×8, 75×8, 65×8, 45×8, 40×4, 35×12,
 10×16]
   = [110,110,110,110,110,110,110,110,105,105,105,105,105,105,105,105,100,100,100,100,100,
      100,100,100,95,95,95,95,95,95,95,95,90,90,90,90,90,90,90,90,85,85,85,85,85,85,85,85,
      80,80,80,80,80,80,80,80,75,75,75,75,75,75,75,75,65,65,65,65,65,65,65,65,45,45,45,45,
      45,45,45,45,40,40,40,40,35,35,35,35,35,35,35,35,35,35,35,35,10,10,10,10,10,10,10,10,
      10,10,10,10,10,10,10,10]

K @0x1A0E0: [1,1,2,3,3,4,4,5,6,6,7,7,8,9,9,10,10,11,12,12,13,13,14,15,15,16,16,17,18,18,
 19,19,20,21,21,22,22,23,24,24,25,25,26,27,27,28,28,29,30,30,31,32,33,34,34,35,36,37,38,
 38,39,40,41,42,42,43,44,45,46,46,47,48,49,50,50,51,52,53,54,54,55,56,57,58,58,59,60,61,
 62,62,63,64,65,66,66,67,68,69,70,72,74,76,78,80,82,84,86,89,91,93,95,97,99,101,103,105,
 108,110,112,114,116,118,120,122,124,127]
```

Nota: la tabla J es descendente y la D70 I alcanza 252, así que **no son todas curvas de
0..127**; cualquier implementación debe respetar `n` y el rango reales.

## 9. U-110 (ROM `roland_u110_pgm_(15179960).bin`, 65536 B)

### 9.1 Banco de 64 patches — **CONFIRMADO**

```
base  = 0xE000
stride = 0x80 (128 bytes)
name  = base + 0x04, 10 bytes ASCII
count = 64       (último: 0x0FF80)
```

Nombres verificados:

```
00 'Ac.Piano  '   03 'Wide Piano'   06 'E.Piano   '   09 'Hard E.P  '
01 'Brt Piano '   04 'Double A.P'   07 'Double E.P'   16 '12str A.G '
02 'ff Piano  '   05 'Dtun Piano'   08 'Detune E.P'   32 'E.Organ   '
48 'Drums     '
```

Hexdump del patch 0 (`0x0E000..0x0E080`) completo en `patch_detail.txt.utf8`; cabecera y primer
partial:

```
0x0e000  00 00 00 00 41 63 2E 50 69 61 6E 6F 20 20 15 07
0x0e010  07 07 07 00 00 01 20 00 7F 7F 0F 88 40 40 86 08
0x0e020  32 40 20 00 00 01 21 00 7F 7F 0F 88 40 40 86 C8
```

El stride contiene **cuatro bloques de 0x10 bytes** a `+0x10`, `+0x20`, `+0x30`, `+0x40`
(`… 00 01 20 00 7F 7F 0F 88 40 40 86 08/32 40 20 …`), siete bloques en total hasta `+0x70`.
El diff patch0→patch1 confirma que `+0x15`, `+0x25`, `+0x35`, `+0x45`, `+0x55`, `+0x65` cambian
de `01/00` a `02` y `+0x21/31/41/51/61/71` de `0x40` a `0x50`: patrón de partial/estructura.

### 9.2 LUTs candidatas — **CONFIRMADA su existencia; PROVISIONAL su semántica**

Rachas monótonas en la región `0xAAC7..0xB1C6`:

| Offset | n | Etiqueta | Primero | Último | Nota |
|---|---:|---|---:|---:|---|
| `0xAAC7` | 127 | U110 A | 176 | 255 | meseta inicial 176×5 |
| `0xAB46` | 128 | U110 B | 0 | 255 | `0` en índice 0, luego 176… |
| `0xABC6` | 128 | U110 C | 0 | 255 | meseta 208×12 |
| `0xAC46` | 128 | U110 D | 0 | 239 | satura en 239 |
| `0xAD01` | 70 | U110 E | 225 | 0 | **descendente**, termina en 0 |
| `0xAD47` | 127 | U110 F | 176 | 255 | meseta inicial 176×5 |
| `0xADC6` | 75 | U110 G | 0 | 226 | truncada |
| `0xAE47` | 72 | U110 H | 208 | 226 | truncada |
| `0xAEC7` | 127 | U110 I | 143 | 255 | arranque rápido |
| `0xAF46` | 128 | U110 J | 0 | 255 | `0,38,47,54,59,…` |
| `0xAFC6` | 256 | U110 K | 1 | 127 | 256 entradas |
| `0xB0C6` | 256 | U110 L | 0 | 127 | 256 entradas, 48 ceros iniciales |

Valores exactos de las más representativas:

```
A @0xAAC7: [176,176,176,176,176,177,177,177,178,178,179,180,181,181,182,183,184,185,186,187,
 189,190,191,192,193,194,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,209,
 210,211,211,212,213,213,214,215,216,216,217,218,219,220,221,221,222,223,224,224,225,225,226,
 226,227,227,228,228,229,229,230,230,231,232,232,233,233,234,235,235,236,236,237,238,238,239,
 240,240,240,241,241,241,242,242,242,243,243,243,244,244,245,245,245,246,246,247,247,247,248,
 248,249,249,250,250,250,251,251,252,252,253,253,254,254,255]

E @0xAD01 (70 entradas): [225,225,224,224,223,222,221,220,219,218,217,216,216,215,214,213,
 212,211,211,210,209,208,208,207,205,204,203,201,200,199,198,197,195,194,193,192,191,189,
 187,185,184,182,180,179,177,176,173,171,168,166,163,161,159,155,152,148,145,141,136,131,
 127,120,113,100,83,80,48,0,0,0]

I @0xAEC7: [143,159,167,175,179,183,187,191,193,195,197,199,201,203,205,207,208,209,210,
 211,212,213,214,215,216,217,218,219,220,221,222,223,224,224,225,225,226,226,227,227,228,
 228,228,229,229,230,230,231,231,232,232,233,233,234,234,235,235,236,236,237,237,238,238,
 239,239,240,240,240,240,241,241,241,241,242,242,242,242,243,243,243,243,244,244,244,244,
 244,245,245,245,245,246,246,246,246,247,247,247,247,248,248,248,248,249,249,249,249,250,
 250,250,250,251,251,251,251,252,252,252,252,253,253,253,253,254,254,254,254,255]

J @0xAF46: [0,38,47,54,59,64,69,73,77,80,84,87,90,93,96,99,101,104,107,109,111,114,116,
 118,120,123,125,127,129,131,133,135,136,138,140,142,144,145,147,149,151,152,154,155,157,
 159,160,162,163,165,166,168,169,171,172,174,175,176,178,179,181,182,183,185,186,187,189,
 190,191,192,194,195,196,197,199,200,201,202,204,205,206,207,208,209,211,212,213,214,215,
 216,217,218,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,
 239,240,241,242,243,244,245,246,247,248,249,250,251,252,253,254,255]
```

Las tablas B, C, D, F, G, H, K y L están volcadas por completo en `lut_dump2.txt.utf8`, secciones
`=== U110 @0x… ===` (incluidas las 256 entradas de K y L).

## 10. U-220 (ROM `roland_u220_pgm_v1-02_(15209245_LH530847).bin`, 131072 B)

### 10.1 Región de patches — **PROVISIONAL**

```
base  = 0x10000
stride hipotético = 0xF0 (240 bytes)
name  = base + 0x50, 16 bytes
```

Solo dos nombres son legibles con esa hipótesis:

```
patches[0] @0x10000 +0x50 → 'Acoust PianoY. '  (el byte 0x1004F es 0x70 'p': 'pAcoust PianoY.')
patches[1] @0x100F0 +0x50 → 'HIGHLANDER      '
patches[2] @0x101E0        → ASCII no legible
…
0x13CA0 → 'U MIGHT BE THE 1'
0x13CC0 → 'U MIGHT BE THE 1'
```

Hexdump de `0x10140..0x10230` en `u220_scan.txt.utf8`: el nombre `HIGHLANDER` aparece **dos veces**
(`0x10140` y `0x10160`) y el resto de la región es `FF`. Eso descarta una lectura simple de 128
patches de 0xF0 B: la estructura interna de la PGM ROM del U-220 sigue sin resolverse. **No se debe
generar un banco U-220 desde esta hipótesis.**

### 10.2 Tablas U-110 reencontradas en U-220 — **CONFIRMADO**

La región `0x19000..0x19700` es byte-idéntica en v1.00, v1.01 y v1.02 (SHA1
`59696b608ce202bcc4c58368132eacc0010b8a59`). Correspondencia con las tablas U-110:

| U-110 | Offset U-110 | Offset U-220 | n | Nota |
|---|---:|---:|---:|---|
| A | `0xAAC7` | `0x19001` | 127 | `0x19000` = `0x00` previo |
| B | `0xAB46` | `0x19080` | 128 | — |
| C | `0xABC6` | `0x19100` | 128 | — |
| D | `0xAC46` | `0x19180` | 128 | — |
| E | `0xAD01` | `0x1923B` | 70 | descendente, termina en 0 |
| F | `0xAD47` | `0x19281` | 127 | — |
| G | `0xADC6` | `0x19300` | 75 | — |
| H | `0xAE47` | `0x19381` | 72 | — |
| J | `0xAF46` | `0x19400` | 128 | — |
| K | `0xAFC6` | `0x19480` | 256 | — |
| L | `0xB0C6` | `0x19580` | 256 | — |
| I | `0xAEC7` | `0x19681` | 127 | `0x19680` = `0x00` previo |

Es una relocalización de la misma familia de LUTs, no una revisión de valores.

---

# PARTE 3 — Familia LA32: LUTs físicas y soporte del motor

> Esta sección transcribe la evidencia de `la32_family_luts.md` (informe autoritativo, 2026-11-23),
> contrastada con `rom_analyze1.out` … `rom_analyze6.out` y con el estado actual del código leído.
> Las ROMs y LUTs son las mismas; la valoración del motor en §18 se ha actualizado porque el código
> ha avanzado desde aquel informe (9 perfiles y 13 flags declarados, 5 flags consumidos).

## 11. ROMs de control autenticadas contra Munt

Ocho ROMs de control coinciden byte a byte con la base de datos `ROMInfo.cpp`:

| Munt id | SHA1 verificado | Tamaño |
|---|---|---:|
| `ctrl_mt32_1_04` | `5a5cb5a77d7d55ee69657c2f870416daed52dea7` | 65536 |
| `ctrl_mt32_1_05` | `e17a3a6d265bf1fa150312061134293d2b58288c` | 65536 |
| `ctrl_mt32_1_06` | `a553481f4e2794c10cfe597fef154eef0d8257de` | 65536 |
| `ctrl_mt32_1_07` | `b083518fffb7f66b03c23b7eb4f868e62dc5a987` | 65536 |
| `ctrl_mt32_bluer` | `7b8c2a5ddb42fd0732e2f22b3340dcf5360edf92` | 65536 |
| `ctrl_cm32l_1_00` | `73683d585cd6948cc19547942ca0e14a0319456d` | 65536 |
| `ctrl_cm32l_1_02` | `a439fbb390da38cada95a7cbb1d6ca199cd66ef8` | 65536 |
| `ctrl_cm32ln_1_00` | `dc1c5b1b90a4646d00f7daf3679733c7badc7077` | 65536 |

PCM verificadas: `pcm_mt32_l` (`3a1e19b0…`, 256 KB), `pcm_mt32_h` (`2cadb99d…`, 256 KB),
`pcm_cm32l` (`289cc298…`, 1 MB), `pcm_cm32l_h` (`3ad889fd…`, 512 KB), `pcm_mt32` (`f6b1eebc…`, 512 KB).
D-110/D-10/GR-50 **no están en `ROMInfo.cpp`**: sus mapas se infieren por patrones y comparación.

## 12. `ControlROMMap`: offsets reales

Estructura de 24 campos (`Structures.h:204-230`), valores de `Synth.cpp:111-122`:

| ROM | featureSet | pcmTable | pcmCount | timbreA mapa/base/comp | timbreB mapa/base/comp | timbreR mapa/count | rhythmSettings/count |
|---|---|---|---:|---|---|---|---|
| MT-32 1.04 | OLD_ELDER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x73A6`/85 |
| MT-32 1.05 | OLD_ELDER | `0x3000` | 128 | igual | igual | `0x3200`/30 | `0x7414`/85 |
| MT-32 1.06 | OLD_LATER | `0x3000` | 128 | igual | igual | `0x3200`/30 | `0x7414`/85 |
| MT-32 1.07 | OLD_LATER | `0x3000` | 128 | igual | igual | `0x3200`/30 | `0x73FE`/85 |
| Blue Ridge | OLD_LATER | `0x3000` | 128 | igual | igual | `0x3200`/30 | `0x741C`/85 |
| MT-32 2.03/2.04/2.06/2.07 | NEW | `0x8100` | 128 | `0x8000`/`0x8000`/sí | `0x8080`/`0x8000`/sí | `0x8500`/64 | `0x8580`/85 |
| CM-32L 1.00/1.02 | NEW | `0x8100` | 256 | igual | igual | `0x8500`/64 | `0x8580`/85 |
| CM-32LN 1.00 | CM32LN | `0x8100` | 256 | igual | igual | `0x8500`/64 | `0x8580`/85 |

Campos adicionales verificados: CM-32L v1.02 → reserve `0x4F93`, pan `0x4FAE`, program `0x4F9C`,
rhythmMx `0x48CB`, patchMx `0x48CF`, systemMx `0x48E8`, timbreMx `0x48FF`, soundGroups `0x5A96` (19),
startup `0x1EE7`, sysexError `0x4047`. MT-32 1.07 → reserve `0x57B1`, pan `0x57CC`, program `0x57BA`,
rhythmMx `0x523C`, patchMx `0x5248`, systemMx `0x5258`, timbreMx `0x51F4`, soundGroups `0x70B0` (19),
startup `0x217A`, sysexError `0x4B92`.

Verificación empírica: MT-32 `pos` máx. `0x3F` → `0x3F800`, `len` máx. `0x8000`, `maxEnd = 0x40000`
(256 KB), **66/128** waves con loop. CM-32L/CM-32LN `pos` máx. `0x7F` → `0x7F800`, `maxEnd =
0x80000` (512 KB dentro de un PCM ROM de 1 MB), **135/256** con loop.

## 13. Tabla PCM: 4 bytes (**CONFIRMADO**)

```c
struct ControlROMPCMStruct { Bit8u pos, len, pitchLSB, pitchMSB; };
```

```
sampleAddr = pos * 0x800
sampleLen  = 0x800 << ((len & 0x70) >> 4)     // 0x800 .. 0x8000
looped     = (len & 0x80) != 0
pitch      = pitchLSB | (pitchMSB << 8)
```

Ejemplos reales del IC12 del D-110 (entradas 0..6):

| # | pos | len | lenExp | longitud | loop | pitch |
|---:|---:|---|---:|---:|---|---:|
| 0 | 96 | `0x10` | 1 | 4096 | no | 20480 |
| 1 | 110 | `0x00` | 0 | 2048 | no | 20480 |
| 2 | 68 | `0x20` | 2 | 8192 | no | 20480 |
| 3 | 32 | `0x20` | 2 | 8192 | no | 20480 |
| 4 | 40 | `0x20` | 2 | 8192 | no | 20480 |
| 5 | 36 | `0x20` | 2 | 8192 | no | 20480 |
| 6 | 64 | `0x20` | 2 | 8192 | no | 18085 |

`len` **no es un contador de bytes**: usarlo directamente provoca desbordamiento.

Validación de generadores from-ROM existentes (no se han regenerado):

| Banco | waves | `mt32RomPitch` vs ROM |
|---|---:|---|
| `Roland_CM32L_V102.abdbank` | 256 | **256/256** (y 256/256 vs CM-32L v1.00) |
| `Roland_D110_V110.abdbank` | 256 | **256/256** vs IC12 |

No hay generadores para MT-32 ni D-50 (decisión previa registrada).

## 14. Bancos de timbres de 246 bytes

`TimbreParam` = `CommonParam` (10 B, `name[10]`) + 4 × `PartialParam` (59 B) =
`10 + 4·59 = 246` B. `PartialParam` = WG 8 + PEnv 13 + LFO 3 + TVF 18 + TVA 17.
Common `+12` = `partialMute` (bits 0..3), `+13` = `structureType` (0..12 en MT-32).

- MT-32 1.04–1.07 / Blue Ridge: **sin comprimir**, 246 B por timbre en `mapA[i]+0x0000` y
  `mapB[i]+0x4000`. Mapa A `0x8000..0x8080` (64 punteros LE), mapa B `0xC000..0xC080`.
- MT-32 2.x / CM-32L / CM-32LN: **comprimidos** en `mapX[i]+0x8000`; los parciales muteados se
  omiten y se reconstruyen copiando el anterior (`Synth.cpp:698-747`). Mapa A `0x8000..0x8080`,
  B `0x8080..0x8100`, R `0x8500..0x8580`. Primer timbre A de CM-32L en `0x3000`:
  `41 63 6f 75 50 69 61 6e 6f 31 01 05 0f 00 24 32 …` = `"AcouPiano1"`, structure `1`, mute `0x0f`.
- Rhythm Setup: 85 entradas de **4 bytes** (`0x8580` CM-32L, `0x73FE` MT-32 1.07, `0x741C` Blue).
  Valores por defecto: CM-32L `[127,0,7,0]`, MT-32 1.07 `[127,100,7,2]`.

### 14.1 RA-50

- `roland_ra50_cm32l_v100.BIN` es **byte-idéntico** a `ctrl_cm32l_1_00.rom` (0 diferencias).
- CM-32L v1.00 vs v1.02: 15 924 bytes distintos, pero **0 diferencias** en PCM table
  (`0x8100..0x9100`), mapas A/B/R y Rhythm Setup; los 192 timbres (64+64+64) decodifican
  byte-idénticos. Cambia código/mensajes (`"** Roland"` vs `"****  Rol"`), no timbres ni ondas.
  → RA-50 ≡ CM-32L v1.00 ≡ v1.02 para síntesis.

### 14.2 D-110 / D-10 / GR-50

- **D-110 IC12** (128 KB): 256 nombres de 8 B en `0x100` y 256 descriptores de 4 B en `0x900`,
  misma codificación que CM-32L. `BsDrum1`, `Snare 1`, `Shot 10`, `JamLp 34`, …. `pos` 0..127,
  `addr` máx. `0x80000` (512 KB) → IC8+IC7. **144/256** waves con loop. Comparación con CM-32L
  v1.02: solo **2/256 `pos`, 37/256 `lenByte`, 83/256 `pitch`** idénticos → banco distinto.
- **D-110 OS** (32 KB, v1.06/1.10/1.13): contiene la LUT LA32 y cadenas de test, pero **no** mapas
  de timbres de 246 B ni tablas de 128/256 waves (`0x8000`, `0x8500` fuera del ROM). Los nombres del
  banco PENDING vienen de la plantilla curada. v1.06 vs 1.10: 26 411 bytes distintos; 1.10 vs 1.13:
  14 364. **Las 5 LUTs están en los mismos offsets con los mismos valores en las tres versiones.**
- `r15179879.ic6.bin` (32 KB) es ROM de datos (coeficientes de reverb/filtro), no timbres.
- **D-10 v1.02 vs v1.06**: ~25.8 KB de diferencias por EPROM; con interleave **B odd / A even**
  aparecen las LUTs en `0xCCBD`, `0xCD54`, `0xCD74`, `0xD1E3`, `0xD2E3`.
- **GR-50 v1.13 vs v1.14**: 3 bytes (A) y 4 bytes (B) de diferencia; con interleave **A even / B odd**
  las LUTs están en `0x92A2`, `0x92C2`, `0x94CC`, `0x95CC`.

## 15. LUTs físicas localizadas (tabla maestra)

| LUT (Munt) | Longitud | MT-32 1.04/1.07/Blue | CM-32L 1.00/1.02/CM-32LN | D-110 OS | GR-50 (interleaved) | D-10 (B+A) |
|---|---:|---|---|---|---|---|
| `levelToAmpSubtraction` | 101 | `0x1471` | `0x1471` | `0x1471` | `0x95CC` | `0xD2E3` |
| `envLogarithmicTime` | 256 | `0x1371` | `0x1371` | `0x1371` | `0x94CC` | `0xD1E3` |
| `pulseWidth100To255` | 101 | `0x128C` | `0x128C` | `0x128C` | — | `0xCCBD` |
| `keyfollowMult21` | 17 | `0x662A`/`0x6630` | `0x16F8` | `0x16F8` | `0x92A2` | `0xCD54` |
| `biasLevelToAmpSubtractionCoeff` | 13 | `0x664A`/`0x6650` | `0x1718` | `0x1718` | `0x92C2` | `0xCD74` |
| `masterVolToAmpSubtraction[101]` | 101 | `0x6748` (1.06/1.07), `0x674E` (Blue); **ausente en 1.04/1.05** | variante clamp en `0x3CB0`/`0x3CDA`/`0x3C46` | — | — | — |
| `biasLevelToBiasMult` | 15 | patrón con signo en `0x663B`/`0x6641` | `0x1709` | — | — | — |
| `resAmpDecayFactors[8]` | 8 | no aparece como patrón literal | no aparece como patrón literal | — | — | — |

Notas:

- `keyfollowMult21` y `biasLevelToAmpSubtractionCoeff` pasan de `0x66xx` en MT-32 antiguo a
  `0x16xx` en CM-32L/D-110 → reorganización de ROM, no cambio de valores.
- `resAmpDecayFactors` coincide con `kDecayFactors = {31,16,12,8,5,3,2,1}` del motor, aunque no
  aparece como secuencia literal de 8 bytes.
- Región `0x1200..0x1800`: CM-32L y D-110 difieren **solo en 7 posiciones** (`0x17C0..0x17D8`, 4 B
  por entrada), con valores `+17` (CM-32L `0x20100000` → D-110 `0x20100011`). Única diferencia LUT
  conocida entre ambos.
- `mt32_ctrl_2_04/06/07.rom` son volcados de 128 KB no canónicos (segunda mitad idéntica, SHA1
  `c5f37f46…`).

## 16. `ControlROMFeatureSet`: 13 flags

| # | Flag | OLD_ELDER | OLD_LATER | NEW | CM32LN |
|---:|---|---|---|---|---|
| 1 | `quirkBasePitchOverflow` | 1 | 1 | 0 | 0 |
| 2 | `quirkPitchEnvelopeOverflow` | 1 | 1 | 0 | 0 |
| 3 | `quirkRingModulationNoMix` | 1 | 1 | 0 | 0 |
| 4 | `quirkTVAZeroEnvLevels` | 1 | 1 | 0 | 0 |
| 5 | `quirkPanMult` | 1 | 1 | 0 | 0 |
| 6 | `quirkKeyShift` | 1 | 1 | 0 | 0 |
| 7 | `quirkTVFBaseCutoffLimit` | 1 | 1 | 0 | 0 |
| 8 | `quirkFastPitchChanges` | 0 | 0 | 0 | **1** |
| 9 | `quirkDisplayCustomMessagePriority` | 1 | **0** | 0 | 0 |
| 10 | `oldMT32DisplayFeatures` | 1 | 1 | 0 | 0 |
| 11 | `newGenNoteCancellation` | 0 | 0 | 0 | 0 |
| 12 | `defaultReverbMT32Compatible` | 1 | 1 | 0 | 0 |
| 13 | `oldMT32AnalogLPF` | 1 | 1 | 0 | 0 |

OLD_ELDER vs OLD_LATER solo difieren en el flag 9. CM32LN no hereda los quirks antiguos; añade el
flag 8. `defaultReverbMT32Compatible` y `oldMT32AnalogLPF` son dependientes de hardware.

## 17. Reverb

Munt `BReverbModel.cpp`: 4 modos (`REVERB_MODE_0..3`: room / hall / plate / tap-delay) × 2 juegos de
coeficientes (`getMT32Settings()` vs `getCM32L_LAPCSettings()`). Mode 3 tiene realimentación de
16 000 muestras. Peines del mode 0: MT-32 `{706, 2349, 2839, 3632}` vs CM-32L
`{576, 2040, 2752, 3629}` (ya con `PROCESS_DELAY=1`).

`roland_ra50_pgm_v100.BIN` contiene en `0x6502`:

```
REVERB type     1 = Room
Room 1      2 = Room 2
Hall 1      4 = Hall 2
Plate 1     6 = Plate 2
Delay 1     8 = Delay 2
```

→ **8 programas = 4 topologías × 2 variantes**, no 8 algoritmos distintos.

## 18. Estado del motor `LinearArithmetic` y verificación actual

> **Importante:** esta sección se ha reescrito contra el **código leído ahora**, no contra el estado
> descrito en `la32_family_luts.md`. Aquel informe describe una versión anterior del motor: desde
> entonces se han añadido los 9 perfiles y la estructura de features. Las ROMs y LUTs de las partes
> 1–3 no cambian; lo que cambia es la valoración de lo que el motor ya cubre.

### 18.1 Perfiles y features (estado actual)

`La50Types.h:9-20` define **9 perfiles**, no dos:

```c++
enum class LaModelProfile : std::uint8_t {
    kD50 = 0, kMt32D110 = 1, kMt32Old = 2, kMt32Later = 3, kCm32Ln = 4,
    kRa50 = 5, kD110 = 6, kD10 = 7, kGr50 = 8
};
```

`LaControlRomFeatures` (`La50Types.h:25-41`) contiene `pcmCount` y **los 13 flags** de
`ControlROMFeatureSet` documentados en §16. `getLaModelFeatures()` (`:43-53`) los rellena así:

| Perfil | pcmCount | Flags en `true` |
|---|---:|---|
| `kD50` | 100 | `quirkKeyShift` |
| `kMt32Old` | 128 | `quirkBasePitchOverflow`, `quirkPitchEnvelopeOverflow`, `quirkRingModulationNoMix`, `quirkTVAZeroEnvLevels`, `quirkPanMult`, `quirkKeyShift`, `quirkTVFBaseCutoffLimit`, `quirkDisplayCustomMessagePriority`, `oldMT32DisplayFeatures`, `defaultReverbMT32Compatible`, `oldMT32AnalogLPF` (11) |
| `kMt32Later` | 128 | igual que Old salvo `quirkDisplayCustomMessagePriority` (10) |
| `kCm32Ln` | 256 | solo `quirkFastPitchChanges` |
| `kMt32D110`, `kRa50`, `kD110`, `kD10`, `kGr50` | 256 | **ninguno** (valores por defecto) |

`getPreferredBankIdForProfile()` (`:55-61`): D-50 → `roland_d50`; MT-32 Old/Later →
`roland_mt32_v107`; D-110/D-10/GR-50 → `roland_d110_v110`; CM-32L/CM-32LN/RA-50 →
`roland_cm32l_v102`.

### 18.2 Flags realmente consumidos en el DSP

De los 13 flags declarados, **solo 5 se leen** en el motor (`grep` en todo
`ABDShared\Code\SynthEngines\LinearArithmetic\`):

| Flag | Uso real |
|---|---|
| `quirkBasePitchOverflow` | `La50Voice.cpp:93-98` (wrap del word de pitch de MT-32 antiguo) |
| `quirkKeyShift` | `La50Voice.cpp:80` (`keyRel60` solo suma `tone.keyShift` si el flag está activo) |
| `quirkTVFBaseCutoffLimit` | `La50Partials.cpp:82-85` (`baseCv_ <= 64.5 → 103.5`) |
| `quirkTVAZeroEnvLevels` | `La50Envelope.cpp:115-119` (recorta segmentos TVA con niveles 0) |
| `quirkFastPitchChanges` | `La50LfoAndPitchEnv.cpp:62,71,167` (`mt32DurationSec(..., fastMcu)`) |

Además, `pcmCount` se usa en `La50Voice.cpp:104` (máscara `& 0x7F` cuando es 128) y en
`La50SoundEngine.cpp:54` (módulo al resolver `w_%04d`).

**Los 8 flags restantes están declarados y valorados pero nunca se consultan:**
`quirkPitchEnvelopeOverflow`, `quirkRingModulationNoMix`, `quirkPanMult`,
`quirkDisplayCustomMessagePriority`, `oldMT32DisplayFeatures`, `newGenNoteCancellation`,
`defaultReverbMT32Compatible`, `oldMT32AnalogLPF`. Por tanto MT-32 Old/Later, CM-32LN, RA-50,
D-10 y GR-50 **todavía no pueden ser byte-exactos**, aunque el esqueleto de perfiles ya exista.

### 18.3 Otros cambios verificados

- `La50SoundEngine.cpp:41-46`: `setModelProfile()` ahora cambia `patch_.profile` **y** el bank id
  preferido (antes solo el bank id). `resolveWave()` (`:50-63`) aplica `pcmCount` y tiene fallback
  a `roland_cm32l_v102`, `roland_d110_v110` y `roland_mt32_v107`.
- `La50Envelope.cpp:39,61,97`: `isMt = isLa32Profile(profile)` (ya no compara con un único perfil).
- `La50Voice.cpp:262-263`: el anillo usa `wrapLa32RingInput()` con ±1.0, pero no hay variante
  `quirkRingModulationNoMix`.
- `La50SoundEngine.cpp:76`: `reverb.setParameters(patch_.reverbType, 100, revBal)` sigue usando
  **32 programas genéricos** (`reverbType` 0..31 en `La50Types.h:239`); no hay conmutación entre los
  coeficientes MT-32 y CM-32L de Munt ni los 8 programas de RA-50 (§17).
- `La50Partials.cpp:47-49,66`: la compensación –1 octava de `waveform==1` y el TVF `c+78` se aplican
  a **todos** los perfiles LA32; el límite `min(baseCv_, 216 − (16/12)(midiNote−60))` de `:86` sigue
  aplicándose a todos (en Munt es un quirk de MT-32 antiguo).
- `La50PcmPartial.cpp:31,35-45,57-62`: con muestra real se usa `La50PcmSampleView` del wave pool
  (loop según el banco); el fallback procedural `proceduralSample()` sigue leyendo
  `kD50PcmLooped[]` para `pcmIndex_ < 100`. No existe una ruta que lea en tiempo real el
  descriptor PCM de 4 bytes de la ROM (`§13`).

**Actualización de los dos `DIFIERE` históricos (verificación en lectura del estado actual):**

| Pendiente declarado en `la32_family_luts.md` | Estado observado ahora |
|---|---|
| `La50Partials.cpp:95-96` — factor `64/109` en profundidad TVF | **Ya no aparece.** El código actual calcula `biasUnits = 109 − envSens + ((vel127*envSens)>>6)`, lo limita a `0..255` y usa `effDepth = (tvfEnvDepth * biasUnits) >> 6` (`La50Partials.cpp:52-59`). Las líneas 94-95 contienen ahora `kDecayFactors` / `resDecayF_`. |
| `La50Voice.cpp:25-31` — wrap de anillo ±0.5 | **Ya no aparece.** `wrapLa32RingInput()` hace `if (x < -1.0f) return x + 2.0f; if (x > 1.0f) return x - 2.0f;` (con guard `if (!isMt32) return x;`), es decir ±1.0 para LA32, coincidente con Munt. |

### 18.4 Laguna que queda

| Hardware | Estado en el motor | Lo que falta |
|---|---|---|
| MT-32 Old 1.04/1.05 | perfil + 11 flags declarados; 4 consumidos en DSP | 7 flags sin consultar (pitch-env overflow, ring-no-mix, pan mult, display priority/display features, reverb MT-32, LPF analógico); masterVol LUT ausente en 1.04; bank id `roland_mt32_v107` (no un volcado 1.04/1.05) |
| MT-32 Later 1.06/1.07/Blue | ídem salvo `quirkDisplayCustomMessagePriority` | masterVol LUT `0x6748`/`0x674E` no implementada; reverb/LPF sin conmutación |
| CM-32L v1.00/v1.02 / RA-50 | perfiles `kMt32D110`/`kRa50`; bank from-ROM y waves correctos; RA-50 ≡ CM-32L en síntesis (§14.1) | feature set NEW sin flags propios; 8 programas de reverb RA-50 no modelados; bank id RA-50 no distintivo |
| CM-32LN / LAPC-N | perfil `kCm32Ln` con `quirkFastPitchChanges=1` | los otros quirks NEW/CM32LN no se consultan; bank id compartido con CM-32L |
| D-110 1.06/1.10/1.13 | perfil `kD110`, banco from-ROM con pitch 256/256 | features todas en `false`; LUT `0x17C0..0x17D8` (+17) no modelada; tabla IC12 distinta; 8 modos de reverb |
| D-10 / GR-50 | perfiles `kD10`/`kGr50`, bank id `roland_d110_v110` | ROMs entrelazadas y offsets de LUT §15 sin cablear; features en `false`; GR-50 1.13≡1.14 salvo 3–4 bytes |

## 19. Qué NO cambiar

- Los bancos `PENDING/*.fromrom.abdbank` validan 256/256 pitches; no requieren regeneración por esta
  auditoría.
- Las LUTs del motor marcadas `EXACTO` en la auditoría previa (`kLfoRateInc`, `kLfoFadeStep`,
  `kKeyfollow`, `kEnvLaw`, `kTvaBiasCurve`, `kPEnvLevel`, `kPEnvTicks`, tablas MT-32 TVF/level y
  `kMt32LevelToAmpSub`) coinciden con los patrones físicos de §15.
- No se han promovido bancos PENDING, no se han generado nuevos `.fromrom.abdbank` y no se ha tocado
  `StructuredRomplerEngine`.

---

## 20. Resumen para el futuro modo exacto de chip

| Chip / familia | Datos ROM verificados | Bloqueo para modo exacto |
|---|---|---|
| SC-55 / SCB-55 / SCC-1 | descriptor `0xD8`, kit `0x48C`, LUTs §5 | Falta decodificación del cálculo TVF (`126·N−1` no está en LUT); el generador solo emite `cutoffHzOverride: 16000` para kits |
| JD-800 | 64 patches `0x21670`/`0x17E`, LUT A–F | Semántica de LUT PROVISIONAL; los tonos se heredan del banco curado |
| D-70 | 128 registros candidatos `0x1C550`/`0x56`, LUT A–K | Solo 9 nombres legibles; extensión a 128 y significado PROVISIONAL |
| U-110 | 64 patches `0xE000`/`0x80`, LUT A–L | Estructura de partial no resuelta del todo; el banco curado aún es la autoridad de presets |
| U-220 | LUTs `0x19000..0x19700` idénticas en 3 versiones | stride/nombre de patches sin resolver; **no generar** |
| LA32 (MT-32/CM-32L/RA-50/D-110/D-10/GR-50) | mapas, PCM 4 B, LUTs físicas y 13 flags documentados | Motor ya con 9 perfiles y 13 flags declarados, pero solo 5 flags consumidos en DSP; reverb sigue genérica (32 programas) y D-10/GR-50/D-110 no tienen features propias (§18) |

## 21. Verificación de solo lectura

- Se han escrito **únicamente** este informe y copias temporales de volcados en
  `C:\Users\ajaba\AppData\Local\Temp\opencode\` (fuera del repositorio).
- No se ha tocado ningún motor, generador, `.cpp`, `.h`, banco activo ni `PENDING`.
- No se han creado commits ni pushes; el estado previo de `git status` (modificaciones y archivos sin
  seguimiento preexistentes) se conserva, con la única adición de este archivo.


---

## Nota de actualización y estado aplicado en el código (2026-11-24)

- **§18.2–§18.4 (`LinearArithmetic`):** actualizado tras el informe inicial. En el código actual se consumen en DSP **10 flags + `pcmCount`** (incluidos `quirkPitchEnvelopeOverflow`, `quirkRingModulationNoMix`, `quirkPanMult`, `defaultReverbMT32Compatible` y `oldMT32AnalogLPF`, además de los 5 iniciales).
- **Reverb y cutoff TVF:** `DspRolandBossReverb.h` conmuta entre `kBossModesMt32` y `kBossModes` (más escala wet `0.68f` en LA32 NEW), `La50SoundEngine.cpp` añade `kRa50RevProg[8]` (`Room 1/2, Hall 1/2, Plate 1/2, Delay 1/2` @ `0x6502`) para `kRa50`/D-110/D-10/GR-50, y `La50Partials.cpp` restringe `ceilCv = 216 - (16/12)*(midiNote-60)` a `D-50` y `quirkTVFBaseCutoffLimit` (`255.0f` en LA32 modernos). Revisar en `La50Types.h` si `quirkKeyShift = true` en toda la familia coincide con Munt `TVP.cpp` para perfiles NEW.
- **Apartados `PROVISIONAL` de Partes 1–2 (D-70, U-110, U-220/U-20, JD-800):** su estado estructural se cerró posteriormente en `rom_jv_mc303_u20_audit.md` (§2, §3 y §7), descartando la hipótesis de 128 registros en D-70 y el stride `0xF0` en U-220.

### REVISIÓN 2026-11-24 (auditoría frente al código y las ROMs en disco)

El guion "Revisar ... si `quirkKeyShift = true` coincide con Munt" queda **resuelto en el sentido negativo**; el resto del cuerpo histórico se conserva, pero estas correcciones prevalecen donde haya contradicción:

- **`quirkKeyShift` (RESUELTO: NO coincide con el comportamiento NEW de Munt según la referencia externa consultada):** `La50Types.h:47-51` lo deja en `true` en los cuatro brazos de `getLaModelFeatures()`: D-50, MT-32 OLD/LATER, CM-32LN y el `default` (kMt32D110/kRa50/kD110/kD10/kGr50). `La50Voice.cpp:80` solo suma `tone.keyShift` cuando el flag es `true`. La referencia Munt citada en el cuerpo (`Synth.cpp`, `Part.cpp:385-403`, `TVP.cpp:105`) indica lo contrario para NEW/CM32LN (flag `false` en `Synth`, shift aplicado en `Part`), por lo que **el motor propio omite el keyShift en esos perfiles**; corregir la rama NEW replica la semántica de `Part.cpp`, no solo invertir el flag. Lado Munt verificado en disco: `_RESOURCES\roland\D-50\github\munt-master\mt32emu\src\Synth.cpp:84,99`, `Part.cpp:385-404` y `TVP.cpp:105-107`; lado propio confirmado en `La50Types.h:47-51`.
- **`newGenNoteCancellation` (§16):** `La50Types.h:38,47-51` lo mantiene en `false` en todos los perfiles, mientras la referencia Munt lo da `true` en NEW y CM32LN. Sigue sin consumo en DSP; añadirlo a la lista de 3 flags no consultados (`quirkDisplayCustomMessagePriority`, `oldMT32DisplayFeatures`, `newGenNoteCancellation`).
- **Polaridad de `quirkTVAZeroEnvLevels` (§18.2):** `La50Envelope.cpp:115` recorta los segmentos TVA con niveles 0 cuando el flag es **`false`** (`if (isMt && !features.quirkTVAZeroEnvLevels && ...)`); el cuerpo decía lo contrario.
- **Transcripciones de LUT corregidas (§7.2/§8.2 y §4):** JD-800 LUT A `@0x1ED0B`: añadir `64` en el índice 75 (la tabla publicada tenía 126 bytes, no 127); JD-800 LUT B `@0x1ED8A`: añadir `41` en el índice 46 y `94` en el 101 (126, no 128); D-70 J `@0x1A066`: es `40×5` y `35×11`, no `40×4`/`35×12` (falta un `40` en el índice 84; longitud 112 correcta). El bloque RA-50 de §17 es semánticamente correcto pero **no un volcado byte-exacto** de `roland_ra50_pgm_v100.BIN@0x6502` (espacios y saltos reformateados).
- **`TimbreParam` MT-32 (§14) y hexdump (§3):** la estructura real es `Common 14 B` (`name[10]`, structures en `+10/+11`, `partialMute` en `+12`, `noSustain` en `+13`) `+ 4 × Partial 58 B` (PEnv 12 B), total 246 B por compensación; el cuerpo decía `10 + 59` y `+13 = structureType`. Las secuencias del hexdump de `ins[0]` están desalineadas: aparecen en `+0x4E`, `+0x67`, `+0x80`, `+0xB4` (no `+0x4C`, `+0x60`, `+0x7E`, `+0x98`); los punteros narrados `+0x22` y `+0x7E` sí son correctos.
- **Conteo de flags (cuerpo §18.1/§18.2):** donde diga "solo 5 flags leídos" o "4 consumidos", leer **10 flags + `pcmCount`** (`pcmCount` en `La50Voice.cpp:94` y `La50SoundEngine.cpp:54`). La tabla de perfiles debe incluir `quirkKeyShift` también en `kCm32Ln` y en el `default`.
- **§20:** D-70 = 9 registros reales (no 128); U-220/U-20 = stride `0xF0` descartado sin sustituto confirmado; SC-55 `126·N−1` y la semántica funcional de todas las LUTs siguen **PROVISIONAL**. Los codecs JS/C++ y P0/P1/P2 pertenecen a `ui_midi_params_audit.md`: P0 y P1 completados, P2 parcial; no alteran las conclusiones de este informe.
- **Matiz sobre `kRa50RevProg` (revisión cruzada):** los 8 nombres de la ROM RA-50 están confirmados, pero la asignación de destinos **no** es correcta: `DspRolandBossReverb.h:15` declara `Hall = 0, Room = 1`, de modo que `Room 1/2 → 6/7` y `Hall 1/2 → 0/2` invierten la topología en 4 de 8 entradas. Detalle y mapa alternativo en `la32_family_luts.md`, corrección 7. No se ha editado código.
