# 8. Efectos de la ROM frente al rack de ABDMCX0X

Estado: **análisis completado e implementación de Fase 3 aplicada**. Ver
§"Implementación de la Fase 3" al final.

## Pregunta

La ROM contiene nombres de efectos. ¿Eso significa que sus algoritmos son
distintos de los que ya tenemos, y conviene crear motores nuevos o dar varios
comportamientos a los existentes?

## Respuesta corta

Los **nombres y la organización** son distintos; las **familias DSP** son las
mismas que ya tenemos. La ROM no contiene el bucle sample-a-sample: el OS es el
lado de control y manda parámetros a un procesador de FX externo. Por tanto, no
podemos copiar "el algoritmo Akai", pero sí reproducir su **catálogo de
comportamientos** con los motores actuales más tablas de perfil propias.

**Decisión recomendada:** reutilizar primero. Añadir un perfil de datos por
familia y, solo si la equivalencia falla, extender un motor existente con uno o
dos modos. No crear un tipo nuevo de rack por cada nombre de efecto.

## Evidencia nueva de la ROM

Para este análisis se ha vuelto a pasar Ghidra headless sobre el mismo binario
y se ha escaneado la imagen en busca de cadenas ASCII. No se ha copiado ninguna
tabla ni byte de coeficientes al código.

### Procesador de FX externo

| Cadena | Offset | Lectura |
| --- | --- | --- |
| `No EB20 MultiFX processor is installed` | `0x9F403` | Los FX dependen de una tarjeta/procesador opcional (`EB20`) |
| `Sorry ! The FX pages cannot be accesed` | `0x9F42D` | Sin ese hardware, la UI de FX no se abre |
| `TCB_FXSERVICE` | `0xF2296` | Tarea del RTOS dedicada al servicio de FX |
| `RCB_FX` | `0xF239E` | Recurso/callback de FX |
| `RCB_FXDSP` | `0xF23D5` | Recurso/callback explícito del DSP de FX |
| `Illegal delay specified by ISR` | `0xF271D` | La ISR gestiona retardos por interrupción |

Esto refuerza lo ya visto en `03_evidencia_dsp_y_coeficientes.md`: el x86
calcula y sube coeficientes a un DSP; el audio no está en este bin.

### Parámetros confirmados

| Familia | Cadenas | Offsets |
| --- | --- | --- |
| Reverb | `Reverb Type`, `Pre-Delay`, `Reverb Decay`, `Reverb Time`, `Reverb Level`, `Reverb Pan` | `0xBBC70`–`0xBC276` |
| Delay | `Delay Type`, `Delay Time`, `L Delay Time`, `R Delay Time`, `DELAY/ECHO` | `0xBD400`–`0xBDFE7` |
| Modulación | `Mod FX Type`, `MOD FX`, `FX1/FX2 MOD/ECH` | `0xBA132`–`0xDCB66` |
| Enrutado | `FX1 SEND`, `FX1 DIST/EQ`, `FX1 REVERB`, `FX2 ...` | `0xDCB04`–`0xDCB74` |
| Stretch | `TIME STRETCH`, `Stretch Amount`, `STRETCH SAMPLE`, `T-STRETCH` | `0xC9146`–`0xCE3D4` |

`REVERB 1` … `REVERB 4` (`0xB8916`–`0xBBED3`) son **cuatro unidades de reverb**
con niveles y pan propios; dentro de cada una, `Reverb Type` elige el programa.

### Programas con nombre

| Familia | Nombres encontrados | Offsets |
| --- | --- | --- |
| Chorus | `CHORUS 1`, `FAST CHORUS`, `SUBTLE CHORUS`, `BUBBLE CHORUS`, `CHORUS WHIRL`, `PHASEY CHORUS` | `0xDC32E`–`0xDC39E` |
| Flange | `CLASSIC FLANGE`, `MILD FLANGE`, `DEEP FLANGE`, `WATER FLANGE` | `0xDC3AE`–`0xDC3EE` |
| Phase | `CLASSIC PHASE`, `DEEP PHASE`, `BUBBLE PHASE`, `REZO PHASE`, `PHASER 1`, `PHASER 2`, `BI-PHASE` | `0xDC3FE`–`0xDD999` |
| Eco | `TAPE ECHO`, `MOD/ECHO`, `MOD/ECHO + REV` | `0xDC590`, `0xDC922`–`0xDC93D` |
| Reverb | `TIGHT ROOM`, `SMALL ROOM`, `LIVE ROOM`, `LARGE ROOM`, `SMALL HALL`, `LARGE HALL`, `BRIGHT HALL`, `DISTANT HALL`, `LONG HALL`, `RATTLE HALL`, `SPACE HALL` | `0xDC5DF`–`0xDC679` |

