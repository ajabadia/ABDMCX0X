# Decisión de motor y plan propuesto

## 1. Decisión

**Crear un motor nuevo inspirado en E-mu EIII/EOS, no adaptar `EmaxSoundEngine` mediante fork.**

`EmaxSoundEngine` es el vecino más cercano y ya resuelve una parte real del problema: tiene `Layer layers[2]` por voz, `Zone.primary`/`Zone.secondary` y `voiceIndex` 0/1/2…99 para primary/secondary/both. Lo que no contempla son otros elementos que definen EIII/EOS.

| Capacidad | `EmaxSoundEngine` | EIII / EOS |
|---|---|---|
| H-chip filter + VCF AHDSR | Sí | Sí |
| LFO rate/delay/variation + velocity routings | Sí | Sí |
| Pan y chorus | Sí | Sí |
| Primary/Secondary por nota | Sí (2 layers + `voiceIndex`) | Sí (EIII) |
| Crossfade/switch velocity, posicional y realtime | No | Sí |
| Flags de zona (disable loop/side, gate/trigger, solo, nontranspose) | Parcial | Sí |
| Aux envelope con destino enrutable | No | Sí |
| Envolventes rate/level de 6 etapas con niveles firmados | No | Sí (EOS) |
| Matriz de cords | No | 24 (EOS) |
| Preset linking | No | Sí |

## 1b. Información disponible por familia

| Familia | Manual / spec | Corpus | Parser existente | Motor en repo | Madurez para motor nuevo |
|---|---|---|---|---|---|
| EOS E4/E5 (`E5B0`, EXB) | EOS 4.0 (422 pp.), `E4B_FORMAT.md`, `EmuEos` OS 3.0b/4.10/4.62/4.70 | 1411 `.ebl/.exb` locales | `EmuDiskFormat.ts` lee voices, zones, key/velocity ranges, root key, tune, volume y pan | `EmaxSoundEngine` como base parcial | **La mayor información accionable** |
| EIII / EIIIX / ESI | EIII (296 pp.), EIIIXP (269 pp.), X3 (conceptual), `EIII_FORMAT.md`, `emu3bm` como oráculo | Imágenes `EMU3` con bancos `EMULATOR THREE ` y `EMU SI-32 v3  ` | `E3BankParser.ts` lee tablas, mapa nota→zona y zonas primary/secondary reales; PCM y loops se convierten desde la cabecera de muestra | Ninguno propio | Mucha documentación y corpus; coeficientes del DSP siguen sin medir |
| Emax / Emax SE | Manual SE (36 pp.) y documentación Emax previa | Bancos Emax locales | Parser Emax propio | **`EmaxSoundEngine` completo** | Ya está implementado; conviene extender, no rehacer |

Conclusión: para **crear un motor nuevo** la familia con más información utilizable es **EOS/E5B0**: tiene el modelo de voz más detallado, el parser más profundo y el corpus más homogéneo. EIII tiene más páginas y más variedad de corpus, pero hoy su importador pierde casi toda la semántica de preset/zona. Emax es sobre lo que más código tenemos; por eso es una extensión, no un motor nuevo.

## 2. Componentes a reutilizar

| Concepto E-mu | Componente del repo | Acción |
|---|---|---|
| Sample playback / multisample | `RomplerWavePool`, `RomplerVoicePool`, `RomplerPartialExciter` | Reutilizar tal cual |
| H-chip / VCF | `ABDShared\Code\DspCore\DspEmaxHChipFilter.h` | Reutilizar como punto de partida `derived`, `measured=false` |
| Envolvente AHDSR de EIII | `RomplerEnvelope5Stage` | Reutilizar; AHDSR encaja en 5 etapas |
| Envolvente rate/level de EOS | — | Añadir `RomplerEnvelope6StageRateLevel` pequeño |
| Modulación | `RomplerTypes.h` (`ModDest`), `LfoAnalog` | Extender con `EmuCordMatrix` POD |
| Banco / zonas | `EmuDiskFormat.ts`, `RomplerBankLoader`, `RomplerBankIndex` | Mapear `E5P1`/`E5S1` → zona/voice propia |
| FX | Rack de 4 buses existente | Los FX del sampler se exponen como sends; no procesar FX dentro del motor |

## 3. Forma propuesta del motor

