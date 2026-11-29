# 7. Plan de port del sampler Akai S5000/S6000 a ABDMCX0X

Estado: **aprobado y en ejecución**. Fase 0, 0.5 y 1 completadas; Fase 2
aplicada en el registro (build headless bloqueado por trabajo ajeno en
`TrDrums`); Fases 3–5 pendientes.

## Principio rector

Este port es de **comportamiento**, no de binario. La ROM analizada en los
documentos `01`–`06` demuestra la semántica expuesta por el OS (filtro, tres
envolventes, LFOs, FX, tareas de control y carga de coeficientes Q14 a un DSP
externo), pero **no contiene el bucle sample-a-sample ni LUTs identificables**.
Por tanto:

- Se reimplementa la función audible con primitivas propias y de `ABDShared`.
- No se copian bytes, tablas, curvas, presets ni desensamblado de la ROM.
- No se promete compatibilidad bit-exacta; se promete semántica y control.
- La fidelidad se mide como **equivalencia funcional**: misma entrada de
  parámetro → salida cercana, dentro de una tolerancia declarada. El objetivo
  es renderizar canciones antiguas con un sonido prístino y cercano a la
  librería original, no fabricar un clon bit a bit.

## Objetivo concreto

Nuevo motor `ISoundEngine` con `typeId = "akai_s56_synth"`, registrado en la
**ranura 13** de `McxEngineRegistry` (libres: 13, 14 y 15; la 12 ya es MinMg).
Perfil inicial: reproductor PCM con zonas, filtro, `AMP`/`FILT`/`AUX`, LFO 1/2
y envíos FX. Sin `TIME STRETCH` en la primera versión.

## Datos y evidencia en el repo (verificada)

| Hecho | Consecuencia para el plan |
| --- | --- |
| `McxEngineRegistry::kMaxEngineTypes == 16`, slot 12 = `minimoog_synth` | Hay sitio para el slot 13 sin cambiar el límite |
| `EmaxSoundEngine` ya implementa zonas PCM, AHDSR, Fc/Q, LFO, pan y `WavePool` | Es la plantilla más cercana; no empezar de cero |
| `StructuredRompler` aporta `RomplerWavePool`, `RomplerVoicePool`, envolventes de 5 etapas y 6 modelos de filtro | Reutilizar infraestructura; no duplicar pools |
| `McxRackSlot.h` ya tiene reverb, delay y chorus en 8 bahías | Los FX de Akai se mapean a presets propios del rack |
| `McxEngineCatalogDefaults.ts` llega hasta el índice 12 | El catálogo del host se fusiona (`mergeEngineCatalog`), así que no hace falta tocar WebUI para registrar el slot |
| No hay samples S5000/S6000 en `_RESOURCES` | La ingesta de samples es una fase separada, posterior al motor |

## Fase 0 — Contrato de comportamiento (sin DSP todavía)

**Estado: completado.** Contrato validado contra
`parameter_dictionary.schema.json` (46 parámetros) y tablas de conversión
documentadas en [`10_curvas_y_q14.md`](10_curvas_y_q14.md).

**Entregables**

1. Este documento y el índice actualizado en `README.md`.
2. `ABDShared/Contracts/akai_s5000_parameter_spec.json`, con el mismo esquema
   que `emu_emax2_parameter_spec.json`, derivado del manual público y de los
   nombres de parámetro del OS. Incluir: `Cutoff Freq`, `Resonance`,
   `FILTER TYPE`, `AMP/FILT/AUX ENVELOPE`, `LFO 1/2` (`Rate`, `Depth`, `Delay`,
   `Sync`, `Re-trigger`), `Reverb Type/Decay/Level/Pan`, `Delay Time`,
   `Chorus Type`, envíos `FX1/FX2`. La revisión del editor S56K
   ([`09_fuente_editor_s56k.md`](09_fuente_editor_s56k.md)) añade como campos
   de ingesta la afinación fraccional, el modo de reproducción, la nota raíz
   entera y el margen de 15 muestras tras el bucle.
3. Tabla de conversión documentada: porcentaje/byte de usuario ↔ normalizado
   ↔ Q14 (`0x4000 = 1.0`). La escala Q14 es observada en el OS; la curva se
   deriva por fórmulas propias, no por tablas del ROM.
4. Para cada curva: rango, unidad, fuente (`manual`, `OS`, `derivada`,
   `sin medir`) y tolerancia de equivalencia. Si no hay fuente, el valor queda
   marcado como `sin medir`, nunca como cero.

