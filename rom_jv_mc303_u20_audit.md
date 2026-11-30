# Auditoría byte a byte: U-20/U-220/D-70, JD-800/JD-990, JV-880/JV-1080, SC-88/SC-155/SCC-1A y MC-303

> **Estado:** análisis **solo lectura**. No se ha modificado ningún `.cpp`, `.h`, `.ts`, `.js`, banco
> `.abdbank`, script existente ni `rom_luts_and_patches_audit.md`. No se han hecho commits ni pushes.
> Los cambios preexistentes del árbol de trabajo se conservan tal cual.
> **Fecha:** 2026-11-24.
> **Único archivo escrito en el repositorio:** este documento.
> **Propósito:** cerrar, con evidencia de bytes directos, los apartados `PROVISIONAL` del informe
> previo que corresponden a estas familias y añadir JV-880/JV-1080, SC-88/SC-155/SCC-1A y MC-303.
> **Convención:** todos los offsets son relativos al inicio del archivo indicado; `n` = número de
> entradas; `u16/u32 LE|BE` = entero little-endian/big-endian. **CONFIRMADO** significa que el dato se
> ha leído y recalculado directamente de los bytes; **PROVISIONAL** significa que hay una inferencia
> sin demostrar. Las cifras de los volcados temporales se han vuelto a calcular antes de transcribirlas.

---

## 0. Metodología y resumen ejecutivo

1. **Fuente:** ROMs reales bajo `D:\desarrollos\ABDSynths\_RESOURCES\roms`, leídas con Python
   (`Path.read_bytes()`). Ninguna ROM se ha modificado.