`EmuEosSoundEngine` (con perfiles `kE3` y `kEos`):

- Dos capas por nota en perfil `kE3`; N voices por nota en perfil `kEos`.
- Cada capa/voice: sample player + filter + amp + envolventes + LFO.
- `EmuCordMatrix`: array fijo de 24 cords en perfil EOS; sources y destinations como enums; `amount` bipolar.
- Resolución de cords una vez por nota/bloque, sin heap ni locks.
- Crossfade y preset linking resueltos en el nivel de selección de zona, antes del render de muestra.
- Todas las leyes no medidas declaradas `std::nullopt` / `sin medir`; nunca `0` como valor neutro false.

## 4. Plan por fases

1. **Spec de parámetros**
   - Escribir `ABDShared\Contracts\emu_eos_parameter_spec.json` con nombres, rangos y `measured=false`.
   - Solo semántica de interfaz; sin curvas ni tablas.

2. **Loader / mapping**
   - Extender el mapper de `E5P1`/`E5S1` a `EmuEosVoice` y `EmuEosZone`.
   - Validar con los 1411 bancos `.ebl/.exb` locales antes de tocar DSP.
   - Comprobar que `original key`, key/velocity fades, loop flags y pan sobreviven el round-trip.

3. **Voz mínima**
   - Sample + H-chip + AHDSR VCA + cutoff/Q/env amount.
   - Sin cords aún; perfil `kE3` primero por ser más simple.

4. **Capa EIII completa**
   - Primary/Secondary, crossfade/switch, rt-enable flags, aux envelope, velocity routings, realtime destinations.

5. **Capa EOS**
   - Envolventes rate/level de 6 etapas, LFO 1/2 + lag, 24 cords, procesadores de modulación, preset linking.

6. **A/B y calibración**
   - Escucha comparativa con bancos locales como oráculo externo.
   - Cualquier ajuste de coeficientes se documenta como `derived` con `measured=false` hasta tener captura propia.

## 7. Estado del corte vertical implementado (2026-11-27)

Ya existe el primer corte vertical en `ABDShared`, sin reescribir `EmaxSoundEngine`:

- `Code/SynthEngines/Eos/EmuEosSoundEngine.h/.cpp` y `...Params.cpp`: motor `eos_synth` sobre `ISoundEngine`, `RomplerWavePool` y `RomplerVoicePool`.
- `E5P1ZoneFields` transporta los campos normalizados del preset E5P1; la lectura de bytes sigue en `EmuDiskFormat.ts`.
- Envolvente de 6 etapas reducida a la estructura `Env4T4L` existente; el mapeo de rates y la ley dB→gain son reformulaciones propias, `derived` y `sin medir`.
- Filtro `EmuHChipDerived` en `RomplerFilterBank`, respaldado por `DspEmaxHChipFilter` y declarado `measured=false`.
- Matriz de cords POD de 24 slots; el corte interpreta las fuentes declaradas (`Velocity`, `Key`, `InvVelocity`) y los destinos declarados (`FilterFreq`, `FilterRes`, `Pitch`, `Level`, `Pan`). Lo que no está declarado se ignora, no se inventa.
- `Contracts/emu_eos_parameter_spec.json`: 39 parámetros, validado contra `parameter_dictionary.schema.json`; registrado en `parameterSpecCatalog.js` con alias `eos_synth`.
- `Code/SynthEngines/Tests/EmuEosSoundEngineTests.cpp`: 23 comprobaciones, target `ABDShared_EosEngine_Tests` en verde.
- Cableado al host completado: `eos_synth` ocupa el índice fijo `17` en `McxEngineRegistry`, comparte `RomplerWavePool`, enlaza `ABDShared::EosSynth` y aparece en el catálogo WebUI (`McxEngineCatalogDefaults.ts`, tag `EOS`) con panel propio. El índice `18` sigue reservado para `roland_s7xx_synth`.
- UI: `Components/SynthEngines/Eos/EosEnginePanel.js` usa `createGenericEnginePanel` con `eosParamSpecs.js` (16 claves reales), metadata en `engineMetadata.js`, bindings en `unifiedEngineControlSpecs.js`, barrel `.js/.d.ts` y cubierta en `McxRomplerStateFlatten.ts`. Test `ABDShared/tests/eosEnginePanel.test.js` en verde.
- `McxPhase8MultiEngineTests` pasa 12/12 con `ctest`. En MSVC se fija `/STACK:4194304` solo para ese target: cinco `McxEngine` locales piden ~1,14 MB de frame y con el stack por defecto el fallo (`0xc00000fd`) era preexistente en `HEAD`, no una regresión de EOS.

