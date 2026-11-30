# ROMs de la familia LA32: mapas PCM, bancos de timbres, LUTs y soporte del motor `LinearArithmetic`

> **Estado:** análisis solo lectura. No se ha modificado ningún `.cpp`, `.h`, banco activo ni motor.
> **Fecha:** 2026-11-23. **Único archivo de salida:** este documento.
> **Fuentes examinadas (todas leídas de disco):** los ZIP de ROM listados en §1 y el código Munt en
> `D:\desarrollos\ABDSynths\_RESOURCES\roland\D-50\github\munt-master\mt32emu\src\`
> (`ROMInfo.cpp`, `Synth.cpp`, `Structures.h`, `Tables.cpp`, `TVP.cpp`, `LA32FloatWaveGenerator.cpp`, `BReverbModel.cpp`).
> **Motor contrastado:** `D:\desarrollos\ABDSynths\ABDShared\Code\SynthEngines\LinearArithmetic\`.

---

## 1. Inventario verificado y autenticidad

Las ROMs se extrajeron a un directorio temporal de solo lectura y se verificaron por SHA1 contra
la base de datos de Munt (`ROMInfo.cpp`). **Las 8 ROMs de control MT-32/CM-32L coinciden byte a byte
con los SHA1 publicados**:

| Munt id | SHA1 (verificado) | Tamaño |
|---|---|---|
| `ctrl_mt32_1_04` | `5a5cb5a77d7d55ee69657c2f870416daed52dea7` | 65536 |
| `ctrl_mt32_1_05` | `e17a3a6d265bf1fa150312061134293d2b58288c` | 65536 |
| `ctrl_mt32_1_06` | `a553481f4e2794c10cfe597fef154eef0d8257de` | 65536 |
| `ctrl_mt32_1_07` | `b083518fffb7f66b03c23b7eb4f868e62dc5a987` | 65536 |
| `ctrl_mt32_bluer` | `7b8c2a5ddb42fd0732e2f22b3340dcf5360edf92` | 65536 |
| `ctrl_cm32l_1_00` | `73683d585cd6948cc19547942ca0e14a0319456d` | 65536 |
| `ctrl_cm32l_1_02` | `a439fbb390da38cada95a7cbb1d6ca199cd66ef8` | 65536 |
| `ctrl_cm32ln_1_00` | `dc1c5b1b90a4646d00f7daf3679733c7badc7077` | 65536 |

ROMs PCM verificadas: `pcm_mt32_l` (`3a1e19b0…`, 256 KB), `pcm_mt32_h` (`2cadb99d…`, 256 KB),
`pcm_cm32l` (`289cc298…`, 1 MB), `pcm_cm32l_h` (`3ad889fd…`, 512 KB), `pcm_mt32` (`f6b1eebc…`, 512 KB).

ZIPs de origen (todos existentes y leídos):

- `…\roland\mt32\MT-32_and_CM-32L_MAME-Versioned_ROM_files..zip`
- `…\roland\mt32\MT-32_v1.07_legacy_ROM_files (1).zip` (el nombre sin `(1)` no existe en disco)
- `…\roland\mc jv xv\Roland MT32 (various OS _ extra ROMs.zip`
- `…\roland\mc jv xv\roland_ra50.zip`
- `…\roland\mc jv xv\Roland D110 (v1.06, v1.10 OS _ extra ROMs).zip`
- `…\roland\mc jv xv\Roland D-110 (1.13).zip`
- `…\roland\mc jv xv\Roland D-10_OSv1.06.BIN.zip`
- `…\roland\mc jv xv\Roland D-10 EPROM Firmware v1.02.zip`
- `…\roland\mc jv xv\Roland GR-50 v1.14.zip`
- `…\roland\mc jv xv\Roland GR-50.zip`

D-110/D-10/GR-50 **no aparecen en `ROMInfo.cpp` de Munt**: sus mapas se infieren por patrones de bytes
y por comparación con CM-32L, tal como se indica en cada apartado.

---

## 2. `ControlROMMap`: offsets reales por ROM

Estructura Munt (`Structures.h:204-230`), 24 campos. Los valores siguientes son los de
`Synth.cpp:111-122`, contrastados con los bytes de las ROMs extraídas.

| ROM | featureSet | pcmTable | pcmCount | timbreA map/base/comp | timbreB map/base/comp | timbreR map/count | rhythmSettings/count |
|---|---|---|---|---|---|---|---|
| mt32 1.04 | OLD_ELDER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x73A6`/85 |
| mt32 1.05 | OLD_ELDER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x7414`/85 |
| mt32 1.06 | OLD_LATER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x7414`/85 |
| mt32 1.07 | OLD_LATER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x73FE`/85 |
| Blue Ridge | OLD_LATER | `0x3000` | 128 | `0x8000`/`0x0000`/no | `0xC000`/`0x4000`/no | `0x3200`/30 | `0x741C`/85 |
| mt32 2.03/2.04/2.06/2.07 | NEW | `0x8100` | 128 | `0x8000`/`0x8000`/sí | `0x8080`/`0x8000`/sí | `0x8500`/64 | `0x8580`/85 |
| cm32l 1.00 / 1.02 | NEW | `0x8100` | 256 | `0x8000`/`0x8000`/sí | `0x8080`/`0x8000`/sí | `0x8500`/64 | `0x8580`/85 |
| cm32ln 1.00 | CM32LN | `0x8100` | 256 | `0x8000`/`0x8000`/sí | `0x8080`/`0x8000`/sí | `0x8500`/64 | `0x8580`/85 |

Campos restantes del mapa (reserve/pan/program/rhythmMx/…/startup) se leen directamente de
`Synth.cpp:111-122`; por ejemplo CM-32L v1.02: reserve `0x4F93`, pan `0x4FAE`, program `0x4F9C`,
rhythmMx `0x48CB`, patchMx `0x48CF`, systemMx `0x48E8`, timbreMx `0x48FF`, soundGroups `0x5A96` (19),
startup `0x1EE7`, sysexError `0x4047`. MT-32 v1.07: reserve `0x57B1`, pan `0x57CC`, program `0x57BA`,
rhythmMx `0x523C`, patchMx `0x5248`, systemMx `0x5258`, timbreMx `0x51F4`, soundGroups `0x70B0` (19),
startup `0x217A`, sysexError `0x4B92`.

Verificación empírica de los mapas en las ROMs:

- MT-32 (128 waves): `pos` máximo `0x3F` → dirección `0x3F800`, `len` máx. `0x8000`,
  `maxEnd = 0x40000` = exactamente 256 KB de muestra (PCM L+H). **66/128** waves con `loop` activo.
- CM-32L/CM-32LN (256 waves): `pos` máximo `0x7F` → `0x7F800`, `len` máx. `0x8000`,
  `maxEnd = 0x80000` = exactamente 512 KB de muestras dentro del PCM ROM de 1 MB.
  **135/256** waves con `loop` activo.
- Nombres de timbre A leídos en `mapA[0]+base`: `AcouPiano1`, `AcouPiano2`, `AcouPiano3`, `ElecPiano1`
  en todas las ROMs. Timbre B: `Acou Bass1`, `Acou Bass2`, `Elec Bass1`, `Elec Bass2`.
  Rhythm: 30 entradas en MT-32 (`Acou BD`, `Acou SD`, `Acou HiTom`, … , `Cabasa`, `Quijada`, `OpenHiHat2`)
  y 64 en CM-32L (`…`, `Stream`, `Bubble`, `OFF`).

---

## 3. Tabla PCM: codificación de 4 bytes

`ControlROMPCMStruct` (`Structures.h:232-237`):

```c
struct ControlROMPCMStruct { Bit8u pos, len, pitchLSB, pitchMSB; };
```

Decodificación (Munt `Synth.cpp:initPCMList`):

```
sampleAddr = pos * 0x800                       // pos: 0..127 (MT-32) o 0..255 (CM-32L/D-110)
sampleLen  = 0x800 << ((len & 0x70) >> 4)      // 0x800 .. 0x8000
looped     = (len & 0x80) != 0
pitch      = pitchLSB | (pitchMSB << 8)        // 13246..28945 en D-110, ~20480 típico
```

Ejemplos reales del IC12 del D-110 (entradas 0..6):

| # | pos | len | lenExp | longitud | loop | pitch |
|---|---|---|---|---|---|---|
| 0 | 96 | `0x10` | 1 | 4096 | no | 20480 |
| 1 | 110 | `0x00` | 0 | 2048 | no | 20480 |
| 2 | 68 | `0x20` | 2 | 8192 | no | 20480 |
| 3 | 32 | `0x20` | 2 | 8192 | no | 20480 |
| 4 | 40 | `0x20` | 2 | 8192 | no | 20480 |
| 5 | 36 | `0x20` | 2 | 8192 | no | 20480 |
| 6 | 64 | `0x20` | 2 | 8192 | no | 18085 |

**Longitudes y loop son logarithms: `len` no es un contador de muestras**, es `0x800<<exp` con el bit
de loop en `0x80`. Un generador que trate `len` como bytes o como `len*0x800` produce DESBORDAMIENTO.

### 3.1 Validación de los generadores from-ROM existentes

Los bancos `WebUI/public/banks/PENDING/*.fromrom.abdbank` se generaron con esta codificación:

| Banco | waves | `mt32RomPitch` coincide con la ROM |
|---|---|---|
| `Roland_CM32L_V102.abdbank` | 256 | **256/256** (también 256/256 vs CM-32L v1.00) |
| `Roland_D110_V110.abdbank` | 256 | **256/256** vs IC12 |

No hay generadores para MT-32 ni D-50: sus tablas son subconjuntos/variantes ya cubiertas por
CM-32L y por el banco curado respectivo (decisión registrada en el resumen de trabajo).

---

## 4. Bancos de timbres de 246 bytes

`TimbreParam` = `CommonParam` (10 B: `name[10]`) + 4 × `PartialParam` (59 B) =
`10 + 4·59 = 246` bytes. `PartialParam` = WG 8 + PEnv 13 + LFO 3 + TVF 18 + TVA 17.
El byte 12 del common es `partialMute` (bits 0..3); el byte 13 es `structureType` (0..12 en MT-32).

- **MT-32 1.04–1.07 / Blue Ridge:** timbres **sin comprimir**, 246 B por entrada; se leen en
  `mapA[i]+0x0000` y `mapB[i]+0x4000`. El mapa A ocupa `0x8000..0x8080` (128 B, 64 punteros
  little-endian); el mapa B `0xC000..0xC080`.
- **MT-32 2.x / CM-32L / CM-32LN:** timbres **comprimidos** en `mapX[i]+0x8000`. Los parciales
  muteados se omiten en ROM y se reconstruyen copiando el parcial anterior (`Synth.cpp:698-747`).
  Mapa A `0x8000..0x8080`, mapa B `0x8080..0x8100`, mapa R `0x8500..0x8580` (64 × 2 B).
  Verificado: el primer timbre A de CM-32L en `0x3000` comienza
  `41 63 6f 75 50 69 61 6e 6f 31 01 05 0f 00 24 32 …` = `"AcouPiano1"`, structure `1`, mute `0x0f`.
- **Rhythm Setup:** 85 entradas de **4 bytes** en `rhythmSettings` (`0x8580` en CM-32L,
  `0x73FE` en MT-32 1.07, `0x741C` en Blue Ridge). Valores por defecto verificados:
  CM-32L `[127,0,7,0]`, MT-32 1.07 `[127,100,7,2]` (el byte 1 difiere: `panpot`/`level` según modelo).

### 4.1 RA-50 vs CM-32L v1.02

- `roland_ra50_cm32l_v100.BIN` es **BYTE-IDENTICAL** a `ctrl_cm32l_1_00.rom` (SHA1
  `73683d585c…`, 65536 B, 0 diferencias). RA-50 usa exactamente el control ROM CM-32L v1.00.
- CM-32L **v1.00 vs v1.02**: 15 924 bytes diferentes, concentrados en `0x900..0x8100` (datos de
  muestra/común) y `0x3000..0x8000` (área de timbres). **Pero** los campos que afectan a la
  síntesis son idénticos:
  - PCM table `0x8100..0x9100`: 0 diferencias (pos, len, pitch idénticos en 256/256).
  - Mapas A/B/R y Rhythm Setup: 0 diferencias.
  - Los 192 timbres (A+B+R) **decodifican byte-idénticos** tras descomprimir: 64/64, 64/64, 64/64.
  → La revisión v1.02 cambia código/datos internos (p. ej. mensajes de arranque: `"** Roland"` vs
    `"****  Rol"`) y posiblemente calibraciones, **no los timbres ni las ondas**. Para el motor,
    CM-32L v1.00 ≡ v1.02 ≡ RA-50 en timbres/PCM.

### 4.2 D-110 / D-10 / GR-50

- **D-110 IC12** (`r15179873-lh5310-97.ic12.bin`, 128 KB): 256 nombres de 8 B en `0x100` y
  256 descriptores de 4 B en `0x900`, con la **misma codificación** que CM-32L. Nombres:
  `BsDrum1`, `BsDrum2`, `Snare 1`… `Shot 10`… `JamLp 34`. Rango de `pos` 0..127,
  `addr` máximo `0x80000` = 512 KB → **IC8+IC7 (2 × 512 KB)** son el PCM ROM del D-110.
  144/256 waves con loop. El golpe de comparación con CM-32L v1.02: solo
  **2/256 `pos`, 37/256 `lenByte`, 83/256 `pitch`** idénticos → son bancos de ondas distintos,
  no una copia.
- **D-110 OS** (`d-110.v1.06.ic19.bin`, `d-110.v1.10.ic19.bin`, `Roland_D-110_(1.13)_[27C256].bin`,
  32 KB cada uno): contiene la LUT LA32 y cadenas de test (`"D-110 TEST MODE analog out test"`,
  `"Acou Piano Right"`, `"Tom+Reverb Centr"`, `"D/A Msb Adjust"`). **No contiene mapas de timbres
  de 246 B ni tablas de 128/256 waves** a los offsets de CM-32L (`0x8000`, `0x8500` están fuera
  del ROM). Los nombres del banco PENDING `Roland_D110_V110.abdbank` (`AcouPiano1`, …) provienen
  de la plantilla curada, no de un volcado de timbres del IC19 disponible.
- Versiones de D-110: 1.06 vs 1.10 difieren en 26 411 bytes (código); 1.10 vs 1.13 en 14 364.
  **Las 5 LUTs LA32 están en los mismos offsets y con los mismos valores en 1.06, 1.10 y 1.13.**
- `r15179879.ic6.bin` (32 KB) es un ROM de datos (no OS): sus primeros bytes
  `FB 13 3F 07 00 17 00 17 …` y su rango de valores (163 únicos) encajan con coeficientes
  de reverb/filtro, **no** con timbres de 246 B ni con descriptores PCM.
- **D-10 v1.02 vs v1.06**: ~25.8 KB de diferencias en cada EPROM (A y B). Con interleave
  **B odd / A even** (B en byte par, A en impar) aparecen las LUTs LA32 en
  `0xCCBD` (pulse), `0xCD54` (kf21), `0xCD74` (biasAmp), `0xD1E3` (envLog), `0xD2E3` (levelToAmp).
  Con el orden inverso no aparecen → el bus de datos del D-10 es **B=en parity, A=odd** en este par.
- **GR-50 v1.13 vs v1.14**: solo **3 bytes** (A) y **4 bytes** (B) de diferencia → revisión de
  versión/checksum. Con interleave A even/B odd las LUTs están en `0x92A2`, `0x92C2`, `0x94CC`,
  `0x95CC` (idénticas en 1.13 y 1.14). Cada EPROM es de 64 KB; el interleaved de 128 KB.

---

## 5. LUTs físicas localizadas

Se buscaron los patrones byte-exactos de `Tables.cpp` en cada control ROM. Resultados:

| LUT (Munt) | Longitud | MT-32 1.04/1.07/Blue | CM-32L 1.00/1.02/CM-32LN | D-110 OS | GR-50 (interleaved) | D-10 (interleaved B+A) |
|---|---|---|---|---|---|---|
| `levelToAmpSubtraction` | 101 | `0x1471` | `0x1471` | `0x1471` | `0x95CC` | `0xD2E3` |
| `envLogarithmicTime` | 256 | `0x1371` | `0x1371` | `0x1371` | `0x94CC` | `0xD1E3` |
| `pulseWidth100To255` | 101 | `0x128C` | `0x128C` | `0x128C` | — | `0xCCBD` |
| `keyfollowMult21` | 17 | `0x662A`/`0x6630` | `0x16F8` | `0x16F8` | `0x92A2` | `0xCD54` |
| `biasLevelToAmpSubtractionCoeff` | 13 | `0x664A`/`0x6650` | `0x1718` | `0x1718` | `0x92C2` | `0xCD74` |
| `masterVolToAmpSubtraction[101]` | 101 | `0x6748` (1.06/1.07), `0x674E` (Blue); **ausente en 1.04/1.05** | variante clamp en `0x3CB0`/`0x3CDA`/`0x3C46` | — | — | — |
| `biasLevelToBiasMult` (15) | 15 | patrón con signo en `0x663B`/`0x6641` | `0x1709` | — | — | — |
| `resAmpDecayFactors[8]` | 8 | no encontrado como patrón literal | no encontrado como patrón literal | — | — | — |

Notas:

- `keyfollowMult21` y `biasLevelToAmpSubtractionCoeff` están en la zona alta `0x66xx` en MT-32
  antiguo y en la zona baja `0x16xx` en CM-32L/D-110 → **reorganización de la ROM entre generaciones**,
  no cambios de valores.
- `resAmpDecayFactors` se implementa en el motor como `kDecayFactors = {31,16,12,8,5,3,2,1}`
  (`La50Partials.cpp:89`), coincidente con la referencia Munt, aunque no aparece como secuencia
  literal de 8 bytes en las ROMs (probablemente se lee con otro stride o se interpola en código).
- Región `0x1200..0x1800`: CM-32L y D-110 difieren **solo en 7 posiciones** (`0x17C0..0x17D8`,
  4 bytes por entrada), con valores desplazados en `+17` (p. ej. CM-32L `0x20100000`,
  D-110 `0x20100011`). CM-32L 1.00 ≡ 1.02 y D-110 1.06 ≡ 1.10 ≡ 1.13 en esa región.
  Es la única diferencia LUT conocida entre CM-32L y D-110.
- Los archivos `mt32_ctrl_2_04/06/07.rom` son volcados de 128 KB: la **segunda mitad es idéntica**
  en los tres (SHA1 `c5f37f46…`) y la primera mitad de `2_06`/`2_07` coincide con los primeros
  256 bytes de `cm32l_ctrl_1_02.rom`. No son ROMs de control de 64 KB canónicas; se tratan como
  volcados combinados no identificados por Munt.

---

## 6. `ControlROMFeatureSet`: los 13 flags reales

`Structures.h:186-202` declara **13 bits**, no 8:

| # | Flag | OLD_ELDER | OLD_LATER | NEW (MT-32 2.x/CM-32L) | CM32LN |
|---|---|---|---|---|---|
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

Puntos críticos que suelen omitirse:

- `OLD_MT32_ELDER` (1.04/1.05) vs `OLD_MT32_LATER` (1.06/1.07/Blue Ridge) **no son iguales**:
  el único flag que cambia es `quirkDisplayCustomMessagePriority` (1 → 0). Los otros 7 quirks
  clásicos están activos en ambos.
- `CM32LN_COMPATIBLE` **no hereda** los quirks antiguos; añade únicamente
  `quirkFastPitchChanges = true`.
- `defaultReverbMT32Compatible` y `oldMT32AnalogLPF` son dependientes de hardware, no de revisión
  de ROM dentro de una misma generación.

---

## 7. Reverb: 4 topologías × 2 variantes

Munt `BReverbModel.cpp` implementa **4 modos** (`REVERB_MODE_0..3`: room / hall / plate /
tap-delay) y dos juegos de coeficientes seleccionados por `mt32CompatibleModel`
(`getMT32Settings()` vs `getCM32L_LAPCSettings()`). En mode 3 hay un retardo de realimentación de
16 000 muestras y un retardo adicional; en mode 0 los peines son:
MT-32 `{706, 2349, 2839, 3632}` vs CM-32L `{576, 2040, 2752, 3629}` (ya con `PROCESS_DELAY=1`).

La PGM ROM de RA-50 (`roland_ra50_pgm_v100.BIN`) contiene en `0x6502`:

```
REVERB type     1 = Room
Room 1      2 = Room 2
Hall 1      4 = Hall 2
Plate 1     6 = Plate 2
Delay 1     8 = Delay 2
```

→ **8 programas** = 4 topologías × 2 variantes de tiempo/nivel. Es la misma familia de 4 modos
de Munt con parametrización extendida (no 8 algoritmos distintos).

---

## 8. Lo que falta en el motor C++ `LinearArithmetic`

El motor tiene **un único perfil** (`La50Types.h:9-13`):

```c++
enum class LaModelProfile : std::uint8_t {
    kD50 = 0,
    kMt32D110 = 1   // "MT-32 / CM-32L / D-110"
};
```

Ese único perfil agrupa 6 hardware distintos con comportamientos incompatibles. Inventario por archivo:

### 8.1 `La50Types.h`
- No existe `LaModelProfile::kMt32Old`, `kMt32Later`, `kBlueRidge`, `kCM32L`, `kRA50`,
  `kD110`, `kD10`, `kGR50`, `kCM32LN`.
- No hay campo `ControlROMFeatureSet` ni bits para los 13 flags de §6. `quirkFastPitchChanges`,
  `quirkRingModulationNoMix`, `quirkTVAZeroEnvLevels`, `quirkPanMult`, `quirkKeyShift`,
  `quirkTVFBaseCutoffLimit`, `quirkBasePitchOverflow`, `quirkPitchEnvelopeOverflow` no existen.
- `reverbType` es `uint8_t 0..31` (`La50Types.h:191`) sin semántica de modo ni de juego de
  coeficientes MT-32 vs CM-32L.
- `pcmWave` es `0..255` y el codec Sysex ya codifica el bit de banco (`s[4] & 2` → +128,
  `La50SysexCodec.cpp:177`), pero el comentario de `La50Types.h:109` dice `0..99 (D-50) o 0..255
  (MT-32)` → **D-110 queda documentado como "MT-32"**, sin distinción de banco de ondas.

### 8.2 `La50SoundEngine.cpp`
- `resolveWave()` (`:51-59`) solo conoce los bancos `roland_cm32l_v102`, `roland_mt32_v107`,
  `roland_d110_v110`. No hay entrada para `roland_mt32_v104/v105/v106`, Blue Ridge, RA-50,
  D-10 ni GR-50. El nombre de wave es `w_%04d` con índice directo en perfil MT-32.
- `setModelProfile()` (`:41-46`) solo conmuta el bank id entre `roland_d50` y `roland_cm32l_v102`;
  **no conmuta quirks, reverb, rango de PCM (128 vs 256) ni LUT de master volume**.
- `kernel_->reverb.setParameters(patch_.reverbType, 100, revBal)` (`:76`) pasa un entero 0..31 a
  `DspRolandBossReverb`, que implementa 32 programas *genéricos* Hall/Room/Plate/Gate/… con
  coeficientes propios. **No son los coeficientes de Munt** ni los 8 programas de RA-50/D-110.
  No existe el flag `mt32CompatibleModel` para elegir `getMT32Settings()` vs `getCM32L_LAPCSettings()`.

### 8.3 `La50Partials.cpp`
- `noteOn()` (`:47-48`) aplica la compensación de –1 octava para `waveform==1` en todo perfil
  MT-32/D-110. Es correcto para la familia, pero no distingue el quirk
  `quirkBasePitchOverflow` (MT-32 Old) del comportamiento CM-32L.
- `tvfEnvDepth` y la sensibilidad de velocidad (`:53-60`): el motor calcula
  `velUnits = 109 + vel127·envSens/64 − envSens` y aplica `effDepth = depth·biasUnits>>6` (`:95-96`).
  **DIFIERE** de `d5_voice.h:286-299` / `munt/TVF.cpp:141-153`, donde la profundidad se deriva
  directamente del byte `bias` sin el factor `64/109` intermedio. El resultado es una desviación
  sistemática en la profundidad TVF dependiente de velocity; ya detectada en la auditoría previa.
- La línea 81 aplica `min(baseCv_, 216 − (16/12)(midiNote−60))`. Ese límite corresponde al quirk
  `quirkTVFBaseCutoffLimit` de MT-32 **antiguo**; aquí se aplica también a CM-32L/D-110, donde
  Munt lo desactiva.
- `resAmp_`/`kDecayFactors` (`:85-90`) son las LUTs correctas, pero no hay variante de
  `quirkRingModulationNoMix`.

### 8.4 `La50PcmPartial.cpp`
- `pcmIndex_` se limita a `0..255` (`:25`) y `looped` se decide con `kD50PcmLooped[]` para
  `pcmIndex < 100` y `true` en caso contrario (`:61`, `:76-78`). Para MT-32/CM-32L/D-110 el bit de
  loop **viene del byte `len` de la ROM** (`(len & 0x80)!=0`, §3); el motor lo ignora salvo en el
  view de wave del banco. El banco from-ROM sí conserva `looped`, pero la ruta de fallback
  procedural usa la tabla D-50.
- No hay manejo explícito de los 128 vs 256 waveforms ni de la longitud `0x800<<exp`: el motor
  confía enteramente en `sample_.frameCount`. Para RA-50/D-10/GR-50 no hay banco de ondas.
- No implementa el `pitch` de la ROM como `pitchMSB:pitchLSB`; usa `sample_.rootKey/fineTuneCents`.
  Los waves generados ya llevan el pitch aplicado, por lo que el resultado es correcto para los
  bancos PENDING, pero no existe la ruta genérica desde descriptores ROM.

### 8.5 `La50Envelope.cpp`
- Conmuta `isMt = (profile == kMt32D110)` en `:39`, `:61`, `:97`. No distingue
  `quirkPitchEnvelopeOverflow` ni `quirkTVAZeroEnvLevels`, ambos activos solo en MT-32 Old.
- No aplica `quirkFastPitchChanges` (true solo en CM-32LN).

### 8.6 `La50Voice.cpp`
- `wrapLa32RingInput()` (`:25-31`) envuelve a **±0.5** (`x+1` / `x−1`), mientras Munt
  `produceDistortedSample()` (`LA32FloatWaveGenerator.cpp:361-368,387`) envuelve a **±1.0**
  (`x+2` / `x−2`) sobre muestras normalizadas al rango 14-bit antes del factor 0.25. Con la
  normalización propia del motor, el umbral correcto sería ±1.0; **el ±0.5 actual distorsiona
  el doble de pronto**. Es el segundo `DIFIERE` pendiente de la auditoría anterior.
- El anillo (`:255-257`) no implementa `quirkRingModulationNoMix` (MT-32 Old: la ruta `mixed`
  de Munt no suma el master). Tampoco el flag `newGenNoteCancellation`.
- `keyRel60 = (midiNote−60) + tone.keyShift` (`:80`) aplica keyShift siempre; en Munt está
  gobernado por `quirkKeyShift` (solo MT-32 Old).

### 8.7 Resumen de gaps por hardware

| Hardware | Estado en el motor | Lo que falta |
|---|---|---|
| **MT-32 Old (1.04/1.05)** | parcial –1 oct y TVF `c+78` | 7 quirks de `OLD_MT32_ELDER`, reverb MT-32 compatible, LPF analógico, masterVol LUT (1.04 no la trae), 128 waves, bank id, rhythm 30, `quirkDisplayCustomMessagePriority=1` |
| **MT-32 Later (1.06/1.07/Blue Ridge)** | parcial | Igual que Old salvo `quirkDisplayCustomMessagePriority=0`; masterVol LUT `0x6748`/`0x674E` no implementada; reverb/LPF aún MT-32 |
| **CM-32L v1.00/v1.02 / RA-50** | banco from-ROM y waves correctos | Flag `NEW` (ningún quirk antiguo), reverb CM-32L (otra curva de peines), 8 programas RA-50, bank id RA-50, descompresión de timbres 246 B desde ROM |
| **CM-32LN / LAPC-N** | no soportado | `quirkFastPitchChanges=1`, perfil propio y bank id |
| **D-110 (1.06/1.10/1.13)** | banco from-ROM con pitch 256/256 y bit de banco en Sysex | LUT `0x17C0..0x17D8` (+17), tabla IC12 distinta (solo 2/256 pos iguales que CM-32L), 8 modos de reverb, perfil separado, wave bank D-110 |
| **D-10 / GR-50** | no soportado | ROMs de 16-bit entrelazadas (B+A en D-10, A+B en GR-50), offsets de LUT §5, bank id y perfil propios; GR-50 1.13≡1.14 salvo 3–4 bytes |

---

## 9. Corolario: qué NO cambiar

- Los bancos `PENDING/*.fromrom.abdbank` ya validan 256/256 pitches contra sus ROMs; no requieren
  regeneración por este análisis.
- Las LUTs del motor marcadas `EXACTO` en la auditoría previa (`kLfoRateInc`, `kLfoFadeStep`,
  `kKeyfollow`, `kEnvLaw`, `kTvaBiasCurve`, `kPEnvLevel`, `kPEnvTicks`, tablas MT-32 TVF/level y
  `kMt32LevelToAmpSub`) coinciden con los patrones físicos localizados en §5.
- Los únicos `DIFIERE` confirmados por este informe son los ya conocidos:
  1. `La50Partials.cpp:95-96` (profundidad TVF `64/109` vs `bias` directo).
  2. `La50Voice.cpp:25-31` (wrap de anillo ±0.5 vs ±1.0 de Munt).
  y se añade uno nuevo de cobertura: **el motor no modela ninguno de los 13 flags de
  `ControlROMFeatureSet`**, por lo que MT-32 Old, CM-32LN, RA-50, D-10 y GR-50 no pueden ser
  byte-exactos aunque sus bancos de ondas lo sean.


---

## Nota de actualización y estado aplicado en el código (2026-11-24)

La §8 ("Lo que falta en el motor C++ `LinearArithmetic`") quedó superada por la implementación actual verificada:

- **`La50Types.h`:** ya define los **9 perfiles** `LaModelProfile` (`kD50`, `kMt32D110`, `kMt32Old`, `kMt32Later`, `kCm32Ln`, `kRa50`, `kD110`, `kD10`, `kGr50`) y los **13 flags** de `LaControlRomFeatures` (`getLaModelFeatures()`).
- **Flags y quirks consumidos activamente en DSP (10 flags + `pcmCount`):**
  1. `quirkBasePitchOverflow` (`La50Voice.cpp`)
  2. `quirkPitchEnvelopeOverflow` (`La50Voice.cpp`)
  3. `quirkRingModulationNoMix` (`La50Voice.cpp`)
  4. `quirkTVAZeroEnvLevels` (`La50Envelope.cpp`)
  5. `quirkPanMult` (`La50Voice.cpp`)
  6. `quirkKeyShift` (`La50Voice.cpp`) — **punto a revisar:** en `La50Types.h` actualmente se dejó `quirkKeyShift = true` en todos los perfiles para permitir `tone.keyShift` en toda la familia; contrastar contra `TVP.cpp` de Munt si los modelos NEW deben ignorar `keyShift`.
  7. `quirkTVFBaseCutoffLimit` (`La50Partials.cpp`): además del suelo `<= 64.5 -> 103.5`, el techo `ceilCv = 216 - (16/12)*(midiNote - 60)` queda restringido a `kD50` y perfiles con `quirkTVFBaseCutoffLimit` (los LA32 modernos suben hasta `255.0f`).
  8. `quirkFastPitchChanges` (`La50LfoAndPitchEnv.cpp`)
  9. `defaultReverbMT32Compatible` (`La50SoundEngine.cpp` + `DspRolandBossReverb.h`): conmuta coeficientes `kBossModesMt32` vs `kBossModes` de Munt y aplica escala wet `0.68f` en LA32 NEW. Además, `La50SoundEngine.cpp` mapea los 8 programas de reverb verificados de RA-50/D-110 (`roland_ra50_pgm_v100.BIN @ 0x6502`) vía `kRa50RevProg[8]` cuando `reverbType < 8`.
  10. `oldMT32AnalogLPF` (`La50SoundEngine.cpp`: tap `-0.17f` vs `-0.24f`).
- **Pendiente sin consultar en DSP:** `quirkDisplayCustomMessagePriority`, `oldMT32DisplayFeatures` (ambos de display/LCD, no de audio) y `newGenNoteCancellation`; sigue pendiente una ruta desde descriptores crudos de ROM para D-10/GR-50/RA-50 en `resolveWave()` más allá de los bancos `.abdbank` cargados en `WavePool`.
- **Codec y UI:** `La50SysexCodec.cpp` / `La50ParamCodec.cpp` ya preservan `mt32Hex` (`encodeMt32Timbre246`), y `LA50_PROFILES` en `la50ParamSpecs.js` expone los 9 perfiles.

### Correcciones a la nota apply-state (2026-11-24) — prevalecen sobre el cuerpo histórico

1. **Wrap del anillo:** el `DIFIERE` de §8 (`md:353-357`, `x±1` / `±0.5`) está **superado**: `La50Voice.cpp:25-31` usa `x+2`/`x−2`, es decir wrap **±1.0f**, aplicado en `:277-279` antes del producto. Coincide con la corrección ya anotada en `table.md`.
2. **Profundidad TVF de velocidad:** el `DIFIERE` de `md:324-328` (factor `64/109`) es **falso en el código actual**: `La50Partials.cpp:54-59` calcula `109 - envSens + ((vel127*envSens)>>6)` y `effDepth = min(255,(depth*biasUnits)>>6)`. Quedan sin efecto tanto esa afirmación como el punto 1 del resumen de gaps de `md:384`. `kDecayFactors` está en `La50Partials.cpp:98` (no `:89`, que es el techo TVF).
3. **`quirkKeyShift` (RESPUESTA a `md:404`): la semántica del flag está invertida para NEW/CM32LN.** Confirmado en código propio: `La50Types.h:47-51` lo deja en `true` en los cuatro brazos de `getLaModelFeatures()` y `La50Voice.cpp:80` solo suma `tone.keyShift` cuando es `true`. Según la referencia externa de Munt citada en el cuerpo (`Part.cpp:385-404` aplica el shift cuando el flag es `false`; `TVP.cpp:105-107` cuando es `true`), **NEW y CM32LN deberían ignorarlo**, así que el motor propio lo aplica donde no debe. La corrección correcta es `true` solo en MT-32 OLD/LATER, no invertir globalmente el flag. Contraste Munt verificado en disco: `_RESOURCES\roland\D-50\github\munt-master\mt32emu\src\Synth.cpp:84,99` y `Part.cpp:385-404` / `TVP.cpp:105-107`.
4. **`newGenNoteCancellation`:** la tabla de `md:245` (`0` en NEW y CM32LN) es errónea según esa misma referencia Munt (`Synth.cpp:89,104` → `true`); en `La50Types.h:38,47-51` sigue en `false` en todos los perfiles y sin consumo en DSP.
5. **Peines de reverb (`md:267` invertidos):** CM-32L/LAPC-I = `{706,2349,2839,3632}` y MT-32 = `{576,2040,2752,3629}`; el motor es coherente (`DspRolandBossReverb.h:149,154`).
6. **Volcado RA-50 (`md:271-277`):** no es byte-exacto; el texto real en `roland_ra50_pgm_v100.BIN@0x6502..0x658F` es `REVERB type`, `1 = Room 1`, `2 = Room 2`, `3 = Hall 1`, `4 = Hall 2`, `5 = Plate 1`, `6 = Plate 2`, `7 = Delay 1`, `8 = Delay 2` (16 bytes por línea). La conclusión de `md:269,279-280` (4 topologías × 2 variantes) se mantiene.
7. **`kRa50RevProg[8]` — FALLO REAL DE MAPEO (no editado en esta pasada):** `La50SoundEngine.cpp:78-80` usa `{ 6, 7, 0, 2, 5, 18, 10, 12 }`, pero `DspRolandBossReverb.h:15` declara `Topology { Hall = 0, Room, Plate, ... }`. Así, `Room 1/2` (RA-50 1/2) seleccionan los destinos 6/7 (`mode 0` = **Hall**) y `Hall 1/2` (RA-50 3/4) seleccionan 0/2 (`mode 1` = **Room**): **4 de 8 destinos invierten Room y Hall**. Plate (5/18) y tap-delay (10/12) sí conservan la topología. Un mapa coherente en topología sería `{ 0, 2, 6, 7, 5, 18, 10, 12 }`; los `timeIdx`, niveles y retardos exactos aún requieren contraste programO a programO con la ROM. Reportado sin modificar código.
8. **Citas corregidas:** `reverbType` en `La50Types.h:239` (no `:191`); `pcmWave` en `:157` (no `:109`); `s[4]&2 → +128` en `La50SysexCodec.cpp:175` (no `:177`); `isMt = isLa32Profile()` en `La50Envelope.cpp:39,61,97`; `quirkRingModulationNoMix` se consume en `La50Voice.cpp:260-261`. De los dos `DIFIERE` del resumen `md:383-385`, ninguno sigue vigente.