Estos nombres son una especificación de **variantes**, no prueba de once núcleos
DSP distintos. La lectura natural es un número pequeño de algoritmos con curvas
y valores de fábrica diferentes.

## Qué tenemos ya en el repo

| Ya existe | Capacidad | Referencia |
| --- | --- | --- |
| `ReverbProfile.h` | 10 reverbs sobre **un solo** `SchroederReverb`, con tabla de datos y `paramIndex` por variante | `ABDShared/Code/DspEffects/profiles/ReverbProfile.h` |
| `RolandGsMc303FxProfile.h` | 8 reverb + 8 chorus/macros que configuran `ZitaReverb`, `StereoChorus`, `Flanger` y `StereoDelay` | `ABDShared/Code/DspEffects/profiles/RolandGsMc303FxProfile.h` |
| `McxOutputAndFx::setReverbMacro` / `setChorusMacro` | Cambia el comportamiento del rack **sin añadir tipos al enum** | `Source/DSP/FX/McxOutputAndFx.cpp` |
| `DspStereoChorus` | Speed, widths, base delay, phase, wave (tri→sin) y spread | `ABDShared/Code/DspEffects/DspStereoChorus.h` |
| `DspFlanger` | Rate, depth L/R, base delay L/R, phase y feedback | `ABDShared/Code/DspEffects/DspFlanger.h` |
| `DspPhaser` | Rate, depth, feedback, base freq, número de etapas, simetría y fase estéreo | `ABDShared/Code/DspEffects/DspPhaser.h` |
| `DspStereoDelay` | Modos `Stereo`, `Cross`, `Mono`, `PingPong`, tiempos L/R, feedback y filtros | `ABDShared/Code/DspEffects/DspStereoDelay.h` |
| `DspTapeDelay` / `DspAnalogTapeDelay` | Eco con carácter de cinta | `ABDShared/Code/DspEffects/` |

`McxRackEngineType` ya llega a `Count == 31` (tipos útiles `0..30`). Crear un
valor nuevo por programa Akai obligaría a tocar el enum, puentes y catálogos;
el patrón de perfil evita todo eso.

## Valoración: reutilizar con comportamientos múltiples

| Familia Akai | Destino propuesto | Cambio necesario |
| --- | --- | --- |
| `TIGHT ROOM` … `SPACE HALL` | `ZitaReverb` o `SchroederReverb` | Perfil de tamaño/decay/damping/pre-delay/pan. Cuatro instancias para `REVERB 1..4` |
| `CHORUS 1`, `FAST`, `SUBTLE`, `BUBBLE` | `DspStereoChorus` | Perfil de rate/depth/wave/phase/spread. Si `BUBBLE` lo pide, ampliar `setWaveNorm` con una curva más |
| `PHASEY CHORUS` | `DspStereoChorus` + un poco de feedback | Añadir `setFeedbackNorm` al chorus si hace falta; no un motor nuevo |
| `CLASSIC/MILD/DEEP/WATER FLANGE` | `DspFlanger` | Perfil de rate/depth/base delay/feedback/phase |
| `CLASSIC/DEEP/BUBBLE/REZO PHASE`, `BI-PHASE` | `DspPhaser` | Perfil de stages/feedback/wave symmetry/stereo phase; `BI-PHASE` puede ser dos fases en paralelo con fase invertida |
| `TAPE ECHO`, `MOD/ECHO` | `DspStereoDelay` o `DspTapeDelay` | Perfil de modo/tiempo/feedback/recorte; `MOD/ECHO` añade un LFO al retardo |
| `FX1/FX2 SEND`, `DIST/EQ` | Envíos y slots ya existentes (`Saturation`, `MidasEq`, `RolandToneEq`) | Solo mapeo de enrutado |

**No se crea un algoritmo nuevo en la primera pasada.** Se crea un perfil y se
mide. Los nombres "RATTLE HALL", "WATER FLANGE" o "REZO PHASE" se tratan como
objetivos de ajuste: si el perfil no llega, se añade un control al motor
existente. Eso es una extensión pequeña y localizada, no un clon del DSP de la
ROM.

## Propuesta concreta de implementación

1. **`ABDShared/Code/DspEffects/profiles/AkaiS56FxProfile.h`**, data-only:
   - `ReverbVariant { id, name, sizeNorm, decayNorm, dampingNorm, preDelayNorm, panNorm }`
     para los 11 nombres de sala.
   - `ModVariant { id, name, family, rateNorm, depthNorm, feedbackNorm, baseDelayNorm, waveNorm, phaseNorm, stages }`
     para chorus/flange/phase.
   - `DelayVariant { id, name, mode, timeNorm, feedbackNorm, hiCutNorm, tape }`.
   - `findReverb`, `findMod`, `findDelay` devuelven `nullptr` si el id no existe,
     igual que `ReverbProfile::find`. Nunca un perfil inventado en silencio.