### 7.1 Carga de presets E5P1 reales (2026-11-28)

El corte ya cierra el camino completo `E5P1 → .abdbank → parte EOS → audio`, sin bytes ROM en el repo:

- `ABDNeuModMakr/src/core/abdbank/emuEosBank.ts` traduce `ParsedSamplerPreset` a un bloque `eos` data-only: `lowKey/highKey`, `lowVel/highVel`, `rootKey`, `coarseTune` + `fineTuneCents`, `volumeDb`, `pan50`, `loop`/`loopStart`/`loopEnd` y `waveId` deduplicado. Filtro, envolvente y cords salen de `DERIVED_STATE` con `measuredHardware:false` y `tolerance:"sin medir"`.
- `cli/export/writeTargets.ts` detecta E-mu por `format`/`formatLabel`/`modelName` y emite `manifestExtra.eos` sin tocar las claves canónicas v1.0.0; `targetHardwareFamily` pasa a `E-mu EOS / E5B0 Clean-Room Compatible`.
- `ABDShared/Code/SynthEngines/Eos/EmuEosBankLoader.h/.cpp` valida procedencia (`eos_synth`, schemaVersion 1, `measuredHardware=false`, tolerancia `sin medir`), envía `stateJson` por `setParamByKey()` y resuelve cada zona con `acquireWaveOnDemand()` + `setSampleHandle()` + `applyE5P1Zone()` + `adoptWaveHandles()`. El exceso sobre 64 zonas y los `waveId` no resueltos se cuentan en `EmuEosLoadReport`, nunca se silencian ni se inventan.
- `ABDShared/Code/SynthEngines/Tests/EmuEosBankLoaderTests.cpp`: 15 comprobaciones en verde (`ABDShared_EosBankLoader_Tests`), incluye rechazo de `measuredHardware=true` y de tolerancias distintas de `sin medir`.
- Host: `McxMultiBankManager::loadEosProgramToPart()` y rama `kEosTypeIndex` en `loadToneToPart()`; `WasmBridge.cpp` y `PluginProcessor.cpp` seleccionan `eos_synth` al montar un banco con bloque `eos`. `McxPhase8MultiEngineTests` T14 verifica el extremo a extremo y pasa 13/13.
- UI: EOS usa `libraryMode:'sampler'` en `McxPartEngineBridge` y `McxPartBankAdapter`; `EOS_FACTORY_PRESETS` espeja los dos presets del motor C++ para `getEngineFactoryPresetSnapshot()`.
- `ABDShared/Code/SamplerFormats/EmuDiskFormat.ts`: `parseEmuExbBank()` ahora reenvía `siblingFiles` y reconoce `E5P1`/`E4P1`, igual que la copia vendor. Los `.exb` con PCM en `.ebl` ya recuperan muestras.

Validaciones: `ABDShared_EosEngine_Tests` y `ABDShared_EosBankLoader_Tests` en verde; `ABDShared` 870 passed/1 skipped; `ABDNeuModMakr` nuevos tests EOS y EXB en verde con `tsc` limpio; `ABDMCX0X` 141 passed y `tsc --noEmit` limpio; `git diff --check` solo avisos preexistentes.

### 7.2 Perfil EIII con semántica real (2026-11-28)