**Regla:** los nombres de parámetro son especificación funcional; los valores
de tabla del ROM no se transcriben. Se prefiere una fórmula matemática; una LUT
solo se acepta si está generada por nuestro código o si la fórmula no alcanza
la tolerancia / su coste de CPU es significativamente mayor.

## Fase 0.5 — Equivalencia funcional (fórmula primero, tabla solo si compensa)

**Estado: completado.** Curvas centralizadas en
`ABDShared/Code/SynthEngines/AkaiS56/AkaiS56Curves.h/.cpp`; arnés
`ABDShared_AkaiS56Equivalence_Tests` con 80 checks en verde. No se creó ninguna
LUT: el error máximo frente al oráculo fue 5.232e-07, muy por debajo de la
tolerancia declarada. Informe en [`10_curvas_y_q14.md`](10_curvas_y_q14.md).

**Objetivo:** que, para el mismo valor de parámetro, nuestra curva produzca un
resultado relativamente similar al que el OS obtiene de su tabla. No se busca
bit-exactitud; se busca que la librería renderizada se reconozca como la misma
familia sonora sin perseguir una copia perfecta. El "calor" se añade después por
otra vía; aquí solo se preserva la respuesta del instrumento.

**Oráculo, no material de implementación.** La ROM se consulta solo offline
para medir la relación parámetro → valor/coeficiente. Ese oráculo **no entra en
`ABDShared`**, no se versiona como tabla y no se copia en el código. En el repo
queda únicamente el informe agregado: error máximo, media y percentiles por
curva. Si mañana hay equipo real o audio de referencia, el mismo arnés sirve
para calibrar contra la máquina en vez de contra el binario.

**Regla de oro:** `fórmula propia → validación contra el oráculo → tolerancia
documentada`. Si la fórmula no alcanza la tolerancia, se permite una LUT
generada por nosotros con la misma función y cuantización declarada. Si el coste
de CPU de la fórmula es significativamente mayor, también se permite una LUT
propia. Es un principio práctico, no una prohibición absoluta de tablas; lo
prohibido es copiar la tabla de la ROM.

| Curva | Forma preferida | Métrica | Tolerancia orientativa |
| --- | --- | --- | --- |
| `Cutoff Freq` | `hz = hzMin * 2^(octavas * x)` en dominio logarítmico | Error en octavas y en Hz | ≤ 1/24 octava (~3 %), media < 1 % |
| `Resonance` | `Q = qMin + (qMax - qMin) * x^k` | Error relativo de Q y pico | ≤ 5 % o ±0,3 dB |
| `AMP/FILT/AUX` | AHDSR con tiempos exponenciales propios | Error de tiempo por etapa | ≤ 10 % (≤ 15 % en etapas largas) |
| `LFO 1/2 Rate/Depth` | Rate logarítmico, Depth lineal/curva declarada | Error de frecuencia y amplitud | ≤ 3 % / ≤ 5 % |
| `Reverb Decay`, `Delay Time` | Curvas propias del rack | Error de tiempo declarado | ≤ 10 % / ≤ 5 % |
| `Chorus` | Parámetros del algoritmo del rack | Comparación perceptual documentada | Sin cifra ROM; declarar `sin medir` si aplica |

Estas cifras son orientativas: se fijan en el contrato **antes** de escribir el
DSP. Una curva que no se pueda medir se marca `sin medir`; nunca se inventa un
valor para rellenar el hueco.

**Dónde vive el ajuste.** Todo mapeo queda en un único par de ficheros,
`AkaiS56Curves.h/.cpp`, con el mismo espíritu que `S950CalibrationTests.inc`:
"no medido" se declara como desconocido y nunca como cero. Cambiar una curva no
debe obligar a tocar el filtro, la envolvente ni el renderizador.

## Fase 1 — Núcleo DSP propio (`ABDShared`)

Directorio: `ABDShared/Code/SynthEngines/AkaiS56/`, con todos los ficheros C++
por debajo de 300 líneas (máximo real: 267), siguiendo el patrón de `Emax/`.

**Estado: completado.** La implementación consolidó voz/PCM, envolventes y LFO
en `AkaiS56Core.h/.cpp` y `AkaiS56SoundEngineRt.cpp` en lugar de cuatro ficheros
separados; el filtro vive en `AkaiS56Filter.h` y usa `abd::dsp::FilterTpt` con
modos LPF/HPF/BPF y la Q derivada en `AkaiS56Curves`, no el H-Chip de Emax.
El target `ABDShared_AkaiS56SoundEngine_Tests` pasa 44/44 checks y `ctest -R
AkaiS56` pasa 3/3 (curvas, motor y perfiles FX). `renderBlock` no asigna memoria
ni toma locks.