2. **Scripts y volcados:** exclusivamente bajo
   `C:\Users\ajaba\AppData\Local\Temp\opencode\` (`final_verify.py`, `final_verify2.py`,
   `final_verify3.py` y sus `.out`, más los volcados `u_family_*`, `jd_family_*`, `jv_family_*`,
   `sc_family_*`, `mc303_*` de la pasada de descubrimiento).
3. **Contraste:** se han recalculado SHA1, longitudes, strides, nombres ASCII, hashes de tabla y
   anclas de valores; se han descartado hipótesis cuando los bytes no las sostienen.
4. **Resultado:** se resuelven los apartados estructurales `PROVISIONAL` de §7.2 (JD-800),
   §8.1 (D-70), §9.1 (U-110), §10.1 (U-220) y §10.2 (U-110 en U-220/U-20) del informe previo.
   Permanecen **PROVISIONAL** únicamente las asignaciones funcionales de LUTs y la semántica fina de
   campos de patch, además de la decodificación de samples JV y la semántica TVF de SC-55 (§8).

### 0.1 Correcciones a afirmaciones circulantes (no al informe previo)

| Afirmación | Resultado verificado |
|---|---|
| `8811c698…` sería U-220 v1.02 | **Falso.** El SHA1 de `0x19000..0x19700` en U-220 v1.00/01/02 es `59696b608ce202bcc4c58368132eacc0010b8a59`. `d4186a70…` es el SHA1 del archivo completo U-20 v3.03. El informe previo **no contiene** esa atribución errónea: solo `59696b60…` en sus líneas 92 y 718. |
| `combined == even + odd` en D-70 | **Falso.** `combined[0::2] == even` y `combined[1::2] == odd` son verdaderos; `even + odd == combined` es falso. Es un **interleave**, no una concatenación. |
| Las LUTs U-110 están en U-20 en `0x17900, 0x17980…` | **Falso para B/C/D/I.** El desplazamiento correcto es `−0x1800` desde U-220: B `0x17880`, C `0x17900`, D `0x17980`, I `0x17E81`. Las 12 tablas son byte-idénticas en las 5 ROMs. |
| La región de LUTs de U-20 difiere de la de U-220 | **Falso.** `U20@0x17800..0x17F00` y `U220@0x19000..0x19700` tienen el **mismo SHA1** (`59696b60…`). |
| `kPanCurve2CCC` mide 128 B | **Falso.** La curva pan tiene **129 bytes** (`0xFBF1..0xFC71` inclusive; índice `+128 = 0x7F`). El byte siguiente, `0xFC72`, es `0xFF`, primer valor de `kLogAtten2D4D`, no un centinela. Valor verificado en §6.1. |

---

## 1. Inventario verificado (tamaño + SHA1)

Todos los valores de esta tabla se han recalculado en esta sesión leyendo los bytes directos.

| ROM | Tamaño | SHA1 |
|---|---:|---|
| U-20 v1.03 (`u-20-v103.bin`) | 131072 | `1127e21ba94cc629eb00355c0be6ace6ca7759d6` |
| U-20 v3.03 (`u-20-v303.bin`) | 131072 | `d4186a7034a0646e1c76a3a7f5c3cf5f165ace80` |
| U-110 (`roland_u110_pgm_(15179960).bin`) | 65536 | `ec0d76d325f27eddd7d8ac5530221137dbde6db1` |
| U-220 v1.00 | 131072 | `e1c6f1ee29cebe8663cb0c6989b8faebb3d841fd` |
| U-220 v1.01 | 131072 | `d0b66c0ea0e3af284a1806226aed79d8da2f3dd4` |
| U-220 v1.02 | 131072 | `9d72b1688a173505b5e1c5ddac01efa78ee76c7f` |
| D-70 v1.10 `combined` | 131072 | `87d7196888edec65c9feddd16d4c715f6992abc7` |
| D-70 v1.10 `even` | 65536 | `15d9249c35c3db6a7d1df6a4f4e42f0ce99f11a5` |
| D-70 v1.10 `odd` | 65536 | `cde358c1ec205f446114f478b43269b01b8be048` |
| JD-800 `roland_jd800_program_v1_01.bin` | 262144 | `08c0fdc79e6d8d1b5cd3261c977da0244428057c` |
| JD-800 `j800_101.BIN` | 262144 | `08c0fdc79e6d8d1b5cd3261c977da0244428057c` (idéntica) |
| JD-990 v1.00 | 524288 | `eaea6fad5abf1d51133ac3c08ffff969fc983dd6` |
| JD-990 v1.01 | 524288 | `333cdab52549617fb3b32ee11a767ce7b6104f94` |
| JD-990 v1.02 | 524288 | `4a1c475b6fab3580aa861f27882efc9fe6810823` |
| JD-990 v1.04 | 524288 | `f7498bc288b00e8491dce59133d05ced2ccd4091` |
| JD-990 v1.05 | 524288 | `9e74c6e8b22b26e4427830487ca5074bdd2bd352` |
| JV-880 `jv880_rom1.bin` | 32768 | `6c1b59905b361ac3c4803d39589406bc3e1d0647` |
| JV-880 `jv880_rom2_1.0.0.bin` | 262144 | `282116e8e8471053cf159d22675931592b7f7c8f` |
| JV-880 `jv880_rom2_1.0.1.bin` | 262144 | `38ec496f16dfa02d35f934cf32d8302aaf5f236e` |
| JV-1080 `jv1080_prom.bin` | 1048576 | `77f09efecf267def69b4e8f851cf124798347c03` |
| SC-55 MKI `sc55_rom2.bin` | 262144 | `9c17f85e784dc1549ac1f98d457b353393331f6b` |
| SCB-55 `SCB-55_R15279828_(program).BIN` | 262144 | `84d063df8afd13b88498eafb96c7346049d379bc` |
| SCC-1 `SCC1_R15279809…` | 262144 | `32e76286a626cf960b6665792e53dce3d51170d1` |
| SCC-1A `SCC1A_R00128567_GS4…` | 262144 | `8f744c7b9eadd4056f4611c9f703f7d6bdcbbd62` |
| SCC-1A `cm300_rom2.bin` | 262144 | `8f744c7b9eadd4056f4611c9f703f7d6bdcbbd62` (idéntica) |
| SC-88 v1.0.2 (HN27C4096H) | 524288 | `9291a4e4ac0fea9fb5a39777be501ab3d34877c8` |
| SC-88 `ControlROMSC88.bin` | 524288 | `3bc9a68703bd09459283b6b45d01d08feaffb744` |
| SC-88 VL 1.04 | 524288 | `3a20f8f8cefd0d5e1edb103046f6fe94bb73ac7a` |
| SC-155 `sc155_rom1.bin` | 32768 | `76f646bc03f66dbee7606f2181d4ea76f05ece7d` |
| SC-155 `sc155_rom2.bin` | 262144 | `e9e1bb1bc2691145ffe17f01a48d6614c9f22225` |
| SC-155 waverom1 | 1048576 | `8cc3c0d7ec0993df81d4ca1970e01a4b0d8d3775` (idéntica a la waverom1 de SC-55 v1) |
| MC-303 IC7 (Program OS v1.03) | 524288 | `4be1098d20b78156572b41a3398b958b224d165c` |
| MC-303 IC8 (DATA OS v1.0) | 524288 | `4c7948db08f8eea4caa3346799e4edf0c6cf8c20` |

---

## 2. Familia U / LA32

### 2.1 D-70 — banco de tonos: **PROVISIONAL resuelto (hipótesis de 128 registros descartada)**

**D-70 `combined` es un interleave exacto** de las dos imágenes de 64 KiB:

```
combined[0::2] == even        -> True
combined[1::2] == odd         -> True
even + odd     == combined    -> False
```

Con base `0x1C550` y stride `0x56` (86 bytes), el campo nombre en `+0x0A` (10 bytes) contiene
**solo 9 cadenas ASCII** de los 128 slots que predice la hipótesis:

| # | Offset | Nombre (`+0x0A`) |
|---:|---:|---|
| 0 | `0x1C550` | `A.PIANO 4 ` |
| 1 | `0x1C5A6` | `SYN.TRI   ` |
| 2 | `0x1C5FC` | `NOISE 2   ` |
| 3 | `0x1C652` | `SYN.SAW 2 ` |
| 4 | `0x1C6A8` | `R.ORGAN   ` |
| 5 | `0x1C6FE` | `E.ORGAN 1 ` |
| 6 | `0x1C754` | `EP WAVE   ` |
| 7 | `0x1C7AA` | `PAN PIPES ` |
| 8 | `0x1C800` | `SYN.VOX 2 ` |

El slot 9 (`0x1C856`) contiene `00 00 00 00 00 00 00 00 00 00 42 13 3B 7F 00`; el slot 127
(`0x1EFFA`) contiene literalmente `' Service Mode               '`, texto de interfaz, no un nombre de
tono. Hexdump del registro 0 (`0x1C550..0x1C56E`), **CONFIRMADO**:

```
40 00 00 00 7F 00 7F 5A 00 0D 41 2E 50 49 41 4E 4F 20 34 20 00 23 2C 34 3A 44 50 5D 65 FF FF FF
```

**Veredicto CONFIRMADO:** los 9 registros iniciales son reales; la extensión a 128 tonos con stride
`0x56` está **descartada**. La tabla `0x1C550` no es la fuente de los 582 tonos del banco curado.
La semántica de los 86 bytes del registro sigue siendo **PROVISIONAL**.

### 2.2 D-70 — LUTs candidatas: existencia **CONFIRMADA**, semántica **PROVISIONAL**

| Etiqueta | Offset | n | SHA1 | Primero | Último | Nota verificada |
|---|---:|---:|---|---:|---:|---|
| A | `0x195A1` | 127 | `7cd0b96c22841558529847afbb1752d32ff15c71` | 1 | 127 | identidad `i+1` exacta |
| B | `0x19620` | 128 | `962039fae126f3c6a38cc30bfdb4e5561063fad8` | 0 | 127 | curva cóncava |
| C | `0x196A0` | 128 | `3201f7808731027c3fdae8d1aa8643b86d49f57c` | 0 | 127 | mesetas bajas |
| D | `0x19720` | 128 | `575da5e666b369d33dbdc3346220dcb02fa9b4df` | 0 | 127 | meseta `10..22` inicial |
| E | `0x197A0` | 128 | `e6434bc401f98603d7eda504790c98c67385d535` | 0 | 127 | identidad exacta |
| F | `0x19820` | 128 | `962039fae126f3c6a38cc30bfdb4e5561063fad8` | 0 | 127 | **idéntica a B** (mismo SHA1) |
| G | `0x198A0` | 128 | `857a53fd45b143ff1549115e7a57480ef65fbc2f` | 0 | 127 | curva convexa |
| H | `0x19920` | 128 | `2ba91d9c332369fba7ad6630a2b74f0aa99426c1` | 0 | 127 | mesetas de 4 |
| I | `0x19C24` | 128 | `fa819b5291f3c6ce7efedcd6078ef101c7ddc4c8` | 0 | 252 | escala `~2·i` |
| J | `0x1A066` | 112 | `661961e880ded446773357321cada303e6236c77` | 110 | 10 | descendente por bloques |
| K | `0x1A0E0` | 126 | `d5d98415bfc60849556f4160f5898e1bb8cd391c` | 1 | 127 | curva suave |

No hay evidencia de código que asocie estas tablas con cutoff, resonance o envolvente concreta.

### 2.3 U-110 — estructura de patches: **PROVISIONAL resuelto**

- Base `0xE000`, stride `0x80` (128 bytes), **64/64 nombres ASCII legibles** en `+0x04` (10 bytes),
  de `Ac.Piano  ` (`0x0E000`) a `Multi-Set5` (`0x0FF80`).
- `Drums` está en el índice 48 (`0x0F800`). Cabecera `+0x00..+0x0F`: 4 bytes cero, nombre,
  `+0x0E = 0x15`, `+0x0F` = nº de partiales (`0x07` en patches normales, `0x04` en `Drums`).
- **7 bloques de 0x10 bytes** en `+0x10, +0x20, +0x30, +0x40, +0x50, +0x60, +0x70`.

Ejemplo verificado (`0x0E000..0x0E020`):

```
00 00 00 00 41 63 2E 50 69 61 6E 6F 20 20 15 07
07 07 07 00 00 01 20 00 7F 7F 0F 88 40 40 86 08
```

Excluyendo el campo nombre (`+0x04..+0x0C`, que también cambia), el diff patch 0 → patch 1 en los
bloques de partial cambia exactamente `+0x15, +0x21, +0x25, +0x31, +0x35, +0x41, +0x45, +0x51,
+0x55, +0x61, +0x65, +0x71` (patrón de índice de partial / wave). **CONFIRMADO**.

### 2.4 LUTs U-110 A–L y su reubicación en U-220 / U-20 — **CONFIRMADO**

Las 12 tablas aparecen byte-idénticas en U-110, en las tres versiones de U-220 y en las dos de U-20.
El bloque completo de 0x700 bytes tiene el mismo SHA1 en las cinco ROMs:

```
U-220 @0x19000..0x19700 : 59696b608ce202bcc4c58368132eacc0010b8a59
U-20  @0x17800..0x17F00 : 59696b608ce202bcc4c58368132eacc0010b8a59
```

| Tabla | n | SHA1 de la tabla | U-110 | U-220 | U-20 (v1.03 / v3.03) |
|---|---:|---|---:|---:|---:|
| A | 127 | `2e3b55dc09047c8710ef62eb00f9512fb0aba14b` | `0xAAC7` | `0x19001` | `0x17801` |
| B | 128 | `4901b58e9746cebc986a7b311acac22354870209` | `0xAB46` | `0x19080` | `0x17880` |
| C | 128 | `cc675493da08d4f7b6bb6058530f26722f143474` | `0xABC6` | `0x19100` | `0x17900` |
| D | 128 | `4f8f854e214b12cb647bbae62a7e1c36fc7a7edc` | `0xAC46` | `0x19180` | `0x17980` |
| E | 70 | `31a87137d8ea2b964e82516e5bda908fe86e571b` | `0xAD01` | `0x1923B` | `0x17A3B` |
| F | 127 | `0b914a9062f5f23a129a57cb7c7253f8a5a915f3` | `0xAD47` | `0x19281` | `0x17A81` |
| G | 75 | `42abf08761f48d52f0f10131204c04eb67d81a04` | `0xADC6` | `0x19300` | `0x17B00` |
| H | 72 | `a8382414dde0623015d9b964fa90673169dad235` | `0xAE47` | `0x19381` | `0x17B81` |
| I | 127 | `ca329fffb37e000a9119aac4c35c24cb2dd87d12` | `0xAEC7` | `0x19681` | `0x17E81` |
| J | 128 | `96296a2a2cad9a0279e36748d04f1912da85f2b3` | `0xAF46` | `0x19400` | `0x17C00` |
| K | 256 | `90f300e9b28d23e9865c2acd7083df7809ad917c` | `0xAFC6` | `0x19480` | `0x17C80` |
| L | 256 | `cefb5354a5f110cb3c8a397b14994750d62fe40d` | `0xB0C6` | `0x19580` | `0x17D80` |

La semántica de A–L permanece **PROVISIONAL**.

### 2.5 U-220 y U-20 — región de patches: **PROVISIONAL resuelto (stride `0xF0` descartado)**

**U-220** (v1.00, v1.01, v1.02; offsets idénticos en las tres):

- `HIGHLANDER` aparece **duplicado** en `0x10140` y `0x10160` (16 caracteres cada uno, relleno de
  espacios), seguido de `FF` hasta `0x101FF`:

```
0x10150: D6 10 00 00 FF FF FF FF FF FF FF FF FF FF FF FF
0x10160: 48 49 47 48 4C 41 4E 44 45 52 20 20 20 20 20 20   'HIGHLANDER      '
```

- `U MIGHT BE THE 1` en `0x13CA0` y `0x13CC0`.
- `Acoust PianoY. ` en `0x10050` (v1.00 y v1.01); en v1.02 empieza en `0x1004F` (byte `0x70`):
  un campo de nombre no puede tener ese desplazamiento entre revisiones.
- Secuencias `F0 41 10 2B 12` (SysEx Roland) en `0x10000..0x18000`: **63** en v1.00, **62** en
  v1.01 y **62** en v1.02, con strides irregulares (por ejemplo `0x10241, 0x102CC, 0x102F7,
  0x10326…`). Es código/datos mixtos de SysEx, no una tabla de patches.

**U-20** (v1.03 y v3.03, geometría distinta): `HYPER JAZZ` en `0x10050` y `0x10140`; `U-ROCK` en
`0x100A0` y `0x13590`. Ejemplo verificado (`0x10040..0x10060`):

```
00 09 00 00 05 00 00 00 08 00 00 00 00 00 08 00 48 59 50 45 52 20 4A 41 5A 5A 20 20 D9 2F 20 77
                                                          H Y P E R   J A Z Z