- `ABDShared/Code/SamplerFormats/E3BankParser.ts` sustituye al antiguo `parseE3bBank()`. Respeta las tres variantes (`EMULATOR THREE `, `EMULATOR 3X   `, `EMU SI-32 v3  `), sus tablas de direcciones, el byte 50 independiente del `link preset` y la terminación de cadena en slots vacíos.
- Cada preset conserva su mapa de 88 teclas (MIDI 21–108), sus `note zones` y las referencias `primary`/`secondary`; se siguen los presets enlazados con un tope de 8 para bucles. Las teclas cuyo slot de muestra no existe quedan silenciosas, sin fabricar muestras.
- Los rangos de velocity por capa se leen de los bytes 45–48; el valor alto `0` significa "sin límite" y se convierte a 127. La afinación, el panorama, el nivel, los tiempos AHDSR y el cutoff se derivan con fórmulas propias documentadas en el módulo y se declaran como `derived`/`measured=false`; ningún valor se presenta como medido en hardware.
- Las muestras se leen desde su cabecera de 92 bytes: canales izquierdo/derecho (incluido el orden arbitrario en estéreo), tipo de loop (`forward` / `fwd+back` → `ping_pong`), reproducción invertida y tasa real. Sólo se convierten a WAV las muestras referenciadas por zonas existentes.
- `listEmuDiskPrograms()` y `parseEmuDiskProgram()` delegan en el nuevo módulo; la copia vendor de `ABDNeuModMakr` se mantiene sincronizada. Sobre la imagen real `Vol. 1 - Emulator Standards` se enumeran 1448 programas EIII y se rescata `Full Arco String/E3P_0` con 16 zonas y 14 muestras, sin copiar nada del corpus al repo.
- `sampleWaveName()` deriva el nombre de archivo del nombre real de la muestra (sanitizado y con el slot como desambiguador), y lo usa tanto en `region.sampleName`/`samplePath` como en la clave de `audioBuffers`, de modo que el dedup de wave pool y el `waveId` del bloque `eos` apuntan a la muestra correcta.
- `buildEmuEosBlock(preset, waves, 'e3b')` ya puede alimentar el motor EOS desde un banco EIII: la procedencia `e3b` viaja al bloque y al `stateJson` derivado, sin marcar mediciones. Un test sintético verifica capas, rangos y `waveId`; un segundo test con un banco de la librería local validó 35 presets y 16 zonas en `Arco Strings Lo` contra el oráculo (sin copiar bytes al repo).
- **Corte vertical EIII cerrado**: desde la imagen real `Vol. 1 - Emulator Standards` se generó, sólo en el oráculo, `eiii_arco.abdbank` (3,8 MB) con `sourceFormat:'e3b'`, `presetName:'Arco Strings Lo'`, 16 zonas, 14 WAV con nombres reales (`Arco_Bass_C-2_9.wav`, `Arco_Celli_E0_2.wav`, …) y procedencia `measuredHardware:false`/`tolerance:'sin medir'`. Un harness C++ compilado contra las libs del build aislado montó ese banco, seleccionó `eos_synth`, cargó el preset y renderizó audio (`rms=0.189201`). Ningún byte del corpus entró al repo.
- `McxPhase8MultiEngineTests` incorpora T15: un `.abdbank` en memoria con bloque `e3b` de dos capas por velocity carga en la parte 17, aplica `filterCutoffHz=5200` desde `stateJson` y suena; el binario pasa 14/14 con T14 intacto.
- Oráculo usado: `C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle` (`dump_e3_zonetable.py`, `extract_first_bank.py`, `check_real_bank.mjs`, `check_disk_image.mjs`, `make_e3_abdbank.ts`, `inspect_e3_abdbank.ts`, `eiii_real_harness.cpp`). `batch_emu3.py` ya lee el `first_id` real de cada imagen filtrando entradas de directorio `0x81`: devuelve `EMULATOR THREE `, `EMULATOR 3X    ` o `EMU SI-32 v3   ` según el banco, sin copiar nada al repo. La selección definitiva de preset la da el `targetPresetId` del manifiesto.

Validaciones tras el cierre EIII: `ABDShared` 875 passed/1 skipped (incluye 5 tests del parser EIII; un test de animación de teclado resultó intermitente en una pasada anterior y verde al repetirlo, sin relación con E-mu); `ABDNeuModMakr` `tsc` limpio y 128/128 suites en verde en la pasada completa de `npm run verify` tras incluir `emuEosBank`/`rolandS7xxBank` en el barrel canónico. El proceso `verify` fue terminado por el timeout de 900 s **durante** `check:head` (exportación limpia vía `git archive`, `npm ci` y `tsc` ya iniciado), no por un fallo de test; `tsc --noEmit` local está limpio. `ABDMCX0X` 141 passed y `tsc --noEmit` limpio; `ABDShared_EosEngine_Tests` 21 checks y `ABDShared_EosBankLoader_Tests` 15 passed; `McxPhase8MultiEngineTests` 14/14; `git diff --check` sólo con avisos preexistentes: línea en blanco al final en `WebUI/src/styles/mcx0x.css:71` (ABDMCX0X) y CRLF en `Code/SynthEngines/AkaiZ48/AkaiZ48SoundEngineParams.cpp` (ABDShared).