| Fichero | Responsabilidad |
| --- | --- |
| `AkaiS56Core.h/.cpp` | Estado de voz, zonas, root key, loop, glide y room de modulación |
| `AkaiS56Curves.h/.cpp` | Único punto de ajuste: parámetro → valor, con fuente, tolerancia y estado `sin medir` |
| `AkaiS56Voice.cpp` | Reproducción PCM con `RomplerWavePool`, interpolación y loop |
| `AkaiS56Filter.cpp` | Filtro propio: LPF/HPF/BPF + `FILTER TYPE`; fórmula validada, o LUT generada si compensa |
| `AkaiS56Envelope.cpp` | Tres envolventes (`AMP`, `FILT`, `AUX`) con etapas y re-trigger |
| `AkaiS56Lfo.cpp` | LFO 1/2 con `Rate`, `Delay`, `Sync`, forma de onda y enrutado |
| `AkaiS56SoundEngine.h/.cpp` | `ISoundEngine`: identidad, presets propios, JSON de estado y control inputs |
| `AkaiS56SoundEngineRt.cpp` | `noteOn`/`noteOff`/`renderBlock`, sin asignaciones ni locks |

Reutilizar: `ISoundEngine`, `RomplerWavePool`, `RomplerVoicePool`,
`abd::dsp` de `ABDShared/Code/DspCore` y el router de modulación existente.
No reutilizar el filtro H-Chip de Emax como si fuera el de Akai: es un modelo
E-mu; serviría como referencia de estilo de código, no de sonido.

## Fase 2 — Integración en ABDMCX0X

Estado: **integrado en el código, con verificación de host pendiente**. El
registro ya usa `kAkaiS56TypeIndex = 13`, 64 instancias preasignadas, attach del
`WavePool` y descriptor con `supportsBankArchives: true`. El build headless de
`ABDMCX0X_Core` no cierra por errores preexistentes en
`ABDShared/Code/SynthEngines/TrDrums/` (ficheros untracked, trabajo ajeno):
faltan `PcmOneShotBank`, `Tr808DspCore` y helpers `mini_json`. No se han tocado
esos ficheros y no se ha ejecutado `build.bat full`.

1. `ABDShared/Code/SynthEngines/CMakeLists.txt`: nueva librería estática
   `ABDShared_AkaiS56Synth` con alias `ABDShared::AkaiS56Synth`, enlazada a
   `SynthEngines`, `StructuredRompler`, `SynthCore`, `DspCore` y `DspEffects`.
2. `ABDMCX0X/CMakeLists.txt`: enlazar el target nuevo a `ABDMCX0X_Core`.
3. `Source/DSP/Core/McxEngineRegistry.h/.cpp`: constante
   `kAkaiS56TypeIndex = 13`, array de 64 instancias preasignadas, attach del
   `WavePool`, descriptor con `supportsBankArchives: true`, registro explícito
   en el slot 13. Si se añaden fuentes `.cpp` propias del plugin, declararlas
   en `DspSources.cmake`.
4. `Source/Plugin/McxEngineBridgeHelpers.h` y puentes WASM: el catálogo ya se
   construye desde el registro, por lo que no se requiere cambio en WebUI.
5. Presets de fábrica propios (`akai_s56_init`, `akai_s56_piano`,
   `akai_s56_pad`, `akai_s56_bass`), sin copiar nombres ni datos de presets
   originales.

**Fuera de alcance en esta fase:** panel WebUI dedicado, carátula y menús
espejo del OS. Si se quiere, será una fase posterior explícita.

## Fase 3 — Efectos

No portar algoritmos de FX desde la ROM. El análisis completo está en
[`08_fx_rom_vs_rack.md`](08_fx_rom_vs_rack.md): la ROM confirma un procesador de
FX externo (`EB20`, `RCB_FXDSP`) y un catálogo de variantes con nombre, pero no
el bucle sample-a-sample. Por eso se reutilizan los motores existentes mediante
**perfiles de datos**, el mismo patrón que `ReverbProfile.h` y
`RolandGsMc303FxProfile.h` ya usan en `McxOutputAndFx.cpp`.

**Estado: completado.** `ABDShared/Code/DspEffects/profiles/AkaiS56FxProfile.h`
es data-only (`kMeasuredHardware = false`, tolerancia declarada del 10 %): 11
reverbs, 17 variantes de modulación y 3 retardos con `find` que devuelve
`nullptr` para ids desconocidos. `McxOutputAndFx` añade `setAkaiReverbUnit`,
`setAkaiModVariant` y `setAkaiDelayVariant`, que configuran los motores ya
existentes sin tocar `McxRackEngineType` ni el catálogo WebUI. Reserva:
`REVERB 1..4` → slots 0..3, MOD → slot 4, retardo → slot 5. El enrutado de
envíos sigue bajo control del llamador. El target
`ABDShared_AkaiS56FxProfile_Tests` pasa 18/18 y `ctest -R AkaiS56` 3/3.