```

**Veredicto CONFIRMADO:** el stride hipotético `0xF0` y el nombre en `+0x50` están **descartados**
para U-220. No se debe generar un banco U-220 desde esa hipótesis. La estructura real de la PGM ROM
sigue sin resolverse (**PROVISIONAL**).

---

## 3. JD-800 y JD-990

### 3.1 JD-800 — banco de patches **CONFIRMADO**

```
base = 0x21670 ; stride = 0x17E (382 bytes) ; count = 64 ; nombre = +0x0C, 16 bytes ASCII
último inicio = 0x27472 ; fin exclusivo = 0x275F0
```

Los 64 campos de nombre son imprimibles. Ejemplos verificados:

| # | Offset | Nombre |
|---:|---:|---|
| 0 | `0x21670` | `Millennium      ` |
| 1 | `0x217EE` | `Massive Pad     ` |
| 2 | `0x2196C` | `Crystal Rhodes  ` |
| 61 | `0x27176` | `Chinkvox/Bass   ` |
| 62 | `0x272F4` | `Bottle It       ` |
| 63 | `0x27472` | `Doo Pipes       ` |

Registro 0 (`0x21670..0x2168F`):

```
28 23 0F 00 31 64 04 00 08 0D 19 28 4D 69 6C 6C 65 6E 6E 69 75 6D 20 20 20 20 20 20 64 00 7F 00
                                   M i l l e n n i u m