### 7.3 Recuperación de bits altos truncados en EIIIX/ESI (2026-11-28)

Los CD-ROM de librería con más de 256 muestras escriben el número de muestra a 8 bits en la zona: el byte bajo es el slot módulo 256 y el byte alto es cero o basura. Los bits 14/15 del valor de 16 bits siguen siendo flags de significado desconocido (`0x4000`/`0x8000`), no una página; se descartan como antes.

- `ABDShared/Code/SamplerFormats/E3SampleNumberRepair.ts` (114 líneas) implementa una inferencia propia, por **zona**, no por preset: se conserva el número almacenado si su nombre de muestra coincide con el preset (token ≥ 4 caracteres) o con la clase de nota original; si no, se prueba `low + k*256` y se elige el primero con evidencia estrictamente mejor. Un slot ocupado sin coincidencia no cuenta como evidencia: ante la duda se conserva el valor stored. `e3b` no se toca: el byte alto es otro parámetro.
- La reparación se activa sólo para `e3x`/`esi` cuando la tabla de muestras tiene más de 256 slots ocupados; la evidencia se lee de los nombres reales de 16 bytes de la cabecera de muestra, sin tablas ni curvas copiadas. Es `derived` / `measured=false` / `sin medir`.
- `E3BankParser.ts` pasa el reparador a `collectPreset()` y reemplaza `zone.sampleNumber` antes de resolver la muestra, de modo que `groupId`, `sampleWaveName()`, `audioBuffers` y el posterior `waveId` del bloque `eos` siguen apuntando a la misma muestra. Además, un preset con entrada `0` en la tabla de EIIX/ESI ya no se descarta como slot vacío: el criterio correcto es comparar con la entrada siguiente.
- Oráculo (nada copiado al repo): `scan_truncated_samples.py`, `probe_page_evidence.py`, `dump_preset_pages.py` y `probe_zone_repair.py` sobre `e-mu-sound-library-sampler-cd-rom-eiiix.zip`. En 2019 zonas de bancos con >256 muestras se recuperan 483 con evidencia y se conservan 476 ya válidas. Casos reales: `French Horns` mezcla zonas `0x0005`→slot 261 (`French Horns Eb2`) con `0x00fb`→slot 251 (`Tuba F#0`), y `Church Organ` corrige `0x00d1`/`0x00d2` a los slots 465/466 (`Octave Wave`) mientras mantiene `0x004c` (`Church Org C2`). Los CD de volúmenes con ≤256 muestras no activan la reparación.
- Validación TS sobre banco real: `check_real_eiiix_repair.mts` (sólo oráculo) cargó `Vol.14 ExamplesX` desde la imagen EIIIX: 139 presets listados; `French Horns` produce slots `261,251,252,253,254,262,249,263,264,265,250,245,266` con nombres `French_Horns_Eb2_261.wav`, `Tuba_F_0_251.wav`, …; `Church Organ` produce `76,465,77,78,79,466` (`Church_Org_C2_76.wav`, `Octave_Wave_E4_465.wav`, …); `Mute Trumpet` recupera `256`–`260` (`Harmon_Mute_C3_256.wav`, …). Ningún bytes del corpus entró al repo.
- Tests: `ABDShared/tests/e3SampleNumberRepair.test.ts` (4 casos) cubre EIII clásico, recuperación `+256`, conservación de un número válido y ausencia de evidencia. La copia vendor de `ABDNeuModMakr` se sincronizó con hashes iguales; `ABDNeuModMakr` 128/128 suites y `emu_eos_bank_block.test.ts` 3/3 en verde.

### 7.4 Fidelidad semántica derivada (2026-11-28)

El incremento se aisló en helpers POD nuevos, por debajo de 300 líneas, y el motor quedó como consumidor:

- `EmuEosZoneRules.h/.cpp`: dos capas por nota. Los rangos disjuntos conmutan; el solapamiento usa crossfade de potencia constante. `kZoneMute`, `kZoneSolo` y `kZoneSwitch` son **convenciones propias del corte**, no una afirmación sobre los bits del hardware. La sensibilidad a velocity de nivel, pitch y cutoff son leyes propias y monótonas.
- `EmuEosEnvelopeMap.h/.cpp`: rates 0..127 a una ley exponencial propia de 1,5 ms a 20 s (`ln(20000/1.5)` declarado), dB→gain y envolvente auxiliar derivada de los mismos rates con niveles propios. Sustituye al par `rateToMs`/`dbToGain` que estaba en el motor.
- `EmuEosCordRouter.h/.cpp`: enrutado declarativo de cords. Fuentes y destinos no declarados devuelven cero y se ignoran; ningún destino se rellena con un valor inventado. §7.6 amplía la matriz a los nombres del manual.
- `EmuEosSoundEngine.h/.cpp`: construye hasta dos partiales con `mixGain` y profundidades por zona, aplica `mod` de cords al nivel, pan, pitch, cutoff y resonancia, y usa la envolvente auxiliar para el filtro. Sigue sin heap, locks ni E/S en `renderBlock`.
- `EmuEosBankLoader.cpp`, `emuEosBank.ts` y `E3BankParser.ts`: transportan `layer`, `flags`, `velToLevel`, `velToPitchCents` y `velToCutoff` desde la capa de importación hasta el bloque `eos`. El derivado del parser para `velToFilterCents` es `(byte signed / 127) * 1200`, sin curva ni tabla copiada. `auxEnvDepth` viaja en `stateJson`.
- `Contracts/emu_eos_parameter_spec.json`: pasa de 33 a 39 parámetros; añade `zoneLayer`, `zoneFlags`, tres profundidades por zona y `auxEnvDepth`, con `source:"derivada"`, `measured:false` y `tolerance:"sin medir"`. Las choices de cord declaraban las cinco fuentes/destinos interpretadas; §7.6 las amplía con la matriz documentada.
- `ABDShared/Code/SynthEngines/Tests/EmuEosFidelityTests.cpp`: 23 comprobaciones de switch, crossfade, mute/solo, profundidades, envolventes, cords y render de dos capas. Target `ABDShared_EosFidelity_Tests` en verde junto a los dos targets EOS previos.

### 7.5 Destinos en tiempo real y matriz de 24 cords (2026-11-28)

Segundo pago de fidelidad, también `derived`/`sin medir` y sin tocar los ficheros bloqueados:

- `EmuEosRealtimeRouter.h/.cpp`: siete destinos publicados por `getControlInputDescriptors()`. El vector entra indexado por id y el slot 0 se ignora; leyes propias monótonas para cutoff, resonancia, attack, nivel, afinación fina, pan y profundidad de LFO.
- `EmuEosSoundEngine.h/.cpp`: `kNumControlInputs` pasa a 7; `renderBlock` deriva cada destino de la configuración base capturada al reconstruir la voz (así el offset no se acumula bloque a bloque) y aplica `attack` desde la base. Sigue sin heap, locks ni E/S en el bucle RT.
- `EmuEosBankLoader.h/.cpp`: lee `cords[]` del bloque `eos`, acepta slots 0..23 y cuenta los inválidos en `cordsLoaded`/`cordsSkipped`. Una fuente o destino no declarado se conserva en su slot pero el router lo ignora: no se le inventa significado de hardware.
- `emuEosBank.ts`: emite 24 cords neutros por defecto y sanitiza entradas opcionales (slot fuera de rango, fuente/destino no declarado, `amount` fuera de ±1). `provenance` sigue con `measuredHardware:false` y `tolerance:'sin medir'`.
- Contrato: `realtimeDestinations` (7 leyes) y `cordMatrix` (ids declarados, 24 slots, entradas desconocidas inertes).
- `E3BankParser.ts`: `resolvePresetChain()` es la única fuente de la cadena; `parseE3PresetChain()` la expone como `(slot, name, link)` con tope de 8 y corte de ciclos. Entonces no se fundía el estado global: §7.6 añade la fusión documentada. Copia vendor sincronizada por hash.
- Tests: `EmuEosFidelityTests.cpp` 30 checks, `EmuEosBankLoaderTests.cpp` ampliado con el round-trip de cords, `emu_eos_bank_block.test.ts` 5/5 y `e3BankParser.test.ts` +1 caso de cadena (10/10 con el de reparación). Los tres targets EOS y los tests TS pasan.