| Semántica Akai | Destino propuesto | Cambio |
| --- | --- | --- |
| `REVERB 1..4` + 11 tipos de sala | `ZitaReverb` / `SchroederReverb` | Cuatro instancias con perfil `size/decay/damping/pre-delay/pan` |
| `DELAY FX`, `L/R Delay Time`, `TAPE ECHO` | `StereoDelay` / `TapeDelay` | Perfil de modo, tiempo, feedback y recorte |
| `CHORUS 1`, `FAST`, `SUBTLE`, `BUBBLE`, `PHASEY` | `DspStereoChorus` | Perfil de rate/depth/wave/phase/spread; feedback solo si hace falta |
| `CLASSIC/MILD/DEEP/WATER FLANGE` | `DspFlanger` | Perfil de rate/depth/base delay/feedback/phase |
| `CLASSIC/DEEP/BUBBLE/REZO PHASE`, `BI-PHASE` | `DspPhaser` | Perfil de stages/feedback/simetría/fase estéreo |
| Envíos `FX1/FX2`, `DIST/EQ` | Envíos y slots ya existentes | Solo mapeo de enrutado |

**No se añade un `McxRackEngineType` por programa.** Solo si un perfil no
alcanza la equivalencia funcional se extiende el motor existente con un control
concreto (`setFeedbackNorm` en chorus, una forma de onda adicional, una cola de
sala modulada). Eso se documenta como diseño propio, no como copia del ROM.

`TIME STRETCH` queda para una fase posterior: es un algoritmo distinto del
bucle básico de sampler y no hay evidencia de su DSP en este binario.

## Fase 4 — Ingesta de muestras

Hoy no hay samples S5000/S6000 en el repo, solo el OS. Dos vías:

1. **Inmediata para tests:** generar un `.abdbank` sintético con WAV propios
   (seno, ruido, impulso, loop) y usarlo para validar zonas y envolventes.
2. **Para contenido real:** convertidor offline de `.AKP`/discos S1000 a WAV
   y después a `.abdbank`, apoyado en la especificación pública del formato
   AKP y en el pipeline ya existente de bank packing. Detector en
   `ABDNeuModMakr`, patrón `emax2_disk`. Sin tocar el DSP en tiempo real.

El editor S56K ([`09_fuente_editor_s56k.md`](09_fuente_editor_s56k.md))
precisa restricciones para ese convertidor: hasta 99 keygroups, 1–4 capas de
velocidad, rango A0–G9, exportación a 44,1/48 kHz, un bucle forward con
rebase de límites y 15 muestras de guarda, y rechazo explícito de diseños no
reconocidos en vez de inventar valores.

### Implementación (Fase 4 cerrada)

El convertidor vive en `ABDNeuModMakr` y el puente de carga en `ABDShared`; los
motores siguen en `ABDShared` y no se ha creado ningún `McxRackEngineType`.

- `src/core/abdbank/akaiS56Bank.ts` deriva del `.AKP` un bloque **`akaiS56`**
  data-only dentro de `manifest.json`: `engineTypeId`, `schemaVersion`,
  `loopGuardFrames = 15`, los 46 parámetros en `stateJson` y hasta 99 zonas
  (keygroup × capa de velocidad). `provenance` declara
  `measuredHardware: false` y `tolerance: 0.10`.
- `cli/export/akaiS56AkpSource.ts` recupera el RIFF `APRG` original desde
  `.akp` o desde la entrada `.akp` de un ZIP. `convert --to abdbank` lo
  envía como `ExportPresetOptions.akaiProgram`, sin alterar la ruta genérica
  para otros formatos.
- `builder.ts` acepta `manifestExtra` (objeto o función con el mapa
  `sampleName -> waveId`). El manifiesto sigue siendo la primera entrada del
  ZIP y se serializa compacto; las claves canónicas v1.0.0 no cambian.
- `AkaiS56BankLoader` valida la guarda exacta de 15 frames, aplica `stateJson`
  mediante `deserializeStateJson` (46 parámetros), adquiere las olas bajo
  demanda y reparte las zonas por nota y velocidad (`findZone` usa ahora
  `velocity01 + 0.25 * accent01`). Las olas se adoptan con
  `adoptWaveHandles`, fuera del hilo RT.