```

Hay 28 posiciones constantes en los 64 registros. La región alternativa `0x3B000..0x3D000` contiene
**0 bytes distintos de `0xFF`** (SHA1 `5e2b96c19c4f5c63a5afa2de504d29fe64a4c908`), por lo que la
hipótesis de un segundo banco en `0x3C000` está **descartada**. La periodicidad interna máxima es
`lag = 0x48` (0.5097 de bytes iguales), con `0x90` como segundo armónico: indicio estadístico de
repetición estructural, **no** prueba de semántica de "4 tonos".

### 3.2 JD-800 — LUTs A–F **CONFIRMADA su existencia; PROVISIONAL su semántica**

| LUT | Offset | n | SHA1 | Anclas (`índice:valor`) | Último |
|---|---:|---:|---|---|---:|
| A | `0x1ED0B` | 127 | `2e5f82c4baaa4ece12abb96225aa9f329f2ffde0` | `0:2, 8:12, 16:22, 32:42, 64:64, 96:89` | 127 |
| B | `0x1ED8A` | 128 | `602c23e21017b105638487b08bd7debd4ce3f933` | `0:0, 8:9, 16:18, 32:38, 64:63, 96:94` | 127 |
| C | `0x1EE0A` | 128 | `5296bb68a882a45533b3e450dd1914dfb2cde645` | `0:0, 8:10, 16:20, 32:33, 64:64, 96:95` | 127 |
| D | `0x1EE8A` | 128 | `ab0b28e44f17a6240d35f460a63d8c0853ecd1b6` | `0:0, 8:11, 16:20, 32:40, 64:64, 96:89` | 127 |
| E | `0x1EF0A` | 128 | `7ba23d4b332c45de75612f8e52f1a9356940d7f5` | `0:0, 8:9, 16:18, 32:36, 64:71, 96:107` | 127 (saturada) |
| F | `0x1EF8A` | 102 | `0aae4717622c9bb7debb3ebce2e448b5e7efd6f0` | `0:0, 8:20, 16:39, 32:79, 64:161, 96:243` | 255 |

Las seis son monótonas no decrecientes y aparecen **una sola vez** en la ROM. Delante de A, en
`0x1ED00`, están los bytes `00 00 ED 0A ED 8A EE 0A EE 8A 00 02 03 04 06 07 …`: aparecen los
valores `ED0A`, `ED8A`, `EE0A`, `EE8A`. **PROVISIONAL:** que esa secuencia sea una tabla completa de
seis punteros y que cada LUT corresponda a cutoff, resonance, envolvente o LFO.

### 3.3 JD-800 — tabla de muestras en las waveroms **CONFIRMADA**

La tabla no está en la ROM de programa (`+0x60 = 0xFFFF`, `+0x80 = 0xFFFFFFFF`). Tras aplicar
`fce_descramble_rom()` de `Scripts\la_rom_common.py` a cada waverom:

| Waverom | `count @0x60` | `tabla @0x80` | `start` entrada 0 | `length` entrada 0 |
|---|---:|---:|---:|---:|
| 1 | 201 | `0xFF370` | `0x008000` | `0x007065` |
| 2 | 246 | `0xFF0A0` | `0x008001` | `0x00415E` |
| 3 | 212 | `0xFF2C0` | `0x008000` | `0x003C8B` |

Entrada 0 de la waverom 1: `7F 00 80 00 00 00 70 65 00 F5 00 36 06 17 04 0A`. Formato de registro
de 16 bytes: `start = e[1:4] BE24`, `length = e[4:8] BE32` (**CONFIRMADO**).

### 3.4 JD-990 — banco de patches **CONFIRMADO**

```
base = 0x17A20 ; stride = 0x1E6 (486 bytes) ; count = 65 ; nombre = +0x00, 16 bytes
los caracteres están intercambiados por pares: chr(b[i+1]) + chr(b[i])
```

| # | Offset | Bytes raw | Nombre tras swap |
|---:|---:|---|---|
| 0 | `0x17A20` | `eDpeS AEpmohyn  ` | `Deep SEAmphony  ` |
| 1 | `0x17C06` | `oFruidemsnoian l` | `Fourdimensional ` |
| 2 | `0x17DEC` | `cAP.aion1       ` | `Ac.Piano 1      ` |
| 20 | `0x1A018` | `XFS rtta< da d>C` | `FX Strat <add C>` |
| 32 | `0x1B6E0` | `eVtcroni g 2    ` | `Vectoring 2     ` |
| 64 | `0x1F3A0` | `nItiai laPct h  ` | `Initial Patch   ` |

La entrada 65 (`0x1F586`) deja de ser ASCII: el banco termina en `0x1F586` exclusivo.

- SHA1 de los 65 registros raw: `c2d3df813b7122729a375494d27b4879331acd2a`.
- SHA1 de los 65 nombres tras swap de pares: `a285d5c87e51e376ec8f79edb477a764ed3a1a80`.
- v1.02, v1.04 y v1.05 difieren de v1.00 en **1 solo byte** dentro del banco: `0x17E12`,
  `0x04 → 0x01`. v1.01 comparte el banco (según pasada de descubrimiento; **PROVISIONAL** el diff
  exacto por no haberse recalculado en la pasada final).
- Las LUTs A–F del JD-800 **no aparecen** en ninguna de las cinco ROM JD-990 (búsqueda byte-exacta
  y de prefijo de 12 bytes: 0 coincidencias).

### 3.5 JD-990 — tablas monótonas propias **CONFIRMADA su existencia; PROVISIONAL su semántica**

Siete bloques de 127 bytes en v1.00, con los mismos SHA1 en todas las versiones:

| # | Offset (v1.00) | SHA1 | Offset v1.02/1.04 | Offset v1.05 |
|---:|---:|---|---:|---:|
| 0 | `0x2F27F` | `dab36ca039a6ca70545f8d5ebba6255b094f8bd2` | `0x2F2DD` | `0x2F29D` |
| 1 | `0x2F38B` | `41a0c34d8d08bab6907017f7cfc49e48f8b66edd` | — | — |
| 2 | `0x2F495` | `9694ea743138fdc3024df424228c2046960f621f` | — | — |
| 3 | `0x2F59B` | `dab36ca039a6ca70545f8d5ebba6255b094f8bd2` | — | — |
| 4 | `0x2F6A5` | `41a0c34d8d08bab6907017f7cfc49e48f8b66edd` | — | — |
| 5 | `0x2F7AF` | `9a32b58b3a3981439e990aadf4dc3e7ed52fb3f3` | — | — |
| 6 | `0x2F8BF` | `41a0c34d8d08bab6907017f7cfc49e48f8b66edd` | — | — |

Desplazamiento del bloque #0: `+0x5E` en v1.02/v1.04, `+0x1E` en v1.05; la pasada de
descubrimiento situó v1.01 en `+0x56` (**PROVISIONAL** sin recalcular). Todas son monótonas y
saturan en 127. No hay tabla de ondas equivalente a la del JD-800 en estos cinco binarios con el
esquema `count@0x60` / `table@0x80`.

---

## 4. JV-880 y JV-1080

### 4.1 Inventario, cabeceras y versiones **CONFIRMADO**

- `jv880_rom2_1.0.1.bin` y `Roland_JV-880_v1.01_IC17.BIN` son byte-idénticos (SHA1
  `38ec496f16dfa02d35f934cf32d8302aaf5f236e`).
- Waveroms JV-880: `'Roland JV80     Internal Ver1.00'` en `0x000000`, `'Internal Ver1.00'` en
  `0x000010`.
- Waveroms JV-1080 1–3: `'RolandJV1080O'` en `0x000000`, `'Intwave Ver1,00A'` en `0x000010`;
  waverom 4: `'Intwave Ver1.00B'` en `0x000010`.
- Diff ROM2 v1.0.0 → v1.0.1: **57 071 bytes distintos** de 262 144.

### 4.2 Descriptores de waveform de 18 bytes **layout CONFIRMADO; semántica parcial**

La entrada canónica empieza en **`0x1E40`** (stride `0x12`), inmediatamente después de los 129
registros de onda (`4 + 129*0x3C = 0x1E40`). Layout corregido:

```
[0]      flag (0x00..0x7F observado)
[1..3]   BE24  start
[4..6]   BE24  loop
[7..9]   BE24  end
[10..11] 00 00
[12]     loopType (0..6)
[13]     rootKey MIDI (CONFIRMADO)
[14]     1..6  (PROVISIONAL)
[15]     0..252 (PROVISIONAL; NO es fineTune)
[16]     4 en 567/577, 3 en 10
[17]     0 en 554/577; resto PROVISIONAL
```

Ejemplo JV-880 @`0x001E40`: `7D | 1F BD 61 | 1F F7 30 | 1F FE BF | 00 00 | 00 | 28 | 03 | CE | 04 | 00`.
La lectura anterior desde `0x1E41` da las mismas direcciones absolutas de `start/loop/end`, pero
desplaza `rootKey` y `loopType`; por eso los LE16 `28 03`/`CE 04` se interpretaban como campo A/B.

**Tabla real: 577 entradas (índices 0..576)**, no 425/426. El índice 576 es el máximo referenciado
por los registros de onda (wave 128 `REV Crash 1`) y los 577 rangos BE24 caen dentro de las regiones
FCE‑DPCM descritas en §4.4. Los recuentos 426/425 del antiguo `wave_descriptors()` venían de un
filtro heurístico (`loop==end`, `bytes 9..11`, `byte16`) que descartaba entradas válidas; las rachas
y hashes de la tabla anterior corresponden a ese filtro, no a la tabla canónica. `rootKey` en `+0x0D`
está confirmado por su distribución (picos en 60/72/96/79); `loopType` y los bytes 14–17 se guardan
como metadata, sin asignarles semántica DSP no demostrada.

En JV-1080 PROM se mantienen las rachas y hashes de la tabla anterior como **PROVISIONAL**; el
criterio de 577 entradas es específico de JV-880 ROM2 y está verificado contra los 129 registros
de onda y el emulador (`mpc-vst-jv880-master__src__dsp__jv880_plugin.cpp:3337-3356`).

### 4.3 Tablas de nombres **CONFIRMADO en geometría; PROVISIONAL en delimitación exacta**

| ROM | Zona | Registros | Stride | Nombre | SHA1 |
|---|---|---:|---:|---|---|
| JV880 ROM2 | `0x000000`..`0x001E00` | 129 (filtro 12 ASCII) / 83 (filtro ≥4 letras) | 60 (`0x3C`) | `+4`, 12 chars | `5d0c23ff67cbb11354847b34d5c58342ddcb1e0e` (129) |
| JV1080 PROM, banco 0 | `0x0071004`..`0x0075618` | 300 / 314 (filtro laxo) | 60 | `+4`, 12 chars | `131cfd0aa5eb9ac17a4147f55b9d85621a967ab7` (300) |
| JV1080 PROM, banco 1 | `0x007A9A8`..`0x007C6B8` | 125 | 60 | `+4`, 12 chars | `c777f7dad2d9c672ba47c8a810ee12ace86d34e1` |

Ejemplos: JV-880 `Ac Piano 1  `, `SA Rhodes 1 `, `E.Piano 1   `, `REV Cow Bell`; JV-1080
`Ac Piano1 A `, `Ac Piano1 B `, `MKS-20 P3 A `, `REV RealCLP `. Hay zonas adicionales (`0x7A804`
con nombres `loop01…`, `0x72D00` con ASCII en `+0x18`) cuya delimitación es **PROVISIONAL**.

### 4.4 WAV "descrambled" **CONFIRMADO: FCE-DPCM de las WaveROM descrambled**

- `RIFF` size `0x003E0068`; `fmt ` @`0x0C` (16 B); `smpl` @`0x24` (60 B); `data` @`0x68` con
  tamaño `0x003E0000` = 4 063 232 bytes; payload desde `0x70`.
- `fmt`: PCM, mono, **32 000 Hz**, byte rate 128 000, block align 4, **32 bits**.
- `smpl`: `sampleLoops=1`, loop start `0xFFFF8000`, loop end `0x000F8000`; el loop start es un
  underflow del generador (`loopStart − startPtr`), **no** un dato de loop de la ROM.
- Cada word de 32 bits es la salida acumulada FCE‑DPCM; la «marca» `0x0000`/`0x8000` en los bytes
  `+0..+1` y el PCM16 en `+2..+3` son consecuencia de que `(delta << nib) << 14` deja siempre cero
  los 14 bits bajos. La palabra alta es la muestra útil de 16 bits.
- `descramble.c` detecta ambas WaveROMs como **JV880, width 8** (`Roland`@`0x00`, `JV80`@`0x07`).
  `descramble_addr8`/`data8` son biyecciones de 21/8 bits, equivalentes a las permutaciones del
  emulador `jv880_juce Source/emulator/rom.cpp:196-214`. Tras descrambled: ROM ID `INT100` @`0x20`,
  fecha `1991-08-25` @`0x30`.
- Geometría de cada chip de 2 MiB: `0x00000..0x07FFF` y `0x100000..0x107FFF` = tablas de nibbles;
  `0x08000..0x0FFFF` y `0x108000..0x1FFFFF` = **0xF8000 muestras FCE‑DPCM** por mitad. El byte de
  shift está en `shift_addr = ((addr & 0xFFFFF) >> 5) | (addr & 0xF00000)`; usar `addr >> 5` a secas
  rompe la segunda mitad.
- Decode: `data = int8(ROM[addr])`; `nib = shift >> 4` si `addr & 0x10`, si no `shift & 0x0F`;
  `valor += (data << nib) << 14` (int32). **Coincidencia exacta 1 015 808/1 015 808 words (100 %)**
  con los cuatro payloads WAV:

| WAV | Origen descrambled | SHA256 del payload |
| :--- | :--- | :--- |
| `jv880_descrambled1_a.wav` | ROM1 `0x08000..0x0FFFF` | `098447432db847415cb2ab0a59aa5b480a21a0d3981cddae3521cda42b4c6b9c` |
| `jv880_descrambled1_b.wav` | ROM1 `0x108000..0x1FFFFF` | `e2c7e2b543b0e18012e2b8b6e7e1c359be0c1eed0111408ef78a73470abf6de4` |
| `jv880_descrambled2_a.wav` | ROM2 `0x08000..0x0FFFF` | `c92168e5b10c333bf1f2b46f6d458d45cd9598cad01bcb2707eb3c412e76486b` |
| `jv880_descrambled2_b.wav` | ROM2 `0x108000..0x1FFFFF` | `79e2fb41b20fab534e01d4c4484725eeb1653775a00e156517c20838d557296` |

Los SHA1 del bloque anterior son los mismos payloads. Las firmas no aparecen en ninguna de las 19
SR-JV80 ni en los archivos grandes de `_RESOURCES`: los WAV salen solo de las WaveROM internas.
**Consecuencia:** los descriptores BE24 `start/loop/end` son direcciones reales de esas imágenes
descrambled; `chip = addr >> 21`, `half = (addr & 0x1FFFFF) < 0x100000 ? 0 : 1` y
`sample = (addr & 0x1FFFFF) − (half ? 0x108000 : 0x08000)`. Los 577 descriptores de §4.2 caen dentro
de las regiones PCM válidas.

### 4.5 LUTs candidatas de 128 bytes **CONFIRMADA su existencia; PROVISIONAL su semántica**

| ROM | Offset | Último | Únicos | SHA1 |
|---|---:|---:|---:|---|
| JV880 ROM2 | `0x03E9A7` | `7F` | 49 | `fd2d7c03fd717a36c882a602cd33cc727720fe83` |
| JV880 ROM2 | `0x03ED18` | `FF` | 109 | `66af9f546b44b5d7bc419832109d9f83c8837a75` |
| JV1080 PROM | `0x045B74` | `7F` | 118 | `22654dffd3199ecca161a5a896e1091f8553bef3` |
| JV1080 PROM | `0x045C74` | `7F` | 96 | `d9a1ed538a6e39f88cb10125ce66756a8f7e2bb4` |
| JV1080 PROM | `0x045CF4` | `7F` | 117 | `0378601326876c516bd1c4f7e5661f385f9b9635` |
| JV1080 PROM | `0x046691` | `7F` | 69 | `97d7cc6242a3dcb1913b227f1afee11675a4e95b` |
| JV1080 PROM | `0x046910` | `7F` | 109 | `f5157ba580b973687425a28cbfd04bfccf274641` |
| JV1080 PROM | `0x04699F` | `7F` | 124 | `9e38d3b7fee7abbd03113ba0e199d27f67acd50f` |
| JV1080 PROM | `0x046A1F` | `7F` | 79 | `c9fdfb980102ab7e3373207b696090ad94305e3e` |

Todas empiezan en `0x00` y son monótonas no decrecientes. No hay referencia desde los registros de
patch a estas direcciones: **no se debe afirmar** que sean curvas de velocity, pitch o modulación.

---

## 5. SC-55 / SCB-55 / SCC-1 / SCC-1A / SC-155 / SC-88

### 5.1 Formato compartido por SC-55, SCB-55, SCC-1/A y SC-155 **CONFIRMADO**

El parser de `Scripts\extract_and_build_sc55_bank.py` produce **448 instrumentos / 288 parts /
1064 samples / 14 kits** en todas estas ROMs, con la misma geometría:

```
BANKS = (0x10000, 0x1BD00, 0x1DEC0, 0x20000, 0x2BD00, 0x2DEC0, 0x30000, 0x38080)
SZ_INSTRUMENT = 0xD8 ; SZ_PART = 0x3C ; SZ_SAMPLE = 0x10 ; SZ_KIT = 0x48C
```

Nombres canónicos verificados en las cuatro ROMs contrastadas:

```
0x10000 'Piano 1   '   0x1BD00 'PIANO1  '   0x38500 'STANDARD '
0x3898C 'ROOM    '     0x39730 'TR-808  '
```

Hashes de las seis regiones y los kits:

| ROM | `insA` | `partsA` | `samplesA` | `insB` | `partsB` | `samplesB` | `kits` |
|---|---|---|---|---|---|---|---|
| SC55 MKI | `9c892d56…` | `877e1073…` | `0db8d75e…` | `cd23219a…` | `5f11db61…` | `b5c1c326…` | `394c57c4…` |
| SCB55 | `5e3924d3…` | `de4b5cc6…` | `6ca5053d…` | `4c5ea72f…` | `12e99124…` | `463a89aa…` | `5998aa5a…` |
| SCC1A GS4 | `e3f514e8…` | `d7678271…` | `ce1f32e3…` | `611dbaff…` | `36215015…` | `1dfb2707…` | `5998aa5a…` |
| SC155 rom2 | `a70d76d0…` | `745b3ebf…` | `222d9826…` | `8f70f12d…` | `5f11db61…` | `b5c1c326…` | `394c57c4…` |

**SC-155 rom2 vs SC-55 MKI** (bytes distintos por región):

| Región | Rango | Diffs | Tamaño | % |
|---|---|---:|---:|---:|
| código | `0x00000..0x10000` | 61 769 | 65 536 | 94,25 % |
| `insA` | `0x10000..0x1BD00` | 9 | 48 384 | 0,02 % |
| `partsA` | `0x1BD00..0x1DEC0` | 2 | 8 640 | 0,02 % |
| `samplesA` | `0x1DEC0..0x20000` | 2 | 8 512 | 0,02 % |
| `insB` | `0x20000..0x2BD00` | 1 | 48 384 | 0,00 % |
| `partsB` | `0x2BD00..0x2DEC0` | 0 | 8 640 | 0,00 % |
| `samplesB` | `0x2DEC0..0x30000` | 0 | 8 512 | 0,00 % |
| variaciones | `0x30000..0x38080` | 0 | 32 896 | 0,00 % |
| kits | `0x38080..0x3C058` | 45 | 16 344 | 0,28 % |
| cola | `0x3C058..0x40000` | 6 303 | 16 296 | 38,68 % |

Las waverom1/2/3 de SC-155 son byte-idénticas a las de SC-55 v1 (misma SHA1), por lo que las
direcciones de samples apuntan al mismo conjunto. SCC-1A añade instrumentos (`Piano 1w`, `Piano 1d`,
`Piano 2w`) sin cambiar strides ni offsets.

### 5.2 LUTs físicas SCB-55 **CONFIRMADA su existencia; PROVISIONAL su semántica**

| Offset | n | Primero | Último | SHA1 (u16 BE) |
|---|---:|---:|---:|---|
| `0x340C` | 129 | 0 | 24 000 | `764ead205065042d252fba1b4b5d00104e007360` |
| `0x350E` | 128 | 11 | 16 000 | `b166c00dc8a8a29d6747cd0616cb38eef439910f` |
| `0x360E` | 128 | 0 | 600 | `781d09c6aedb687db875caf450f995aa8aa9e1da` |
| `0x370E` | 128 | 0 | 2 400 | `079351cbdba0c54681728a8890e75e5b85853fa6` |
| `0x388E` | 129 | 0 | 24 064 | `ca4097c316122d1dd496912780a67e871b05291f` |

Las cinco son monótonas. En SC-55 MKI solo se localiza la tabla tipo `ic` en `0x84B2` (valores
`28, 32, 36, 40…`); en SC-155 aparece desplazada a `0xA38E` con los mismos cuatro valores iniciales.
La LUT de 8 bits en SCC-1A `0x3454` da `[0, 1, 8, 16, 64, 200, …]`. El cálculo TVF `126·N−1` usado
por los bancos no está en estas LUTs: la semántica sigue **PROVISIONAL** (§8).

### 5.3 SC-88 — formato propio **CONFIRMADO; campos PROVISIONAL**

| Elemento | Valor verificado (`ControlROMSC88.bin`) |
|---|---|
| Versión | `GS-64 VER=3.00  SC-88` @`0x7FC0`; `SC-88 Ver101`; `SC-88` también @`0x2FF80` |
| Kits | **24** registros desde `0x23CB0`, stride `0x50C` (1292 B), nombre ASCII en `+0x480` (12 B) |
| Instrumentos | nombres ASCII de 12 B en `0x40000..0x78000`; strides dominantes `0xB6` (182) y `0x14A` (330) |
| Rhythm | nombres cortos desde `0x3568C`, stride `0x16` (22 B), 86 entradas hasta `0x35DDA` |

Kits verificados (índice, registro, nombre en `+0x480`):

```
00 0x23CB0 STANDARD    01 0x241BC ROOM        02 0x246C8 POWER       03 0x24BD4 ELECTRONIC
04 0x250E0 TR-808      05 0x255EC JAZZ        06 0x25AF8 BRUSH       07 0x26004 ORCHESTRA
08 0x26510 SFX         09 0x26A1C CM-64/32L   10 0x26F28 STANDARD 1  11 0x27434 STANDARD 2
12 0x27940 ROOM        13 0x27E4C POWER       14 0x28358 ELECTRONIC  15 0x28864 TR-808/909
16 0x28D70 DANCE       17 0x2927C JAZZ        18 0x29788 BRUSH       19 0x29C94 ORCHESTRA
20 0x2A1A0 ETHNIC      21 0x2A6AC KICK & SNARE 22 0x2ABB8 SFX        23 0x2B0C4 RHYTHM FX
```

Ejemplos de rhythm (stride `0x16`): entrada 0 `Rim Shot` @`0x3568C`, 40 `COSINE` @`0x359FC`,
49 `CR-78 ohh` @`0x35AC2`, 55 `Rim Shot 2` @`0x35B46`, 85 `Bongo slide` @`0x35DDA`.

Instrumentos: `0x40000 'Piano 1'`, `0x400B6 'Piano 1w'`, `0x4016C 'Piano 1d'`, `0x50000
'Big Fives'`. Se detectan ~1600 nombres en `0x30000..0x80000`; el delta más frecuente es `0xB6`
(526 veces). El parser SC-55 aplicado a SC-88 devuelve basura y ninguna de sus LUTs aparece en los
offsets documentados: **SC-88 no usa el formato SC-55**.

### 5.4 SC-88 — relación byte a byte entre variantes **CONFIRMADO**

- `ControlROMSC88.bin` está en orden natural BE (nombres legibles directamente).
- `v1.0.2` y `VL 1.04` están **byte-swap de pares 16 bits** respecto a `ControlROMSC88.bin` en los
  bloques `0x20000`, `0x30000`, `0x40000`, `0x50000` y `0x60000` (cinco bloques de 64 KiB):
  `swap16(v1.0.2) == Control` con **0 diffs** en esos bloques. El bloque `0x70000` no coincide.
  Ejemplo: `STANDARD` en Control @`0x24130`; en v1.0.2 raw no aparece, pero tras swap16 aparece en
  `0x24130`.
- `v1.0.2` vs `VL 1.04` en raw: bloques `0x30000` y `0x40000` idénticos; difieren en 0, 1, 2, 5, 6 y 7.
- VL incluye cabeceras @`0x7F60/0x7F80/0x7FA0/0x7FC0`: `SC-88 BOARD`, `SC-88VL`, `SC-88`.

---

## 6. MC-303

### 6.1 LUTs byte-exactas en IC7 **CONFIRMADO**

| Etiqueta | Offset | Longitud | SHA1 |
|---|---:|---:|---|
| `kEnvRate2935` | `0xF85A` | 256 B | `bdd95255ec1d79f29552fb7acbc423e1e73d74f3` |
| `kLogAtten2D4D` | `0xFC72` | 128 B | `3008947fdad8be692bd651cbabed4833463358be` |
| `kPanCurve2CCC` | `0xFBF1` | **129 B** | `dfbbdcd19239d3610f5ed71f1b190f74863c4b44` |
| `kTvfKfDepth` | `0xFDF2` | 42 B | `54d817448b738cb7ba8865de855d9614a3e3cf1f` |
| `kTvfVelSens` | `0xFE1C` | 22 B | `4649e18fa6c003280042c2f1c99f074639c765a3` |
| `kTvfEnvDepth` | `0xFE32` | 48 B | `dcd2a8ef521c6e567b3e75680d3838edfc8b7e91` |

`0xFBF1..0xFC71` contiene la curva pan `00 00 01 02 … 7F 7F 7F` (129 bytes, último byte `0x7F`).
El byte siguiente, `0xFC72`, es `0xFF`: es el primer valor de `kLogAtten2D4D`, no un centinela de la
curva pan. Los valores de `RomplerLutTables.h` (`0x2935`, `0x2D4D`, `0x2CCC`, …) son **etiquetas
simbólicas**, no offsets de IC7.

### 6.2 Tablas de tonos en IC7 **CONFIRMADO en geometría y nombres**

| Base | Stride | Registros | Último registro | Fin exclusivo | Primeros nombres | Últimos nombres |
|---:|---:|---:|---:|---:|---|---|
| `0x40000` | `0xD8` | 225 | `0x4BD00` | `0x4BDD8` | `DistTB 1`, `DistTB 2`, `WowTB`, `AcidTB 2`, `moog_saw` | `Steel-str.Gt`, `12stGtr`, `Jazz Guitar`, `Clean Gt.`, `TBSqDst2` |
| `0x4BDB4` | `0x3C` | 141 | `0x4DE84` | `0x4DEC0` | `Synth Saw 1`, `TB303BS`, `315Voc`, `Synth Saw 2`, `OB Saw 1A` | `TRIZ`, `BRX`, `SEA`, `THUND`, `SIREN` |
| `0x50000` | `0xD8` | 225 | `0x5BD00` | `0x5BDD8` | `DistortionGt`, `Gt.Harmonics`, `AcidGuitar`, `AcidGuitar2`, `Jaz&StelGtr` | `909 BD Set 2`, `909 BD Set 1`, `Dry BD Set`, `606 BD Set`, `GUN_SHOT` |

Formato de registro `0xD8` (primeros bytes verificados @`0x40000` y `0x400D8`):

```
0x40000  44 69 73 74 54 42 20 31 20 20 20 20 4C 10 00 3C 00 23 03 00 FF FF FF FF FF FF
         00 00 00 00 00 00 00 40 00 00 00 00 00 00 FF 40 40 45 00 4A 00 00
         'DistTB 1'