Validación de este incremento: `ABDShared` 879 passed/1 skipped (el test de panel TB303 que agotó el timeout bajo carga paralela pasó al repetirlo); `ABDNeuModMakr` `tsc --noEmit` y `tsconfig.tests.json` limpios, `emu_eos_bank_block.test.ts` 3/3; `ABDMCX0X` 141 passed, `tsc --noEmit` limpio, `ctest -R 'Eos|McxPhase8MultiEngineTests'` en verde; `npm run lint:lines` sin errores (última lectura de la sesión: `por encima: 30 · excepciones: 3 · deuda anotada: 11 · allowlist: 16`; los contadores siguen bajando por los cortes ajenos simultáneos). `git diff --check` sólo conserva el aviso preexistente de línea en blanco al final en `WebUI/src/styles/mcx0x.css:76`.

### 7.6 Matriz documentada de cords y fusión de presets enlazados (2026-11-28)

Tercer pago, con documentación pública como única fuente nueva (`EOS_4.0_manual.txt` págs. 255 y 262; `Emulator_X3_Reference.txt` pág. 123; `EmulatorIII_User_Guide.txt` pág. 85). Nada de esto se leyó de `emu3bm` ni de ROMs; todo sigue `derived`/`measured=false`.

- **Matriz**: 43 fuentes y 42 destinos publicados como nombres e ids **propios del corte**, asignados en el orden del manual. Los ids 2..4 y 8..12 conservan su asignación anterior. `EosModResult.documented[]` acumula por id de destino; el motor sigue aplicando sólo los cinco destinos anteriores. Las fuentes sin señal disponible (controladores, envolventes, LFOs, ruido, lag, reloj, procesadores) devuelven cero **declarado** como "sin señal", no como medición. Fuera de la matriz la entrada sigue inerte.
- **Contrato y emisor**: `cordMatrix.documentedSources` / `documentedDestinations`, `idPolicy`, `signalPolicy` y `choices` ampliados; `emuEosBank.ts` comparte la misma tabla y sigue emitiendo 24 slots neutros y procedencia no medida.
- **Links**: `parseE3PresetChain()` añade `unison` en el eslabón que cierra el ciclo; `parseE3Bank()` acepta `linkOverrides[]`, impone el `Initial Controller` del primer preset a las copias de los enlazados y expone `linkChain`, `linkInitialController` y `linkOverriddenRegions`. Los presets originales no se mutan. Los campos del `Initial Controller` sin offset documentado (`volumeDb`, `pan50`, `controllers`) quedan `undefined`: `sin medir`, nunca cero inventado. Las leyes de fusión son propias y declaradas.
- **Tests**: `EmuEosFidelityTests.cpp` 47 checks, `EmuEosBankLoaderTests.cpp` 18/18, `EmuEosSoundEngineTests.cpp` 21/21, `emu_eos_bank_block.test.ts` 5/5 y `e3BankParser.test.ts` 8/8 con dos presets enlazados y un ciclo. La copia vendor de `E3BankParser.ts` se sincronizó por hash SHA-256.

### 7.7 Interpolación logarítmica del H-chip compartido (2026-11-28)

Cuarto pago, con patente US5170369A y el paper ARMAdillo 1991 como base teórica pública; se eligió **modificar el filtro compartido**, así que el cambio afecta tanto a EOS como a Emax II sin reescribir el motor Emax. `DspEmaxHChipFilter.h` codifica `1-a2` y `1+a1+a2` en Q8.8 logarítmico, interpola en ese dominio y decodifica con `exp2`, en vez de interpolar los coeficientes Q2.14 crudos. `b0=b1/2=b2=(1+a1+a2)/4` fija ganancia DC unitaria y retira el antiguo `makeup` de resonancia. Sigue siendo ley propia, `derived`/`measured=false`, sin tablas ni coeficientes de hardware. Fórmulas y alcance en `04_corpus_local_y_validacion.md` §3.2.

## 8. Invariantes

- Todo el estado del motor es POD; cero heap/locks/E/S en `renderBlock`.
- Nuevos `.h/.cpp` por debajo de 300 líneas; partir en helpers si crecen.
- No copiar tablas de cutoff, rate LFO, velocity ni Q desde `emu3bm` ni manuales.
- El parser TS existente sigue siendo la frontera de importación; el motor C++ recibe estructuras ya normalizadas.
- No ejecutar `build.bat full`; no `git add`, `commit` ni `push`.