- El host (`McxMultiBankManager::loadAkaiProgramToPart` y
  `McxAudioProcessor::loadBankFromMemory`) detecta el bloque, selecciona el
  motor por su `engineTypeId` en la parte enfocada y no aplana el banco como
  un tone de rompler. No hay WebUI nueva en v1.
- Rechazo explícito: tasas fuera de 44,1/48 kHz, índice de zona fuera de
  0..98, `waveId` no resuelto, `loopGuardFrames != 15` y `schemaVersion != 1`.
  El exceso de keygroups se contabiliza, nunca se trunca en silencio.

Tests: `ABDShared_AkaiS56BankLoader_Tests` (guarda, 46 parámetros, dos zonas
por velocidad, signo de PCM) y `tests/akai_s56_abdbank.test.ts` (round-trip
`.AKP`, límite 99, notas 21..127, 44,1/48 kHz, `.abdbank` con manifiesto
compacto primero y emparejamiento de WAV hermanos en el intake). Todos los
fixtures son sintéticos. Verificación CLI end-to-end: `nmm convert <programa.akp>
--to abdbank` produce un ZIP cuyo `manifest.json` trae el bloque con 4 zonas y
`loopGuardFrames = 15`.

## Fase 5 — Verificación y criterios de aceptación

- Test target nuevo tipo `AkaiS56SoundEngineTests`, añadido a CTest.
- Test de equivalencia `AkaiS56EquivalenceTests`: evalúa cada curva en puntos
  fijos del rango y comprueba el error contra el oráculo offline cuando esté
  disponible; si no lo está, verifica propiedades (monotonía, extremos,
  continuidad) y que `sin medir` no se convierta en cero.
- Pruebas con señales sintéticas: respuesta de filtro, curvas de las tres
  envolventes, LFO sync/re-trigger, zonas por nota, loop y silence.
- Comprobación auditiva documentada: pitch, imagen estéreo, release y bucles,
  además de las transiciones entre zonas; el editor S56K tampoco emula estos
  parámetros en PC ([`09_fuente_editor_s56k.md`](09_fuente_editor_s56k.md)).
- Comprobación de ausencia de NaN/Inf, cero asignaciones en `renderBlock`,
  estabilidad de 44,1 a 192 kHz y bloques de 32 a 4096 samples.
- Build headless de `ABDMCX0X_Core` y del target de tests. **No ejecutar
  `build.bat full` salvo petición explícita.**
- Cada fichero C++ nuevo por debajo de 300 líneas.
- Sin `git add`, `commit` ni `push`.

| Criterio | Hecho |
| --- | --- |
| El motor aparece en el catálogo del host en el slot 13 | Registro + descriptor |
| carga un `.abdbank` y suena con zonas/root key/loop | `WavePool` + tests |
| Cutoff/Resonance y los tres envíos responden a parámetros propios | Tests de parámetros |
| Reverb/delay/chorus se seleccionan desde el rack mediante perfiles propios | `AkaiS56FxProfile` + mapeo documentado |
| Cada curva cumple su tolerancia frente al oráculo, o está marcada `sin medir` | Informe agregado + `AkaiS56EquivalenceTests` |
| No hay tablas ni bytes de la ROM en el código; las LUTs, si existen, son generadas por nosotros | Revisión de diff |
| CTest verde y build headless verde | CTest Akai 4/4 verde; `ABDMCX0X_Core.lib` compila |

## Decisiones pendientes (no bloquean el inicio)

1. Modelo exacto de `FILTER TYPE`: el OS da nombres, no curvas. Propuesta:
   LPF/HPF/BPF con derivación matemática; ajustar con el informe de
   equivalencia, no solo a oído.
2. Forma de las envolventes: el manual da parámetros; la curva exacta no está
   en el bin. Propuesta: AHDSR con curvas propias documentadas y tolerancia
   declarada en `AkaiS56Curves.h`.
3. Nivel de fidelidad de los presets de FX: perfiles propios, no byte
   a byte.
4. Panel WebUI Akai: fase independiente si se quiere paridad visual.

## Línea de parada

Si en cualquier punto la implementación exigiera copiar una tabla, un preset o
un algoritmo del ROM, se para y se documenta la carencia en vez de copiar. Si la
fórmula no llega a la tolerancia o sale demasiado cara en CPU, se genera una
LUT propia a partir de esa fórmula: es una decisión de ingeniería, no una
concesión de clean-room. El objetivo es un sampler usable y coherente con la
familia S5000/S6000, no una emulación imposible con los recursos disponibles.