2. **`McxOutputAndFx`**: funciones `setAkaiReverbVariant` / `setAkaiModVariant` /
   `setAkaiDelayVariant`, con el mismo estilo que `setReverbMacro` y
   `setChorusMacro`. Configuran los motores existentes; no cambian
   `McxRackEngineType`.
3. **Cuatro reverbs simultáneas**: reservar cuatro slots del rack, uno por
   `REVERB 1..4`, cada uno con su `Reverb Type`, `Level` y `Pan` propios.
4. **Sin WebUI dedicada**: los perfiles se exponen como parámetros del motor
   Akai y como presets del rack; el catálogo del host sigue sin tocarse.
5. **Verificación**: tests de ids, rangos y estabilidad; después equivalencia
   funcional con el oráculo de la Fase 0.5 para `Reverb Time`, `Delay Time`,
   `Mod FX Type` y niveles. Ninguna tabla de la ROM entra en el perfil.

## Cuándo sí crear un motor específico

Solo si, tras el perfil, sigue habiendo una diferencia audible que no se pueda
resolver con los controles existentes. En ese caso se crea **un** módulo nuevo
pequeño y localizado, por ejemplo `AkaiS56HallTail.h` o una extensión de forma
de onda en `DspStereoChorus.h`, y se documenta como decisión de diseño propia.
No se crea un motor por cada cadena del OS.

`TIME STRETCH` queda fuera: no es un efecto de modulación ni de reverberación y
su DSP tampoco está demostrado en este binario.

## Línea de clean-room

Las cadenas y rangos de parámetro son especificación funcional. Los números de
los perfiles se derivan con nuestras fórmulas y criterios de equivalencia; no se
transcriben coeficientes, tablas ni presets del ROM. Si un perfil necesita un
valor que solo se pueda obtener copiando la tabla, se para y se documenta.

## Implementación de la Fase 3

**Perfil.** `ABDShared/Code/DspEffects/profiles/AkaiS56FxProfile.h` es data-only:
11 variantes de reverb, 17 de modulación (6 chorus, 4 flange, 7 phase) y 3 de
retardo. Declares `kMeasuredHardware = false` y `kTolerance = 0.10f`. Los ids son
propios (`0..N`), no direcciones de la ROM. Las cifras salen de reglas lineales
explícitas en el fichero (`size/decay/damping/pre-delay` según tamaño de sala;
`rate/depth/feedback` según familia y carácter del nombre), con sesgos semánticos
documentados para `BRIGHT`, `DISTANT`, `BUBBLE`, `WATER` y `REZO`. No hay ningún
coeficiente transcrito. Los tres `find` devuelven `nullptr` si el id no existe.

**Host.** `McxOutputAndFx` añade `setAkaiReverbUnit`, `setAkaiModVariant` y
`setAkaiDelayVariant`, con sus getters. Configuran únicamente motores existentes:

| Perfil | Motor real | Parámetros aplicados |
| --- | --- | --- |
| Reverb | `ZitaReverb` en slot 0..3 | decay, damping, size, pre-delay, corte y nivel |
| Chorus | `BbdChorus` en slot 4 | rate, depth, spread/fase |
| Flange | `Flanger` en slot 4 | rate, feedback, depth, retardo base |
| Phase | `Ms2000Phaser` en slot 4 | rate, depth, feedback |
| Retardo | `StereoDelay` o `SpaceEcho` en slot 5 | modo, tiempo, feedback, recorte, cadena |

`MOD/ECHO + REV` usa `setSlotChainTarget` para encadenar el retardo a un unit de
reverb, sin motor nuevo. El enrutado de los cuatro buses de envío no se reescribe:
sigue siendo decisión del llamador mediante `setSendSlotTarget`. El campo `panNorm`
se conserva en el perfil pero no se aplica porque el chassis no expone pan por
slot; está marcado como reservado, no como cero medido.

**Límites conocidos.** El `Ms2000Phaser` del chassis tiene cuatro etapas fijas:
`BI-PHASE` (6 etapas en el perfil) se aproxima con fase y realimentación. El
número de etapas y el pan quedan como datos de especificación a la espera de una
extensión pequeña del motor existente, no de un clon del DSP externo. No hay
panel WebUI Akai: el catálogo del host sigue intacto.

**Verificación.** `ABDShared_AkaiS56FxProfile_Tests` pasa 18/18 checks (ids,
rangos, completitud de catálogos, monotonicidad de tamaño, reglas semánticas y
encadenamiento). `ctest -R AkaiS56 -C Release` queda 3/3 en verde.
`McxOutputAndFx.cpp` se comprobó aisladamente con `cl /Zs /std:c++20` (salida
limpia). El build global de `ABDMCX0X_Core` sigue sin cerrar por los errores
preexistentes de `TrDrums` (`mini_json::readDouble`), ajenos a esta fase.