0x400D8  44 69 73 74 54 42 20 32 20 20 20 20 4B 10 00 3C 00 23 01 00 FF FF FF FF FF FF
         'DistTB 2'
```

Cola de la primera tabla @`0x4BDD8`: `00 1D 00 1E 00 1F 00 20 00 21 00 22 FF FF FF FF FF FF …`,
seguida del texto `TB303BS`. El espacio entre `0x4BDD8` y `0x4BDB4+141×0x3C = 0x4DEC0` se solapa
con la tabla `0x3C`: las dos geometrías conviven en la misma ventana. **PROVISIONAL:** la semántica
de los campos posteriores al nombre y la pertenencia funcional de cada tabla (tono vs. ritmo vs.
patrón).

### 6.3 IC8 — cabecera y tablas **CONFIRMADO en layout; PROVISIONAL en semántica**

Cabecera (`0x0000..0x007F`), offsets reales de los tags:

```
0000  52 6F 6C 61 6E 64 4D 43 2D 33 30 33 4E B1 51 AE   'RolandMC-303N.Q.'
0010  30 30 2D 31 30 30 2D 30 39 20 20 20 20 20 20 20   '00-100-09       '
0020  06 00 50 54 42 44 00 00 00 00 90 B2 07 00 00 00
0030  00 00 52 50 42 44 00 00 00 00 A4 B4 07 00 00 00
0040  00 00 50 54 49 46 00 00 00 00 62 A0 00 00 00 00
0050  00 00 52 50 53 55 00 00 00 00 D8 F1 06 00 00 00
0060  00 00 6E 50 54 4E 00 00 00 00 FA FF 00 00 00 00
0070  00 00 6E 52 50 53 00 00 00 00 FC FF 00 00 00 00
```

Formato de descriptor: `tag ASCII (4 B) + u32 reservado (0) + u32 LE offset`.

| Tag | Offset del tag | Offset apuntado | Contenido |
|---|---:|---:|---|
| `PTBD` | `0x22` | `0x7B290` | 346 direcciones u32 LE + marcador `0x8001` = 347 u32 consecutivos |
| `RPBD` | `0x32` | `0x7B4A4` | 213 direcciones u32 LE + marcador `0x8001` = 214 u32 consecutivos |
| `PTIF` | `0x42` | `0x00A062` | datos de instrumento |
| `RPSU` | `0x52` | `0x06F1D8` | datos de RPS |
| `nPTN` | `0x62` | `0xFFFA` | u16 LE = **133** patrones |
| `nRPS` | `0x72` | `0xFFFC` | u16 LE = **213** RPS |

PTBD empieza `0x10000, 0x40000, 0x20000, 0x30000, 0x31020, 0x31FF8, 0x11998, 0x50000, …`;
RPBD empieza `0x71E18, 0x71EE0, 0x71F20, 0x72030, …`. Ambos terminan con
`0x7F8F8, 0x7F9A8, 0x7F9D8, 0x8001`: el `0x8001` está en el índice 346 de PTBD y 213 de RPBD y se
cuenta como marcador final (de ahí los totales 347/214); después aparecen `0x0000` y `0x2447` y,
más adelante, `0x336C5C` rompe la secuencia. El `Note.txt` dice literalmente `You have to use 2 x 27C400`.

No se ha encontrado un descriptor de samples con la misma firma de 18 bytes que JV (IC7: 272 hits
sin rachas; IC8: 147 hits sin rachas). La relación entre los u32 de PTBD/RPBD y los registros `0xD8`
de IC7, y la semántica de patrones/RPS/arpegios, permanecen **PROVISIONAL**.

---

## 7. Correspondencia con los apartados `PROVISIONAL` del informe previo

| Apartado previo | Estado ahora | Evidencia |
|---|---|---|
| §7.2 JD-800 LUTs A–F | **Existencia CONFIRMADA; semántica PROVISIONAL** | Offsets, n, SHA1, anclas y unicidad recalculados (§3.2) |
| §8.1 D-70 registros `0x1C550`/`0x56` | **RESUELTO: 128 descartado** | 9/128 nombres ASCII; slot 9 sin ASCII; slot 127 = texto de menú (§2.1) |
| §8.2 D-70 LUTs A–K | **Existencia CONFIRMADA; semántica PROVISIONAL** | 11 tablas con offsets, n y SHA1 (§2.2) |
| §9.1 U-110 partial structure | **RESUELTO** | 64/64 nombres; 7 bloques de 0x10; diff patch0→1 (§2.3) |
| §9.2 U-110 LUTs A–L | **CONFIRMADO + extensión nueva** | 12 tablas idénticas en U-220 y U-20; bloque `0x700` con SHA1 común (§2.4) |
| §10.1 U-220 stride `0xF0` | **RESUELTO: descartado** | Nombres duplicados, desplazamiento de versión y 62–63 marcadores SysEx (§2.5) |
| §10.2 LUTs U-110 en U-220 | **CONFIRMADO + corrección** | Desplazamiento real `−0x1800`; B/C/D/I corregidos (§2.4) |
| §5 SC-55 cálculo TVF `126·N−1` | **Sigue PROVISIONAL** | LUTs SCB-55 localizadas, pero el cálculo no aparece en ellas (§5.2) |
| §20 resumen "U-220 stride sin resolver" | **Actualizable** | El stride `0xF0` no es "sin resolver": está descartado (§2.5) |

---

## 8. Lo que sigue siendo PROVISIONAL o NO DEMOSTRADO

1. **Semántica de todas las LUTs** citadas: JD-800 A–F, D-70 A–K, U-110 A–L, JV candidatas de 128 B,
   JD-990 propias, SCB-55 `0x340C`…`0x388E` y MC-303 de IC7. Se han verificado bytes, offsets,
   longitudes y hashes; no hay evidencia de código que asocie cada tabla con un parámetro DSP.
2. **U-220 / U-20:** geometría real de la región de patches. El stride `0xF0` está descartado, pero no
   se ha sustituido por otro modelo. **No generar banco.**
3. **JV-880:** resuelto en §4.2/§4.4 (tabla de 577 descriptores, `rootKey` confirmado y WAV = FCE‑DPCM
   exacto). Siguen PROVISIONAL el `loopType`, los bytes 14–17 del descriptor y la delimitación de
   zonas de nombres secundarias. **JV-1080:** su tabla de descriptores y la semántica de campos siguen
   PROVISIONAL; no se ha demostrado que sus BE24 usen la misma geometría FCE‑DPCM que JV-880.
4. **JD-990:** diff exacto de v1.01 en el banco y en las siete LUTs; tabla de muestras equivalente a la
   del JD-800 (no aparece con el esquema conocido).
5. **SC-88:** significado de los campos internos de los descriptores de 0x50C y 0xB6/0x14A bytes;
   por qué los bloques 0 y 1 no siguen la relación de byte-swap de los bloques 2–6.
6. **SC-155:** semántica del bloque de código desplazado (`ic@0xA38E`); si las waveroms de SCC-1A
   difieren de las de SC-55 solo en datos de samples o también en formato interno.
7. **MC-303:** semántica de los campos de los registros `0xD8`/`0x3C`, de los u32 de PTBD/RPBD y de
   las tablas nPTN/nRPS/arpegios.
8. **D-70 y JD-800:** división interna del patch en "4 tonos" (`lag=0x48` / `0x5C`) es un indicio
   estadístico, no una demostración.

---

## 9. Verificación de solo lectura

- Los únicos archivos escritos **dentro del repositorio** son este informe. Todos los scripts y
  volcados (`final_verify*.py/.out`, `verify_u_sysex.py`, `u_family_*`, `jd_family_*`, `jv_family_*`,
  `sc_family_*`, `mc303_*`) están en
  `C:\Users\ajaba\AppData\Local\Temp\opencode\`.
- No se ha tocado `rom_luts_and_patches_audit.md`, ningún motor, generador, `.cpp`, `.h`, `.ts`,
  `.js`, banco activo ni `PENDING`.
- No se han creado commits ni pushes; el estado previo de `git status --short` (modificaciones y
  archivos sin seguimiento preexistentes) se conserva, con la única adición de este archivo.


---

## Nota de actualización y estado aplicado en el código (2026-11-24)

- **§4.3 / §4.4 / §4.2 (JV-880, estado final 2026-11-24):** el antiguo off-by-one (`+3` vs `+4`) quedó corregido, pero esa corrección fue **superada**: los 129 registros son nombres de onda (base `4`, nombre en `+0`), la tabla canónica tiene 577 descriptores @`0x1E40` y los WAV son FCE‑DPCM exacto de las WaveROM descrambled con `width=8`. `Scripts\extract_and_build_jv880_bank.py` ya no usa `off + 4` ni mapeo determinista: implementa descrambling, DPCM, `rootKey` real y el kit desde `drumset.syx`. Se regeneró y revalidó `WebUI\public\banks\PENDING\Roland_JV880.abdbank` (**577** ondas, **129** tonos, **1** kit / **58** slots, **8.73 MB**, SHA256 `b225cd624e49396b002af8eea048da33d0b96d752ee0f1d69209f30c83aec57a`) y se copió byte a byte a `WebUI\public\banks\Roland_JV880.abdbank`.
- **§6.1 (MC-303 IC7 LUTs):** `ABDShared\Code\SynthEngines\StructuredRompler\RomplerLutTables.h` ya coincide byte a byte con las 6 LUTs verificadas en `IC7` (incluida `kPanCurve2CCC` de **129 bytes** en `0xFBF1..0xFC71`), y su cabecera ya documenta estos offsets físicos reales de `IC7`.

### 10. Contraste independiente (2026-11-24, solo lectura)

Revisión repetida contra los bytes de las ROMs y del código actual. Se confirman el inventario de §1, el interleave D-70, el descarte del stride `0xF0`, las 12 LUTs U, la geometría JD/JV/SC/MC-303 y las 6 LUTs de IC7. El banco JV-880 regenerado **ya no usa `off + 4`**: el script aplica descrambling `width=8`, FCE-DPCM y la tabla canónica de 577 descriptores (§4.2/§4.4 y nota final). Correcciones que prevalecen sobre el cuerpo donde haya contradicción:

- **P0 — §5.4 / §8.5 (byte-swap SC-88):** la afirmación "`v1.0.2` y `VL 1.04` están byte-swap ... con 0 diffs en cinco bloques" es **falsa para VL 1.04**. Verificado directamente contra `ControlROMSC88.bin`: `swap16(v1.0.2) == Control` da 0 diffs en `0x20000`, `0x30000`, `0x40000`, `0x50000` y `0x60000` (y 11731 en `0x70000`). `swap16(VL 1.04)` solo da 0 diffs en `0x30000`/`0x40000`; en `0x20000`=3299, `0x50000`=18586, `0x60000`=38045, `0x70000`=35263. En crudo, `v1.0.2` vs `VL 1.04` sí son idénticos en `0x30000`/`0x40000` y difieren en 0,1,2,5,6,7 (§5.4, línea 529, correcto). Las cabeceras VL de la línea 530 están byte-swap en crudo; tras `swap16` leen `GS-64 VER=3.00  SC-88VL` / `SC-88 BO` / `SC-88`.
- **P0 — §4.5 (LUTs JV880):** los offsets `0x03E9A7` / `0x03ED18` con SHA1 `fd2d7c03…` / `66af9f54…` son de **ROM2 v1.0.0**, no de v1.0.1 (referencia usada en el resto de §4). Verificado: en v1.0.1 esos offsets dan `aa14f570…` / `d3e185e8…`; las mismas tablas están en `0x03EAE5` / `0x03EE56` (`+0x13E`). La fila debe leerse como dos versiones.
- **P0 — alcance temporal:** la corrección del script JV-880 y la regeneración del banco `PENDING` documentadas arriba son **anteriores** a esta pasada; la auditoría original y la revisión de esta nota son solo lectura. El párrafo "los únicos archivos escritos ... este informe" se refiere a esa pasada original. La regeneración **definitiva** (577 ondas, SHA256 `b225cd62…`) está documentada en el primer bullet de esta nota; las cifras 233/129/3.64 MB de la nota anterior quedan **superadas**.
- **P1 — §2.5:** `'Acoust PianoY. '` empieza en `0x10050` en v1.00, v1.01 y v1.02; en v1.02 el byte previo `0x1004F` cambia de `0xFF` a `0x70`, por lo que se desplaza la ventana de 16 bytes, no el inicio de la cadena ASCII (la conclusión no cambia). **§2.1:** el slot 9 (`0x1C856`) tiene 16 bytes (`00` ×11, `42 13 3B 7F 00`); el byte de nombre en `+0x0A` es `0x00`, no `0x42`. El slot 127 contiene literalmente `' Service Mode                   '` (32 caracteres, no 28).
- **P2 — §0.1 / §3:** las 12 tablas U son byte-idénticas en **6 ROMs** (U-110 + 3 U-220 + 2 U-20); el hash de bloque `59696b60…` es común a las 5 ROMs U-220/U-20, mientras el bloque U-110 `@0xAA00..0xB100` da `c0c285ca…`. Los PROVISIONAL de §3.4/§3.5 ya son cerrables: v1.01 también difiere de v1.00 en 1 byte en `0x17E12` (`0x04→0x01`), y la LUT #0 de v1.01 está en `+0x56` (`0x2F2D5`, verificado); v1.02/1.04 usan `+0x5E` y v1.05 `+0x1E`.
- Los P0/P1/P2 de esta nota son **prioridades de la revisión**, no los de `ui_midi_params_audit.md:488/497/509,1052-1064` ni los de `DOCS/PLAN_SANEAMIENTO_PRE_FASE13.md:25-27`. El mapeo JV-880 samples ya **no** es PROVISIONAL (§4.2/§4.4); siguen siéndolo la semántica de las LUTs, los bytes 14–17 de los descriptores JV, la geometría real U-220/U-20, la semántica de `+9..+17` de las SR-JV80 y los campos SC-88/MC-303.

- **SR-JV80 (cierre 2026-11-24, corregido):** las 19 tarjetas de 8 MiB usan `width=8` y **sí FCE-DPCM de hardware**, el mismo códec que las WaveROM internas. La lectura PCM8 lineal previa quedó descartada: daba `maxDiff=1.24` y la tabla de nibbles (`0x43` en card01) es válida. Tras descrambled, los BE24 apuntan a los deltas y las tablas de patches/descriptores están al final de la imagen, con un layout de metadatos distinto del de JV-880. Verificado ROM ID/fecha en 19/19 y CS del nombre en 19/19. Detalle completo en `jv880_srjv80_and_sc_architecture.md` §6; se generaron **19 bancos propios** (`roland_sr_jv80_*`) con `maxDiff <= 0.24805`, sin mezclarlos con el banco interno.
