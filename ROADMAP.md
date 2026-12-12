# ROADMAP — ABDMCX0X

> Seguimiento maestro por fases para construir **ABDMCX0X** sin iteraciones redundantes, maximizando la reutilización DRY de `ABDShared`, `ABDBankManager`, `ABDNeuModMakr` y `ABDAudioLab`.

| Fase | Nombre | Estado | Objetivo clave |
| :---: | :--- | :--- | :--- |
| **0** | Brief, Contratos, DRY & Core Headless | ✅ HECHO | Documentos rectores, `GrooveArpeggiator` en `ABDShared`, contrato propietario rompler, perfiles hardware (`DR-5`, `MC-303`, `D-2`, `SC-55`) y esqueleto C++20 `McxEngine` + `HardwareMirrorRouter` verificado (`21/21` pass). |
| **1** | Voz DSP 4-Partial Estéreo y Drum Synth | ✅ VERIFICADO | `McxVoice` (4 Partials, `Parallel`/`RingMod12`/`Booster12`/`Vector2D`), `McxFilterBank` (6 filtros incl. `RolandTc6116Tvf` + `ZPlaneMorph`), `McxEnvelope5Stage` (`LUT IC7` + Accent), polifonía dinámica 0 % idle, Personas (`MC-303`..`FreeSuper`), `McxOutputAndFx`, Drum Maps multi-estándar y `McxPhase1Tests` verificados al 100 %. |
| **2** | Puente Hardware A/B en Vivo + `ABDBankManager` | ✅ VERIFICADO | Cola SPSC lock-free `McxMidiOutQueue`, enrutamiento `INT|EXT|BOTH` por parte, compensador de latencia de muestra exacta `McxLatencyCompensator`, puente hardware bidireccional `McxHardwareBridge` (NRPN GS Drum + Roland TVF/TVA) y persistencia `McxBankManagerBridge`. `McxPhase2Tests.cpp` verificado al 100 % (58/58 pass). |
| **3** | Host JUCE 9 (VST3/Standalone) + WebView2 + WebUI | ✅ VERIFICADO (3A/3B/3C) | WebUI WASM (`SynthNavBar` + `AboutDialog`, `ABDShared::DiagnosticProbe`, Light/Dark sobre `bg_neutral.webp`, ES/EN, `@abdsynths/midi-keyb` + `OCT +/-`, Scope+VU, 16-Part Mixer, Drum Pads, `.abdbank`) + Host Nativo JUCE 9 (`Standalone` + `VST3` + `WebView2` + `McxParamRouter.h`) verificados con `.\build.bat full`. |
| **4** | Carga de Cápsulas y Bancos `.abdbank` | ✅ VERIFICADO | Formato propietario uncompressed ZIP `.abdbank`, descompresión PCM, extracción de ondas, mapeo de drum kits, tones cromáticos, hi-hat muteGroup 1 choke, `McxFactoryBank`. `McxPhase4Tests.cpp` verificado al 100 % (10/10 pass). |
| **5** | Resiliencia DSP, QA Offline & Compilación WASM | ✅ VERIFICADO | Frecuencias 44.1k a 192k, buffers 32 a 4096, MC-303 28-partial budget stealing, inmunidad NaN/Inf, serialización DAW, demo de audio offline sin clipping (-0.75 dBFS, 0 clipped samples), y compilación WebAssembly `mcx0x_dsp.js` (13.4 KB) + `mcx0x_dsp.wasm` (139 KB). `McxPhase5Tests.cpp` verificado (7/7 pass). |
| **6** | Blindaje Core C++20, MIDI Out, RT-Safety & WebUI Bloque 6 | ✅ VERIFICADO (`7/7` CTest + Vite) | Fixes de raíz en Core Groovebox (`kNumParts = 16`): `McxCommandQueue.h` SPSC por `partIdx`, MIDI Out `0x90`/`0x80` real + Arp híbrido, `midiMessages.clear()` anti-rebote VST3, fin de doble disparo, `latchedNoteMap_[128]`, `nrpnStates_[16]`, perfiles/puertos por pista, `McxMidiModDecimator.h`, `McxTrackSemanticOffsets`, EQ estéreo `copyCoeffsFrom`, `liveZeroLatency` y `McxPhase6CoreInfraTests` (`17/17` pass) + **Bloque 6 WebUI** (`mcx0x.css` en 21 módulos `< 180` lín. con 0 hex/rgba, `main.ts` descompuesto en `WebUI/src/app/`, `McxStepStrip.ts` 194 lín., puente `82..89` + `partMidiPeaks` dual y `vite build` en verde; ver `DOCS/PLAN_MAESTRO_ARQUITECTURA_Y_REFACTOR_CORE.md`). |
| **7** | Aislamiento `StructuredRompler` y Chasis Multi-Motor (`ISoundEngine`) | ✅ VERIFICADO (`5/5 build.bat full`) | Extracción del motor completo Rompler/Drum a `ABDShared::SynthEngines` (`ISoundEngine`, `TrackModRouter`, `RomplerVoicePool`, `StructuredRomplerEngine`, `14/14` pass), integración polimórfica en `McxEngine`, retirada de `Filter 2` de `McxChannelStrip`, borrado de 11 duplicados, Test #8 en `McxPhase6CoreInfraTests` (`18/18` pass) y build completo Headless + JUCE 9 + WASM en verde. |
| **8** | Secuenciador PPQ Nativo + MIDI Clock `0xF8` + Host Sync (Fase 2 Plan Maestro) | ✅ VERIFICADO (`5/5 build.bat full`, `8/8` CTest) | `McxPatternSequencer` doble buffer lock-free + `GrooveShuffleEngine`, `McxMidiClockEmitter.h` (`0xFA`/`0xFB`/`0xFC`/`0xF8` prio `0`), `syncHostTransport` (`AudioPlayHead`), sub-bloques `kMaxChunk = 64`, puentes `PluginEditor`/`WasmBridge`, WebUI espejo pasivo sin `setInterval`, `Tests/McxPhase7SequencerTests.cpp` (`8/8` CTest en `0.64s`), Standalone/VST3 y WASM `[12/12]` en verde. |
| **9** | Infraestructura Multi-Motor (`McxEngineRegistry`) + `WavePool` On-Demand (Punto 1) | ✅ VERIFICADO (`5/5 build.bat full`, `9/9` CTest) | `McxEngineRegistry` estático RT-safe (`structured_rompler` + `external_midi` + custom slots), conmutación limpia de `TrackModRouter`, presets polimórficos `ISoundEngine`, `RomplerWavePool` compartido + `McxMultiBankManager` + `McxLibraryService` (`0` PCM al indexar, carga selectiva `seekg`, GC diferido), puentes JUCE/WASM/WebUI (`95..96`) y `Tests/McxPhase8MultiEngineTests.cpp` (`T1..T6`, `9/9` CTest en `0.72s`). |
| **10** | Rediseño UX WebUI, `McxInstrumentRouteModal` y Drawer 3 Pestañas (Fase 4 — Bloque 4A) | ✅ VERIFICADO (`WebUI HMR 1280×720`) | Tiras de consola limpias (`24 px` botones, badge Motor/Ruta), `<dialog>` `McxInstrumentRouteModal` conectado a catálogo/presets de Punto 1, `McxToneDrawer` en 3 pestañas (`MOTOR` + `EnginePanelHost`, `CANAL / MEZCLA`, `MIDI FX`) sin recortes ni scroll en `1280×720`, `MANUAL_WEB_OVER_200=0` y `0` colores hardcodeados. |
| **11** | Modo Canción (`Song Mode`) + Escenas en Vivo `1..8` (Fase 4 — Bloque 4B) | ✅ VERIFICADO (`5/5 build.bat full`, `10/10` CTest) | `McxSongAndScenes` (`S1..S8` + arreglo 64 bloques lock-free), cuantización exacta en frontera de compás sobre `McxPatternSequencer`, puentes SPSC/DAW/WASM (`11` exports), `Tests/McxPhase9SongScenesTests.cpp` (`T1..T8`, `10/10` suites en verde en `0.78s`), `McxSceneBar` (`Alt+1..8`), `McxSongDrawer` (`Ctrl+M`), integración universal de paneles de motor (`EnginePanelHost`) y cero warnings. |
| **12** | Armario Rack FX Modular 19'' + Patchbay + Carátulas Canónicas (Fase 4 & 5) | ✅ IMPLEMENTADO (`11/11` CTest + WebUI) | Chasis modular 8 bahías (`McxRackChassis`, heap pre-alloc `SlotDsp`, dynamic auto-sleep 0% CPU, sidechain ducking, vúmetros pico dobles IN/OUT con clip hold, serialización JSON), puente `McxRackSlotBridge`, `FxFaceplateModal` en `ABDShared` con carátulas dedicadas (`RE-201`, `Zita`, `BBD Chorus`, `Stereo Delay`, `Saturation`, `Generic`), columna WebUI a la izquierda de Master con cabezal Patchbay 4 envíos, e inserciones de canal directas (`insertSlot`) exclusivas para pistas de audio (`routeMode !== 1`). |
| **12B** | Puerta de Saneamiento Pre-Fase 13 (`[CR-01]..[CR-11]`, Sincronía, `1280x720`, DRY) | ✅ VERIFICADO (`P0–P4`) | Corrección de ruta Master/Multi-Bus FX, bypass/DryWet/motores en Rack, thread-safety audio, contratos WASM/paramIds/velocidad/modales, ergonomía `1280x720`, tokens CSS y saneamiento P0–P4 verificado (`5a27b76` en `ABDShared`, `928a02c` en `ABDMCX0X`). Detalle en [PLAN_SANEAMIENTO_PRE_FASE13.md](file:///d:/desarrollos/ABDSynths/ABDMCX0X/DOCS/PLAN_SANEAMIENTO_PRE_FASE13.md). |
| **13** | Expansión a 64 Pistas (`8×8` Bancos `A..H`), Router MIDI DAW Real y Live Performance | ✅ IMPLEMENTADO (`13A/13B/13C`) | **13A:** Core C++20 `kNumParts = 64` + `McxNativeMidiRouter.h` multipuerto real + escenas `muteMask64` + preset `v2` (`13/13` CTest + JUCE 9 + WASM). **13B:** Mezclador `8×8`, rail vertical `A..H`, `McxBankLayout` (pines/cascada/hueco libre/compactación), selectores de puertos MIDI físicos reales y emparejamiento `StepButtonStrip` + popover. **13C:** Matriz dinámica `A..H × 8` + Mute-Bank 1 clic en `McxSongDrawer`, Live Mute-Bank y atajos directos `Alt+A..H` / `Shift+Alt+A..H` / `Shift+Alt+1..8`. |
| **14** | Reproductor E-mu Emax II (`emax_synth`) e Ingesta `emax2_disk` | ✅ VERIFICADO (`8/8` + `11/11` + `14/14` CTest, `3/3` + `16/16` Vitest, `111/111` NMM) | Motor `ABDShared::EmaxSoundEngine` registrado en la ranura `7` con `supportsBankArchives: true`, `WavePool` compartido y alias físicos de host (`cutoffHz`, `p1.amp.t1Ms..t4Ms`, `p1.fine`); panel WebUI SSOT (`EmaxEnginePanel.js` + `emaxSynthStageView.js` + `emaxMenuView.js`, carátula `models/emu-emax2.webp`) con 11 páginas de menú del OS y **`37/37` parámetros** sobre `EngineHeaderBar` + `EnginePresetBrowser`. DSP clean-room (< 300 lín./archivo): G-Chip 32.32/256 sub-fases/windowed-sinc 8 tapas y H-Chip `Q2.14` promovido a [`DspEmaxHChipFilter.h`](../ABDShared/Code/DspCore/DspEmaxHChipFilter.h). Contratos asépticos [`emu_emax2_parameter_spec.json`](../ABDShared/Contracts/emu_emax2_parameter_spec.json) + [`emu_emax2.json`](../ABDShared/Contracts/emu_emax2.json), importador `emax2_disk` en `ABDNeuModMakr` y documentación en `DOCS/EMAX_II_DSP_MODEL.md` / `DOCS/EMAX_II_INTEGRACION.md`. |

---

## Cola Siguiente Priorizada (Pendientes Apuntados)

1. **`Undo/Redo (Ctrl+Z / Ctrl+Y)` + `Compare (A/B)` ✅ CUMPLIDO:** `McxHistoryManager.ts` + `McxHistoryWiring.ts` cableados a `McxNavbar` (botones `↶`, `↷`, `A/B` + menú Edición + atajos `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+B`) y sincronización automática con `McxHostBridge` (`10/10` tests entre `8/8` `McxHistoryManager.test.ts` y `2/2` `McxHistoryWiring.test.ts`).
2. **Autodetección MIDI Learn desde disco ✅ IMPLEMENTADO (Bloque 5):** `McxMidiLearnDiskLibrary.h` (`<WorkingDir>/MidiLearn/` seeding + scan + `matchPortName` + `matchHardwareProfileId`), `McxMidiLearnBridgeHelpers.h`, `PluginEditor` polling Identity Reply + `vite.config.ts` `/midilearn/index.json` + `McxMidiLearnAutoDetect.ts` + selector de perfiles en `McxMidiLearnWiring.ts` (`3/3` Vitest + `McxPhase15LivePerfTests` listo para compilación C++).
3. **Performance Avanzada en Directo — Bloque 5 ✅ IMPLEMENTADO:** **`3a` Track/Bank Mute cuantizado al compás ✅** (`McxQuantizedMuteState.h` + `McxQuantizedMuteController.ts` + `Q·BAR`), **`3b` Q-Links contextuales ✅** (`McxQLinksModel.ts` + `McxQLinksBar.ts` `MIX|TONE|RACK|PADS|MST` + `AUTO`), **`3c` Megamix cuantizado al compás ✅** (`McxMegamixController.ts` + `McxMegamixModal.ts` `1B|2B|4B` + `BPM: LOCK|PROJ`), **`3d` Capas por pad C++20 RT-safe ✅** (`McxPadLayerSelector.h` + `McxPhase15LivePerfTests` T4) y **16 `motionLanes` C++20 + Tap Tempo / `SYNC: HOST|INT` ✅** (`McxPhase15LivePerfTests` T5–T6).
4. **Unificación Canónica de Modales y Diálogos (`MODAL_STYLE_MATRIX.md` y DRY) ✅ CUMPLIDO:** Estandarización de cabeceras (`[Badge Mono]` + `[Título Sans Bold]` + `[Subtítulo]` + `[Controles]` + `[Botón X]`) y botón universal `.mcx-modal-close-btn` (26×26px, borde sutil, SVG centrado, hover acento) en todas las modales (`McxChordModal`, `McxMegamixModal`, `McxSysExInspectorModal`, etc.).
5. **Saneamiento Integral de MIDI Learn ✅ CUMPLIDO:** Eliminación de cabecera duplicada, unificación de acciones (`Insignias`, `Importar`, `Exportar`, `Limpiar`), cierre infalible del diálogo, sincronización con `toggleDrawer(-1)` y traducción completa al español (i18n).
6. **Arquitectura de Envíos (Sends A..D) y Rack de Efectos 19'' ✅ CUMPLIDO:** Mapeo 1:1 estándar `[0, 1, 2, 3]`, auto-conexión/desconexión inteligente de envíos al montar efectos en el rack, popover interactivo al hacer clic en las 4 tarjetas de envío `[data-send-target]` del canal e insignias visuales `ENV A..D` en el armario rack.
7. **Familia Akai (S950 / S3000 / Z4 / Z8 / MPC4000) y Efectos de Estudio ✅ CUMPLIDO:**
   - ✅ **Carátulas e imágenes fotorealistas:** Modelos optimizados en WebP (`akai-s950.webp`, `akai-s3000.webp`, `akai-s5000.webp`, `akai-z48.webp`) en `ABDShared/Assets/assets/models/` y `WebUI/public/assets/models/`.
   - ✅ **Contratos de parámetros y especificaciones CDD:** Completados en `ABDShared/Contracts/` (`akai_s950_parameter_spec.json`, `akai_s3k_parameter_spec.json`, `akai_s5000_parameter_spec.json`, `akai_z48_parameter_spec.json`, `akai_z48_control_contract.json`, `akai_z48_effects_contract.json`).
   - ✅ **Paneles canónicos WebUI en `ABDShared/Components/SynthEngines/`:**
     - `AkaiS950`: `AkaiS950EnginePanel.js` + `akaiS950ParamSpecs.js`
     - `AkaiS3000`: `AkaiS3000EnginePanel.js` + `akaiS3000ParamSpecs.js` (`tests/akaiS3000EnginePanel.test.js` passing)
     - `AkaiS56`: `AkaiS56EnginePanel.js` + `akaiS56ParamSpecs.js`
     - `AkaiZ48`: `AkaiZ48EnginePanel.js` + `akaiZ48PanelLayout.js` + `akaiZ48ParamSpecs.js` + `akaiZ48UnifiedBindings.js` (132 parámetros, `tests/akaiZ48EnginePanel.test.js` passing).
   - ✅ **Registro en Catálogo Multi-Motor:** Registrados en `McxEngineCatalogDefaults.ts` (`akai_s950_synth`, `akai_s3k_synth`, `akai_s56_synth`, `akai_z48_synth`), bindings unificados y DSP C++20 (`AkaiS950SoundEngine`, `AkaiS3KSoundEngine`, `AkaiS56SoundEngine`, `AkaiZ48SoundEngine`).
8. **Framework Compartido de Frontales Web en `ABDShared` (`WebFrame`) ✅ CUMPLIDO 100% EN ABDMCX0X:**
   - ✅ Arquitectura base en `ABDShared/Components/WebFrame/`: factoría `createModalDialog`, trío canónico `[Badge] [Título 12px Sans Bold] [Subtítulo 9.5px]`, botón SVG universal `[X]` de 26×26px, arrastre `DialogDragCore` desacoplado y contrato TypeScript en `index.d.ts`.
   - ✅ Documentación oficial y guía de integración publicada en [`ABDShared/Docs/FRONTEND_FRAMEWORK_GUIDE.md`](../ABDShared/Docs/FRONTEND_FRAMEWORK_GUIDE.md).
   - ✅ **Migración total de modales en `ABDMCX0X` completada:** [`McxMegamixModal.ts`](WebUI/src/ui/McxMegamixModal.ts), [`McxChordModal.ts`](WebUI/src/ui/McxChordModal.ts), [`McxSysExInspectorModal.ts`](WebUI/src/ui/McxSysExInspectorModal.ts), [`McxSynthModal.ts`](WebUI/src/ui/McxSynthModal.ts), [`McxInstrumentRouteModal.ts`](WebUI/src/ui/McxInstrumentRouteModal.ts), [`McxSoundBankModal.ts`](WebUI/src/ui/McxSoundBankModal.ts), [`McxSavePresetModal.ts`](WebUI/src/ui/McxSavePresetModal.ts), [`McxRenameBankModal.ts`](WebUI/src/ui/McxRenameBankModal.ts), [`McxExportModal.ts`](WebUI/src/ui/McxExportModal.ts), [`McxSettingsModal.ts`](WebUI/src/ui/McxSettingsModal.ts), [`McxSettingsModalView.ts`](WebUI/src/ui/McxSettingsModalView.ts), `McxGlobalDrawer` (convertido a modal flotante `mcx-global-dialog`) y `GrooveShuffleModal` (en `ABDShared`). 100% tokens CSS, 0 `#hex`/`rgba` hardcodeados, todas las reglas de longitud (< 200 TS/JS, < 120 CSS) respetadas y suites de tests en verde (141/141 en ABDMCX0X y 839/839 en ABDShared).
   - ⏳ **PENDIENTE (Otros proyectos):** Extender la migración paulatina de modales hacia el resto de sintetizadores independientes de la suite (`ABDMS2000`, `ABDEep`, `ABDJX3P`).
9. **Motor y Panel Minimoog Model D (`MinMgSoundEngine`) ✅ CUMPLIDO:**
   - ✅ Motor DSP C++20 (`MinMgSoundEngine.cpp/.h`), osciladores analógicos `OscVcoMinMg` con drift/saturación térmica, rango extendido `-36..24` st (`LO..2'`) y test suite `MinMgSoundEngineTests.cpp` al 100%.
   - ✅ Panel WebUI fiel al flujo hardware del Model D (`MinMgEnginePanel.js`, `minMgControls.js`, `minMgParamSpecs.js`, `minMg-panel.css`) en 5 columnas sin scroll horizontal (`CONTROLLERS`, `OSCILLATOR BANK`, `MIXER`, `MODIFIERS`, `OUTPUT`), con 4 switches basculantes azules `ON/OFF` en Mixer, `GLIDE` en Controllers, `DECAY` en Modifiers, selectores de 6 posiciones (`LO`, `32'`, `16'`, `8'`, `4'`, `2'`), formas de onda SVG y tira inferior `EXTENDIDO` (`pitchBendRange`, `keyTrack`, `filterRelease`, `ampRelease`) (`tests/minMgEnginePanel.test.js` passing 2/2).
10. **Hardware Externo, Multi-Salida DAW (16×2) y Verificación `pluginval` ✅ VERIFICADO:**
    - ✅ **Multi-Salida DAW (16×2 Estéreo):** Implementado en `PluginProcessor.cpp` (`createBusesProperties` con Main + Out 2..16 estéreo), `isMcxBusesLayoutSupported` y `copyAuxStemsToBuses` en `McxBusLayoutHelpers.h` (32 canales de audio directos a pistas del DAW sin copia innecesaria ni allocations).
    - ✅ **Validación Oficial `pluginval` Superada:** Ejecutado en Estricto Nivel 5 (`--strictness-level 5 --skip-gui-tests`) sobre `ABDMCX0X.vst3` con resultado `SUCCESS` (`PLUGINVAL_EXIT=0`), validando layouts de buses dinámicos, audio multirate (44.1k/48k/96k, buffers 64..1024), estados y automatización.
    - ⏳ **PENDIENTE:** Pipeline de ingesta/decodificación de slices REX2 (`.rx2`) en `ABDNeuModMakr` para mapeo directo a keygroups de rompler.

---

## Detalle por Fases y Definition of Done

### Fase 0: Brief, Contratos, DRY & Esqueleto Headless
- [x] Cerrar [`DOCS/BRIEF_9_DECISIONES.md`](DOCS/BRIEF_9_DECISIONES.md) con hipótesis, alcance v1 y backlog explícito.
- [x] Actualizar skills en `D:\desarrollos\ABDSKILLS\skills\audio` y `.agents/skills`.
- [x] Implementar y verificar `abd::synth::GrooveArpeggiator` en `ABDShared::SynthCore` + documentación ([`ARPEGGIATORS_GUIDE.md`](../ABDShared/Docs/dsp/ARPEGGIATORS_GUIDE.md)).
- [x] Migrar `ABDMS2000::Arpeggiator` a `abd::synth::GrooveArpeggiator`.
- [x] Crear contrato propietario [`abd_structured_rompler.schema.json`](../ABDShared/Contracts/abd_structured_rompler.schema.json) (`v1.0.0`) y [`abdmcx0x_parameter_spec.json`](../ABDShared/Contracts/abdmcx0x_parameter_spec.json) (`CDD v2.0`).
- [x] Publicar contratos hardware iniciales en `ABDShared/Contracts/`: `boss_dr5.json`, `roland_mc303.json`, `roland_d2.json`, `roland_sc55.json`.
- [x] Inicializar `ABDMCX0X` (Git local + remoto, `.gitignore`, `.antigravityignore`, `DspSources.cmake`, `McxTypes.h`, `HardwareMirrorRouter`, `McxEngine`, `McxPhase0Tests`, `CMakeLists.txt`, `build.bat`, `wasm/build_wasm.bat`).
- [x] Verificar `McxPhase0Tests.exe` pasando al 100 % en esta fase.

**Definition of Done (Fase 0):** Compila y ejecuta `McxPhase0Tests.exe` (exit 0), `ABDShared_SynthCore_Tests.exe` (exit 0) y validación de contratos JS/JSON, sin archivos binarios ni ROMs protegidas en el repo.

### Fase 1: Motor DSP de 4 Partials Estéreo y Drum Rack
- [x] Contratos multi-estándar de Drum Map (`gm_standard`, `roland_gs_mc`, `yamaha_xg_xs`, `korg_ai2_n5`, `hardware_native`, `proprietary_custom` + `DrumNoteRemapper`) en `ABDShared/Contracts` y migración de `ABDNeuModMakr` (`gmDrumMap.ts` y `drumMapParser.ts`).
- [x] `McxRomTables.h` & `McxEnvelope5Stage`: envolventes `5-Stage` (`L0..L4`, `T0..T4`) con LUTs verificadas de `IC7` (`kEnvRate2935`, `kLogAtten2D4D`, `kPanCurve2CCC`) e impulso de `Accent`.
- [x] `McxPartialExciter` & `McxFilterBank`: `OscPolyBlep` + ciclo des-horneado (`Forward`/`PingPong`/`OneShot`/`altStart`/`loopTune`) y 6 filtros intercambiables (incl. `RolandTc6116Tvf` 20-bit SVF + `ZPlaneMorph`).
- [x] `McxVoice` + `McxEngine` + `McxOutputAndFx`: 4 Partials (`Parallel`, `RingMod12`, `Booster12`, `Vector 2D`), polifonía dinámica 1–64 con 0 % CPU en inactividad, *Machine Personas* (`FreeSuper`, `RolandMc303` 28-partial stealing, `MC-505`, `CS2x`, `Korg N5`, `E-mu Orbit`, `Quasimidi 309`), `OneShot`/`Gated` por tecla, Chorus/Delay/ZitaReverb y DAC (`HD`/`16-bit`/`12-bit`).
- [x] Compilación CMake + `McxPhase0Tests.exe` + `McxPhase1Tests.exe` verificados en verde (6/6 CTest suites pasando).

### Fase 2: Puente Hardware Controlador + `ABDBankManager`
- [x] Cola SPSC lock-free `McxMidiOutQueue` (trivially copyable, power-of-2, alignas(64)) de audio/bridge hacia salida MIDI hardware.
- [x] Modos `INT | EXT | BOTH` por Parte con calibración de latencia A/B de muestra exacta (`McxLatencyCompensator`).
- [x] Puente hardware bidireccional aséptico (`McxHardwareBridge`, `McxHardwareInbound`, `McxHardwareProfiles`):
  - **Bidireccionalidad Real Aséptica:** Emisión de notas y parámetros hacia hardware (`routeNoteOn`, `routePartVolume`, `routeSynthFilter`) y recepción en vivo desde hardware (`processInboundMidiBuffer`, `processInboundCc`, `handleCompleteInboundNrpn`) para que girar diales físicos de cualquier máquina controle el software.
  - **Gobierno por Contratos JSON:** Cero bifurcaciones hardcodeadas en C++; control gobernado dinámicamente por perfiles (`boss_dr5.json`, `roland_mc303.json`, `roland_d2.json`, `roland_sc55.json`).
  - Orden estricto Roland (`CC99->CC98->CC6`) y soporte NRPN GS Drum + Roland TVF/TVA.
- [x] **Taxonomía Universal de Roles Semánticos (CDD v2.0), Hidratador C++ Dinámico y Detección Automática:**
  - **Especificación Canónica:** [`UNIVERSAL_SEMANTIC_TAXONOMY.md`](../ABDShared/Contracts/UNIVERSAL_SEMANTIC_TAXONOMY.md) y [`semanticRoles.ts`](../ABDShared/Contracts/semanticRoles.ts) en `@abdsynths/contracts`.
  - **Hidratador Universal Zero-Deps en `ABDShared::SynthCore`:** `SemanticRoleHash.h` (hash FNV-1a en tiempo de compilación), `MiniJsonParser.h` (RFC-8259 puro C++20 sin JUCE ni `nlohmann_json`, apto para Nativo y WASM), `HardwareProfileContract.h` (tablas planas O(1)/O(log N) lock-free/RT-safe) y `HardwareProfileHydrator.h/.cpp`.
  - **Auto-Detección Hardware:** `matchesIdentityReply()` soporta Manufacturer ID de 1 byte (Roland/Korg/Casio/Yamaha) y extendido MMA de 3 bytes (Behringer `00 20 32`) + heurística por nombre de puerto; `McxHardwareInbound` captura automáticamente Universal Identity Reply (`F0 7E ... 06 02 ... F7`) y conmuta el perfil activo en caliente.
  - **Cero perfiles hardcodeados en `ABDMCX0X`:** `McxHardwareProfiles.cpp` eliminado de constantes Roland/Boss; todo el enrutamiento (`routeSemanticParam`, `routeDrumSemanticParam`, `processInboundCc`, `handleCompleteInboundNrpn`) opera exclusivamente sobre el perfil hidratado desde `ABDShared/Contracts/*.json`.
  - **Cobertura Exhaustiva CDD v2.0:** Voz/Unison/Portamento, Osciladores múltiples/PCM/Noise, Filtros multimodo/peine/ZDF, Envolventes multietapa con ciclos/curvas/inversión, LFOs sincronizados con delay/fade, Matriz de Modulación, Pedales GM/GS/XG, Efectos master y Drum Keys.
- [x] Integración `McxBankManagerBridge` C++ (persistencia `abd_mcx0x_preset_v1` JSON + JUCE `ValueTree` + volcados SysEx Roland DT1).
- [x] Suite de pruebas automatizadas `Tests/McxPhase2Tests.cpp` integrada en CMake (58/58 pass).
- **DoD (Fase 2):** Modos `INT/EXT/AB` verificados enviando y recibiendo mensajes NRPN (`CC99→CC98→CC6`) y SysEx `DT1` válidos hacia/desde hardware MIDI y persistiendo bancos en chunk DAW.

### Fase 3: Plugin JUCE 9 + WebView2 Estático + WebUI (`MidiKeyboard`, `Scope` & `DiagnosticProbe`) + WASM
- [x] **Modos / Machine Personas Iniciales (v1 UI):**
  - Expuestos los 3 modos iniciales: **`SuperFree`** (**por defecto**, skins `ms2000`/`ms2000-light` y `neuron-dark`/`neuron-light`), **`MC-303`** (`mc303` / `mc303-light`, límite 28 parciales) y **`DR-5`** (`dr5` / `dr5-light`, límite 19 voces).
- [x] **Temas Light/Dark, Fondo `bg_neutral.webp` e Internacionalización (ES/EN):**
  - Creados y consumidos los temas compartidos de `ABDShared/Assets/styles/themes/` (`mc303`, `mc303-light`, `dr5`, `dr5-light`, `ms2000`, `ms2000-light`, `neuron-dark`, `neuron-light`) con soporte completo de **Modo Claro y Oscuro** y **0 colores hardcodeados**.
  - Fondo metálico tintado con **`ABDShared/Assets/assets/backgrounds/bg_neutral.webp`** a pantalla completa con paneles semitransparentes (`color-mix`).
  - Internacionalización **Español / Inglés** consumiendo **`ABDShared/Components/I18n`**.
- [x] **Nav-Bar Estándar (`SynthNavBar` + `AboutDialog`) y Sonda Diagnóstica 440 Hz (`ABDShared::DiagnosticProbe`):**
  - Barra desktop `File / Edit / Tools / Help` montada con `createSynthNavBar` de `ABDShared` y `AboutDialog` + comprobador de actualizaciones en `Help`.
  - Nuevo módulo de primer nivel `ABDShared/Code/DiagnosticProbe/` (motor C++20 multi-destino 64-bit RT-safe + ventana WebUI flotante arrastrable con onda 440 Hz calibrada por `sampleRate`, `Knob` de volumen y N botones ON/OFF, integrada en `Tools -> 440 Hz Signal Probe...`).
- [x] **Efectos Compartidos (`ABDShared::DspEffects`) + Perfil `RolandGsMc303FxProfile.h`:**
  - Reutilización DRY de `DspZitaReverb`, `DspStereoDelay`, `DspStereoChorus` y `DspFlanger` (DeepMind 12) gobernados por `ABDShared/Code/DspEffects/profiles/RolandGsMc303FxProfile.h` (8 macros Reverb/Delay + 8 macros Chorus/Flanger).
  - **Pendiente de calibración física (`ABDAudioLab`):** medir respuestas al impulso, tasas LFO y curvas `TIME/RATE` y `EFX LEVEL` sobre las unidades físicas MC-303 y DR-5 (`kMeasuredHardware = false`).
- [x] **Audio en Navegador (WASM `AudioWorklet` `-O2`) + Teclado `@abdsynths/midi-keyb` + Scope/VU + 16 Drum Pads:**
  - Desbloqueo automático de `AudioContext.resume()` al primer gesto, compilación `-O2` sin minificar para `AudioWorklet`, ruedas `bender.png` (`wheels.css`, `kbd-buttons.css`), botones `OCT +` / `OCT -` con LEDs, `McxScopeCanvas` (Osciloscopio + Stereo VU), Mezclador 16 Partes, 10 Macros, Vector 2D y carga drag-and-drop `.abdbank`.
- [x] Generador `Scripts/registry_generator.js` desde `abdmcx0x_parameter_spec.json` (`CDD v2.0`) integrado en `build.bat`.
- [x] **Filtros y Envolventes Intercambiables por Voz (Promoción a `ABDShared`):** *(cumplido: `DspFilterTpt.h`, `DspJunoVCF.h`, `DspKorgMS20.h` y `DspMoogLadder.h` consumidos en `RomplerFilterBank.h`; `DspRolandTc6116.h`, `Envelope5Stage.h` y `RolandRomLuts.h` promovidos a `ABDShared`).*
  - Consumo directo de `ABDShared::DspCore::RolandTc6116Tvf` (honrando `IsFilterStage` bajo `DspFilterFamily.h`) y `ABDShared::SynthCore::Envelope5Stage` con tablas `RolandRomLuts.h`.
  - Evaluación modular por voz/parcial para garantizar articulación polifónica individual real sin parafonía.
  - Cero sobrecarga de CPU gracias al motor inline sin vtables y al algoritmo de *Zero-CPU Idle Voice Skipping*.
- [x] `PluginProcessor` / `PluginEditor` con `JuceWebView2Component` aislado por PID (`WEBVIEW2_USER_DATA_FOLDER`), input bus opcional/desactivado y telemetría SPSC lock-free conectada a `ABDShared::ScopeCoreHeaders` / `ABDShared::ScopeCore` (`D:\desarrollos\ABDSynths\ABDShared\Code\Scope`). *(Verificado en Bloque 1 y `Source/Plugin/PluginEditor.h`.)*
- [x] **Integración WebUI Zero-Fork con componentes y assets de `ABDShared`** *(núcleo cumplido: `SynthNavBar`, `MidiLearn`, `LcdDisplay`, `StepButtonStrip`/TR-REC, `StereoVuMeter`, `MidiKeyboard` y `Scope`; pendientes específicos rastreados aparte: `PerformanceDeck` en L208, `LiveSysExInspector` y Chord Memory con rasgueo)*:
  - **Superficie de Control & Navegación:** `SynthNavBar`, `FitStage` (escalado responsivo en DAW), `MidiLearn` (`midiLearnDrawer.js`, `midiLearnStore.js`) y `ABDBankManager`.
  - **Pantalla & Serigrafía Industrial:** `LcdDisplay` (`LcdMachine.js`, `LcdPanel.js`, `SevenSegmentDisplay.js`) + fuentes `SevenSegment.ttf` y `REGISTER.TTF` de `ABDShared/Assets/fonts/`.
  - **Marcas & Logos Vectoriales:** `Assets/brands/` (`boss-logo.svg`, `roland-logo.svg`, `yamaha-logo.svg`, `korg-logo.svg`).
  - **Deck Superior Desplegable "Nuke / Groove Deck":** (Inspirado en `ABDAxionikVS/WebUI/src/ui/NukeDrawer.ts`): panel deslizante que no cubre el teclado inferior, con 4 perillas Macro de actuación rápida (Cutoff, Reso, Env Speed, Vector Mix), Stick Vectorial 2D central, selector de voces activas y controles físicos de interpretación (Aftertouch, Mod Wheel Depth, Expression).
  - **Ruedas con LEDs & Indicadores Bipolares:** (Inspirado en `ABDEep/WebUI/js/script_controllers_wheels.js` y `Components/Controls/Wheel.js`): Pitch Bend bipolar con barra LED verde/rosa y lectura numérica exacta de semitonos (`+2.00` / `-2.00`), Mod Wheel azul (`0..100%`) y Aftertouch naranja.
  - **Monitor de Voces con Hilera de LEDs:** (Inspirado en `ABDEep/WebUI/js/script_controllers_leds.js`): hilera de LEDs para monitorizar en tiempo real el encendido, liberación y robo (*voice stealing*) de las voces según la Machine Persona activa (16, 28 o 64 voces).
  - **Motor de Acordes Expandido (Chord Memory & Poly Chord):** (Inspirado en `ABDEep/WebUI/js/keyboard_chord_memory.js`): captura en vivo del acorde pulsado en keybed + 12 acordes prefijados, vitaminado con rasgueo (*strum delay* en ms) y cuantización armónica.
  - **Controles Rítmicos y Morphing:** `stepMatrix.js` (matriz de 16 pasos estilo groovebox) y `trajectoryStick2D.js` / `xypad.js` (Morphing Vectorial 4-Partial).
  - **Envolventes & Medición:** `EnvelopeCurve.js` / `multiStageShaperPad.js` (curvas 4T4L interactivas) y `rotaryLedKnob.js` / `ledLadder.js` / `PeakLED.js` / `vuMeter.js`.
  - **Monitor A/B Hardware:** `LiveSysExInspector.js` (inspección de tráfico MIDI/NRPN en vivo contra hardware físico).
  - **Teclado Multitáctil:** `ABDShared/Code/MidiKeyboard` (`@abdsynths/midi-keyb` / `createKeyboard()`): teclado con ruedas Pitch/Mod, Chord Memory, animaciones LED, disparo bidireccional (`INT | EXT | BOTH`), resaltado de 128 teclas de Drum Kit y registro en `host-strip-height.test.js`.
  - **Telemetría en Tiempo Real:** `ABDShared/Code/Scope` (`@abdsynths/shared/scope` / `createScope()` + `ABDShared::ScopeWebAssets`): osciloscopio multirraíl, FFT, espectrograma y `VuMeterRenderer`.
- [x] **Piezas promovidas a `ABDShared` y Nuke Aséptico Universal:**
  - `StickPlayer.h`, `LcdTextFormatter.h` / `LcdMenuFormatter.h`, `VelocitySensitivityCurves.h` promovidos a `ABDShared/Code/SynthCore/` y verificados con tests C++ (Slice 7).
  - Creado `PerformanceDeck` (Nuke Aséptico Universal con Joystick 2D + Motion Recording + 4 Macros + 6 Expresión + Límite de Voces) en `ABDShared/Components/PerformanceDeck/`.
- [x] **Integración del Nuke Aséptico (`PerformanceDeck`) en la WebUI de `ABDMCX0X` (Cajón superior / Overlay flotante de Performance).** *(Completado y verificado en Bloque 3B + Bloques D/E).*
- [x] Compilación Emscripten `wasm/build_wasm.bat` compartiendo `DspSources.cmake` + verificación de paridad numérica Nativo ↔ WASM. *(Verificado en Fases 5, 7, 8, 9, 11 y 13.)*
- **DoD (Fase 3):** Compila `Standalone`, `VST3` y `WASM AudioWorklet` mediante `./build.bat`, arranca con HMR de Vite o bundle `BinaryData`, `MidiKeyboard` y `Scope` rinden sin errores de consola y la WebUI mueve todos los controles.

### Fase 4 y 5: Ecosistema `ABDNeuModMakr` / `ABDAudioLab`, Telemetría A/B y Formato Propietario Expandido
- [x] **Carga y Des-horneado de Contenedores `.abdbank` (`McxBankLoader`):** Descompresión en streaming C++20 de archivos ZIP sin comprimir, carga de ondas PCM, mapeo de kits y choke de hi-hats `muteGroup 1` (10/10 tests pass).
- [x] **Soporte de Mezcla Multi-Banco `.abdbank` por Pista** *(verificado en Fase 9 / Bloque 4B con `McxMultiBankManager` + `RomplerWavePool`)*:
  - Permitir que diferentes partes carguen instrumentos de archivos `.abdbank` distintos (ej. Pista 10 Kit de batería de `MC303_Drums.abdbank`, Pista 1 Bajo de `Acid_Moog.abdbank`, Pista 2 Lead de `SC55_Leads.abdbank`).
  - Coexistencia en un *Wave Pool* unificado sin colisión de identificadores.
- [ ] **Estudio / Estrategia Dual de Guardado de Proyecto DAW:** *(Ver Bloque 5 L263.)*
  - **Modo Ligero (Referencial por Defecto):** El chunk DAW almacena los parámetros de las 16 partes y las rutas/referencias a los archivos `.abdbank`, manteniendo los proyectos de Cubase/Ableton/FL en apenas unos kilobytes.
  - **Modo Monolítico / Bundle (Exportación con Tree-Shaking):** Generación de un archivo `.abdbank` de proyecto que incrusta únicamente las muestras PCM utilizadas por las partes activas, descartando las no utilizadas para facilitar el intercambio entre diferentes ordenadores.
- [ ] Exportador/Empaquetador en `ABDNeuModMakr`: ingesta offline de samples externos y exportación al **formato propietario expandido `abd_structured_rompler.schema.json`** (`.abdrompler.json` / `.abdbank`).
- [ ] **Consumo Exclusivo del Formato Propietario en `ABDMCX0X`:** El sintetizador consume únicamente cápsulas y bancos en formato `abd_structured_rompler` (ondas des-horneadas, parámetros multirítmicos de 4 parciales estéreo y drum racks), con validación de integridad SHA256 y bounds de memoria.
- [ ] **Vitaminado Virtual Analógico (VA) rescatado de `_Deprecados/ABDSharedCode/DspCore`:**
  - [x] Migración a `ABDShared::DspCore` y consumo en `RomplerFilterBank.h` de filtros analógicos para enriquecer los parciales: `DspMoogLadder.h` (Ladder VCF 24dB), `DspJunoVCF.h` + `DspJunoHPF.h` (Roland IR3109 VCF + OTA HPF) y `DspKorgMS20.h` (Sallen-Key ácido).
  - [ ] Oscilador analógico enriquecido: integrar `OscVcoMinMg.h` (ya existente en `ABDShared/Code/SynthCore/OscVcoMinMg.h`) como parcial híbrido (muestra + analógico virtual) con modulación PWM y Sync/RingMod.
- [ ] Ajuste de curvas `LutDSP` reales tras medir físicamente **MC-303**, **D-2**, **SC-55** y **Rave-O-Lution 309** con `ABDAudioLab`.
- [ ] **Comparación Objetiva A/B en Vivo:** Conectar `ABDShared/Code/AudioComparator` (`AudioABComparator.cpp`, `AudioABVerdictEngine.cpp`) para alineación temporal automática y correlación espectral objetiva entre el motor DSP interno y el hardware físico (**Boss DR-5**, **MC-303**).
- [x] Verificación de registro de `ABDShared/Code/MidiKeyboard` (`host-strip-height.test.js` con entrada `ABDMCX0X`) y `ABDShared/Code/Scope` integrado; *pendiente:* comparación visual A/B en vivo Hardware vs DSP y comprobación final en WebView2 real.
- [ ] Validación `pluginval` strictness 10 sin fallos ni memory leaks.

---

## Hoja de Ruta Consolidada — Groovebox Modular de 16 Partes (Ver [`DOCS/VISION_GROOVEBOX_16P.md`](DOCS/VISION_GROOVEBOX_16P.md))

> **Cambio rector de producto (2026-11-17):** Se eliminan los modos limitadores (`SuperFree`, `MC-303`, `DR-5`); el instrumento pasa a ser una **Groovebox / Workstation modular de 16 partes** a plena capacidad, conservando `ms2000`, `neuron`, `mc303` y `dr5` (Claro/Oscuro) únicamente como **Temas Visuales**. El hardware externo se relega a la fase final como **controlador de entrada** asociado a perfiles completos de `MIDI Learn`.

### Bloque 1 — Fase 3C: Paridad del Host Nativo JUCE 9 (Standalone + VST3 + WebView2)
- [x] **Router único de parámetros anti-drift (`Source/Core/McxParamRouter.h`):** tabla/switch único de 25 parámetros (`0..24`) compartido entre `WasmBridge.cpp` y `PluginProcessor.cpp`.
- [x] **Orden CMake JUCE 9 + `ABDShared`:** JUCE 9 + WebView2 estático cargados antes de `ABDShared/Code` cuando `MCX_HEADLESS_ONLY=OFF`.
- [x] **Host `PluginProcessor.cpp` RT-safe:** `McxFactoryBank`, hidratación JSON de `ABDShared/Contracts/`, `juce::MidiMessageCollector` lock-free para notas WebUI, double-buffer atómico de telemetría (`peakL/R`, `activeVoices`, `sampleRate`, `samplesL[128]`), y persistencia DAW (`APVTS` + JSON).
- [x] **Editor `PluginEditor.cpp` + `McxHostBridge.ts`:** migrado a `abd::webview2::JuceWebView2Component`, sondeo `http://localhost:5330` + fallback offline `WebUI/dist`, canal bidireccional completo `mcxEvent` / `onNativeTelemetry` y `loadBankBase64`.
- [x] **Build unificado `build.bat full`:** genera bundle offline `WebUI/dist` (Vite) antes de compilar `ABDMCX0X_All` (Standalone + VST3).
- [x] **Verificación en máquina real:** `.\build.bat full` completado sin errores (Standalone + VST3 + WASM).

### Bloque 2 — Slice 1 (Cimiento 16 Partes + `<WorkingDir>` + Contratos) ✅ & Slice 2 (Crecimiento Bank Manager Compartido) ⏳
- [x] **Slice 1 — Cimiento 16 Partes Libres + Ajustes Globales + `<WorkingDir>` + Contratos Propietarios:**
  - Eliminados modos limitadores (`SuperFree`/`MC-303`/`DR-5`) de la UI; expuestas las **8 familias visuales de `ABDShared` + `ABDNeuModMakr`** (`MS2000`, `Axionik/Neuron`, `MC-303`, `DR-5`, `Virus Snow`, `AudioLab`, `Advanced`, `CZ-101`, cada una en Claro y Oscuro = 16 temas).
  - 16 partes libres con `McxPartKind::Chromatic | DrumMap` (Parte 10 `DrumMap` por defecto), canal MIDI receptor editable (`CH1..16` con soporte *layers*/*splits* `keyLow..keyHigh`), `Mute`/`Solo` por parte y Drum Pads conectados a la parte `DrumMap` activa.
  - `McxSystemSettings.h` + `McxSettingsModal.ts`: persistencia local de `<WorkingDir>` compatible con `AxionikDB` (con selector de carpeta nativo `juce::FileChooser` + scaffold automático `Models/Presets/Banks/MidiLearn`), Polifonía máx. (`8..64`), Afinación Maestra `A4` (`415..466 Hz` real en DSP) y BPM Standalone (`40..240`).
  - Contratos en `ABDShared/Contracts/`: `abd_structured_rompler.schema.json` (`v1.1.0`, retrocompatible) + nuevos `abd_part_preset.schema.json` y `abd_multi_preset.schema.json`.
- [ ] **Slice 2 — Crecimiento del Bank Manager Compartido (`ABDShared/Components/bank` + `ABDAxionikVS` + `ABDMCX0X`):**
  - Ampliar el Bank Manager visual para navegar **Modelos** (Rompler Cromático, Drum Maps, Wavetables, Spectral) + **Presets de Parte** + **Presets Multi (16P)** usando `bankCategories.js` (`cat-0..cat-9`) e imágenes de `ABDNeuModMakr`, con búsqueda, favoritos y pre-escucha.
  - **Especialización Rompler/PCM para ABDMCX0X:** El Bank Manager en ABDMCX0X debe filtrar y mostrar exclusivamente las partes de la librería rompler/sampler/drum kits de ABDMCX0X, sin mezclar las partes sintéticas de AxionikVS. Soporte de sub-librerías en subcarpetas (`<WorkingDir>/Presets/Parts/`) e índice `favorites.json`.
  - **Revisión del flujo Drag & Drop y Carga On-Demand de Instrumentos (Optimización de Memoria):**
    - *Problema a evitar:* Cargar el banco `.abdbank` completo a memoria RAM satura el sistema con muestras no utilizadas, ya que cada parte solo ejecuta un instrumento concreto.
    - *Evolución del Bank Manager:* Diferenciar jerárquicamente Bancos (`.abdbank`), sus Instrumentos (`tones`/`drumKits`) y Presets (`.abdpart`), permitiendo inspeccionar el contenido del banco y cargar en memoria activa **exclusivamente el instrumento seleccionado por parte**.
    - *Rol de Drag & Drop de `.abdbank`:* Arrastrar un archivo `.abdbank` externo sobre la ventana debe actuar como importador que copia el archivo al `<WorkingDir>/Banks/` local (si no existe), indexándolo en el catálogo sin volcar ciegamente todas sus ondas a RAM.
- [x] **Transposición Global y en Vivo al Vuelo (`McxLiveTranspose`):**
  - `SynthCore/MusicalScaleTransposer.h` (semitonos `-24..+24` + Escala/Tonalidad `O(1)`) + **resaltado de escala en `@abdsynths/midi-keyb`** (sincronizado en tiempo real con `scaleRoot`/`scaleType` y transposición efectiva, incluyendo `diminished` e ignorando `drum_map` y partes con `followTranspose = false`).
  - **Transposición Directa por Teclado (MC-303 Style):** lógica transversal promovida a `@abdsynths/midi-keyb` ([`liveTranspose.js`](../ABDShared/Code/MidiKeyboard/src/liveTranspose.js), `keyboard.js`, `keyboard.d.ts`, `397/397` Vitest; enlace duplicado `ABDSharedCode/MidiKeyboard` eliminado de `pnpm-workspace.yaml`) + adaptador [`McxLiveTranspose.ts`](WebUI/src/app/McxLiveTranspose.ts) + botón `TR` en dock (`kbd-transpose-btn`, hold o clic-latch + doble clic reset + atajo `Alt+T`) capturando teclas virtuales o MIDI físico entrante con fijación automática de tonalidad/raíz, feedback LCD y cobertura Vitest (`McxLiveTranspose.test.ts` `3/3`).
- [x] **Canal de Mezcla por Parte (Full-Height) + Paneles Deslizantes Inferiores (Bottom Drawers)** *(cumplido en Fases 10 y 13B con consola `8×8`, `StereoVuMeter`, `McxToneDrawer`, `MpcPadModal`, `PianoRollModal`, colapso de teclado, 2 filtros en serie, EQ/Drive, 4 envíos, LFOs y Master Limiter)*:
  - **Consola 16 Canales Alargada (Full-Height Strips ~480px libres):** P01..P16 verticales con fader largo (120-140px) y vúmetro estéreo contiguo, envíos auxiliares (`Send A/B`), `PAN`, `Mute` y `Solo` iluminados, ruteo MIDI, `TR` (seguimiento de transposición), y potenciómetro de **Glide / Portamento por Canal MIDI** (`GLD` 0..500 ms, estándar GM2/GS CC 5 y CC 65, atenuado para batería).
    - *Unificación Visual de Vúmetros (Completada):* Vúmetros de canal y vúmetro de columna Master unificados bajo la misma estética canónica de puente de medición de estudio (`StereoVuMeter` en `ABDShared`), con 8 segmentos LED discretos (`is-low` cian, `is-mid` ámbar, `is-hot` naranja, `is-peak` rojo), pista oscura encastrada `#04070b`, brillos especulares y halos de difusión realistas, eliminando iluminaciones falsas por hover.
    - *Telemetría C++ DSP de Pista (Completada):* `McxEngine::processAudio` calcula y almacena `partPeaks[16]` en cada bloque; publicado en el snapshot lock-free `McxTelemetrySnapshot` de `PluginProcessor` y en `WasmBridge` hacia la WebUI vía `BridgeWasm::onTelemetry` y `McxHostBridge`, alimentando los 16 vúmetros en vivo (`updatePartMeter`).
    - *Alineación de Botonera 16 Pasos y LCD Strip:* Espaciados, hit-targets táctiles, alineación horizontal a 1280 px y consistencia visual retro-moderna.
  - **Lanzaderas de Cajón en Canal:** Cada canal incorpora botones dedicados `[ TONE ]` y `[ PADS ]` para abrir el panel contextual correspondiente.
  - **Paneles Deslizantes Inferiores Independientes (Bottom Drawers):** Emergen desde arriba del teclado virtual (`bottom: 104px`) hacia arriba, cubriendo los 16 canales de la consola sin tapar la barra superior ni la tira de 16 botones (`StepButtonStrip`):
    - **Cajón 1 — Tono & FX:** Edición profunda del canal (Osciladores, 2 Filtros en serie, Envolventes, ModMatrix, Envíos). **Sin pestañas internas redundantes:** sincronizado en tiempo real con la tira superior de 16 botones (`PART SEL` cambia de pista instantáneamente, `PART MUTE` refleja o conmuta el mute). Solo se cierra desde su botón propio `[ ✕ ]` o el botón toggle del canal.
      - *Reorganización Modular Hardware (Completada):* Deck 1 superior dividido en 5 tarjetas atómicas (1A Estructura & Ruta, 1B Afinación, 1C Glide & Vector 2D, 2A Filtros Duales VCF 1 → 2 en Serie, 2B Saturación/Drive) y Deck 2 inferior dividido en 4 tarjetas (3 Envolvente VCA, 4A EQ 3-Bandas, 4B Salida de Canal, 4C Buses de Envío Auxiliar).
      - *Eliminación de `<select>`:* Sustituidos por botoneras segmentadas compactas (`.mcx-seg-btn`) idénticas a `ABDAxionikVS` (`PAR|RING|BOOST|VEC`, `INT|EXT|BOTH`, `ALWAYS|LEGATO`, `LPF|HPF|BPF|OFF`, modelos `SVF|TVF|MS20|LADD|Z-PLN|TC61`).
      - *Cadena de Filtros en Serie y Reglas Anti-Conflicto:* Tipo de filtro colocado antes del modelo en VCF 1 y VCF 2. Asociación dinámica de modelos según el tipo. Detección y bloqueo visual/operativo de tipos duplicados (ej. LPF → LPF vetado en serie) y modelos duplicados, con advertencia y reajuste automático.
      - *Catálogo Canónico Universal en ABDShared (`Contracts/filterRegistry.ts`):* Metadatos de filtro (id, numericId, familia, modos soportados, pendiente, saturación/drive) y validador de conflictos en serie promovidos a `@abdsynths/contracts` con suite de tests Vitest (5/5 pass).
    - **Auditoría Paramétrica: Separación Estricta Parámetros Locales vs Globales en Deslizante:**
      - **Parámetros Locales por Canal:** Afinación (Coarse/Fine), Glide, Filtro (Cutoff, Reso, Modelo), Saturación/Drive, Envolvente ADSR, EQ paramétrico de parte, Nivel, Pan, y **Envíos Auxiliares con selector Pre-Fader / Post-Fader** (`Send A..D`).
      - **Parámetros Globales (Master / Bus de Efectos):** Conversor D/A (`dacCharacter`), Efectos Master (`reverbMacro`, `reverbTime`, `chorusMacro`, `chorusRate`), y Estructura global. Se revisará parámetro por parámetro para separar limpiamente la edición de canal de los controles del bus Master FX.
    - **Cajón 2 — Matriz de Pads Universal (`MpcPadMatrix` en `ABDShared`):** Componente aséptico 4x4 reutilizable para toda la suite: Modo Ritmo (sonidos de batería, notas MIDI, choke groups) y Modo Cromático (notas y octavas, selector de escalas, modo In-Key, 16-Levels). Sincronizado también con la tira de 16 botones superiores para alternar pistas al vuelo.
    - **Cajón 3 — Pianola / Piano-Roll Seq (`PianoRollModal` en `ABDShared/Components/PianoRoll`):** [Completado e Integrado]
      - Rollo de pianola aséptico universal promovido a `ABDShared` con conmutación dinámica Chromatic / Drum Grid.
      - Grid snapping configurable (`OFF / Libre`, `1/4`, `1/8`, `1/16`, `1/32`, `1/16T`) y Shuffle / Swing (`50%` a `75%`).
      - Carril inferior con línea de umbral de acento Roland (`VEL > 100`) y visualización de envolventes de automatización.
      - Grabación y reproducción de movimiento de parámetros (Cutoff, Resonance, Pan, Envíos) con actualización visual reactiva de controles en tiempo real.
      - Integración de acceso directo: botón `[ SEQ ]` en cada pista de mezcla, entrada en menú Herramientas y atajo `Ctrl+P`.
  - **Ergonomía Tablet Táctil 10 Pulgadas (1280 x 720 / 1280 x 800):**
    - Hit targets táctiles de mínimo 44px.
    - Controles de lectura rápida en mesa vs edición profunda en cajón inferior.
    - [x] **Botón de Colapso del Teclado Virtual (Completado):** `@abdsynths/midi-keyb` configurado con `enableCollapse: true`, listener `onCollapseChange` y estilos CSS `.mcx-keyboard-dock.is-collapsed` reduciendo el dock a 36px y ocultando ruedas/octavas para ganar el 100 % del alto vertical en pantallas compactas o controladores MIDI externos.
  - [ ] **Utilidad de Acordes (Chord Mode / Chord Performer — Anotado para Investigación):**
    - Referencia clave disponible: `D:\desarrollos\ABDSynths\_RESOURCES\m-wave\fm1-chord-main.zip` (sistema completo de acordes para M-Vave FM-1 con voicings, memorización, escalas e inversiones) + referencias de mercado (MPC Chord Mode, Launchpad Chord Mode, Reason Scales & Chords) para disparo de acordes diatónicos/extendidos por pad/tecla, Chord Memory y rasgueo (*strum delay* en ms).
    - Proyectos hermanos M-Vave FM-1 en `_RESOURCES\m-wave\` anotados para extracción/adaptación técnica:
      * `fm1-chord-main.zip`: Sistema avanzado de acordes, voicings, tablas de intervalos y rasgueo.
      * `FM-1-RE-main.zip`: Ingeniería inversa del motor y arquitectura de firmware M-Wave FM-1.
      * `FM1-Animatek-main.zip`: Envolventes complejas, animaciones reactivas y generadores de modulación/LFO.
      * `hortator-main.zip`: Generador polirítmico de patrones, ratcheting y arpegiación avanzada.
      * `InfeKt-FM1-main.zip`: Adaptación de síntesis sustractiva/wavetable estilo Virus para FM-1.
  - **Acento Dinámico Roland (Velocidad > 100):** Comportamiento clásico MC-303/TB-303 con umbral `velocity > 100` que activa dinámicamente apertura de filtro VCF, pegada de ataque VCA y mordida de decay en partes cromáticas y de batería.
  - **2 Filtros en serie (`Filter 1 → Filter 2`)** con bypass individual (0 % CPU), selección en 2 pasos (familia `LPF/HPF/BPF/Notch/Comb/Z-Plane` → modelo DSP concreto de `ABDShared::DspCore`).
  - **EQ Paramétrico ligero + Drive** por parte (`DspMidasEQ` / `CascadeShelfEq` + `DspSaturation`, bypass 0 % CPU en reposo) + Pan + Volumen + Mute/Solo + **4 envíos (`Send A..D`) con nivel independiente y Pre/Post-Fader**.
  - **4 LFOs Globales + 2 LFOs Locales por parte** con Mute y auto-skip 0 % CPU + **ModMatrix por parte** (`ABDShared/SynthCore/ModMatrix.h`, control-rate 16–32 muestras) con **Via-Attenuator (`Source × Via`)** para envolventes sobre LFOs globales + **Accent Acid por velocidad**.
  - **Edición completa por sonido/pad en Drum Maps (paridad MC-303+):** Attack, Decay/Release, Pitch Coarse/Fine, Volume, Pan, Cutoff/Reso, Choke `0..15`, One-Shot/Gated, Start/End/Reverse, Accent y envíos `Send A..D`.
  - **Master Safety Limiter / Soft-Clipper** tras el volumen Master + indicador Peak/Clip.

### Bloque 3 — Rack FX Master Multi-Slot Modular (`ABDShared`) y Armario de Rack 19'' con Patchbay
> **Especificación Detallada:** Ver [DOCS/PLAN_RACK_FX_ARMARIO_MODULAR.md](file:///d:/desarrollos/ABDSynths/ABDMCX0X/DOCS/PLAN_RACK_FX_ARMARIO_MODULAR.md)
- [x] **Armario de Rack 19'' de Estudio (8 Bahías + Cabezal Patchbay de Envíos) & Carátulas Centralizadas:**
  - **Ubicación en UI:** Columna dedicada a la izquierda del panel Master (`.mcx-master-col`), respetando el flujo de señal analógico `Pistas -> Rack FX -> Master Output`.
  - **Cabezal Patchbay Superior:** Administra los 4 envíos auxiliares (`Send A..D`), niveles de retorno, topología conmutable e inyecciones en cascada. Botón `[ VER TOPOLOGÍA ]` que abre la modal gráfica existente (`MultiBusFxRackModal`).
  - **8 Bahías / Slots de Efectos:** Unidades modulares configurables con color base (`baseColor`) e icono (`icon`) definidos por cada efecto en `ABDShared`. Cada unidad cuenta con interruptor Bypass/Power (0% CPU), nombre editable (`[RE-201] Ecos Largos Lead`), botones para reordenar/desmontar y doble vúmetro estéreo horizontal (`IN L/R` y `OUT L/R`) con peak hold de clip.
  - **Alcance Exclusivo Pistas de Audio:** Solo las pistas con audio local (`routeMode !== 1`) disponen de envíos e inserciones hacia el rack; las pistas MIDI externas (`routeMode === 1`) no participan en la ruta de audio.
  - **Ahorro Inteligente de CPU (0% CPU):** Bypass manual, corte de ruteo huérfano y Auto-Sleep dinámico con detector de cola (*tail decay counter*) tras silencio (`-80 dBFS` / `1e-4` en `McxRackChassis`).
  - **Carátulas y Presets Centralizados en `ABDShared` (Filosofía DRY):** Carátulas específicas (*Space Echo RE-201*, *Zita Reverb*, *Roland BBD Chorus*, *Stereo Delay*, *Tape Saturation*) + *GenericFxFaceplate* centralizadas en `ABDShared/Components/FxFaceplates/` y consumidas universalmente vía `FxFaceplateModal`.
- [x] **WebUI Zero-Fork con Drawers deslizantes:** **Undo/Redo (`Ctrl+Z`/`Ctrl+Y`) + Compare (`A/B`)** ✅ (`McxHistoryManager.ts` + `McxHistoryWiring.ts` + `McxNavbar`), `Knob` de `ABDShared`, `@abdsynths/shared/scope` flotante, `EnvelopeCurve.js`, `TrajectoryStick2D` / `PerformanceDeck` ✅, Drawers dedicados (Filtros 1/2, Envolventes, ModMatrix, EQ/Drive, Pad Editor) y **Bank Manager Slice 2 ✅** (búsqueda multicampo en vivo, favoritos persistentes con export/import `favorites.json`, selector dinámico de sub-librerías, botón de pre-escucha rápida no destructiva, `autoAudition` y discriminación de carga de ondas PCM vs sintes algorítmicos en `McxEngineKindHelper.ts`). *(Registro en `host-strip-height.test.js` completado).*

### Bloque 3B — Promoción de Piezas Transversales a `ABDShared` (Filosofía DRY) & Nuke Universal
- [x] **Promoción de componentes DSP/Core a `ABDShared`:**
  - `StickPlayer.h` (`ABDShared/Code/SynthCore/StickPlayer.h`): Motor determinista de reproducción de trayectorias vectoriales en tiempo real.
  - `LcdTextFormatter.h` / `LcdMenuFormatter.h` (`ABDShared/Code/SynthCore/LcdTextFormatter.h`): Formateador canónico C++20 desacoplado para pantallas LCD 16x2 / 20x2.
  - `VelocitySensitivityCurves.h` (`ABDShared/Code/SynthCore/VelocitySensitivityCurves.h`): Curvas de dinámica (Lineal, Exp, Log, S-Curve, Fija).
  - Suite de tests en `McxPhase4Tests.cpp` (Slice 7) y `SynthCoreTests.cpp` completada.
- [x] **Extracción de Nuke Aséptico Universal a `ABDShared` (`PerformanceDeck`):**
  - Creado `ABDShared/Components/PerformanceDeck/` (`performanceDeck.js`, `.css`, `.d.ts`) y exportado en `@abdsynths/shared/components`.
  - Panel deslizante superior aséptico que no solapa con el teclado inferior: Joystick 2D con grabación de movimiento (`TrajectoryStick2D`), 4 macros, 6 controladores físicos y selector de polifonía.
- [x] **Integración del Nuke Aséptico (`PerformanceDeck`) en `ABDMCX0X` — Ver especificación aprobada en [`DOCS/PERFORMANCE_DECK_SPEC.md`](DOCS/PERFORMANCE_DECK_SPEC.md):**
  - Evolucionado `PerformanceDeck` en `ABDShared/Components/PerformanceDeck/` (`performanceDeckViews.js`, `performanceDeckControls.js`, `performanceMapStore.js`, `performanceMapCodec.js`, módulos `< 200` líneas, `0` `#hex`) a una superficie universal aséptica con **10 knobs asépticos** (4 principales + 6 secundarios) + **Joystick XY (`TrajectoryStick2D`)**, soportando `layout: 'overlay'` (`ABDAxionikVS/WebUI/src/ui/NukeDrawer.ts`) y `layout: 'modeless'` (`McxPerformanceModal.ts` en `ABDMCX0X` con cabecera tintada por Banco + insignia de motor + `FOLLOW / PIN Pxx`).
  - Extendido `parameter_dictionary.schema.json` (CDD v2.0) con `"performanceDeck"`, `shortName`, `automatable` y `automationInterp` + *fallback* automático por `semanticRole` y catálogo *browser-safe* (`parameterSpecCatalog.js`), con slots sobrantes deshabilitados y tira fija de Pista/Mixer (`McxPerformanceTrackStrip.ts`, `footerSlot`) exclusiva de `ABDMCX0X`.
  - Modo **`EDIT` inline** (desplegable por `group` + `LEARN` tocando `McxSynthModal` + `ON/OFF` + `Min/Max/Invert`), persistencia en 4 capas (Contrato → Default usuario → `.mcxprj` en `McxProjectManager.ts` → Presets `<WorkingDir>/PerformanceMaps/` vía `McxPerformanceMapBridgeHelpers.h` e importación desde `.mcxprj`) y MIDI Learn universal (`perf.macro.1..10`, `perf.xy.x`, `perf.xy.y` en `McxMidiLearnWiring.ts`).
  - Grabación/reproducción de movimiento por `paramId` real (`McxPerformanceMotion.ts`: `TOUCH`/`LATCH`, thinning, `linear`/`step`, `Override + ↺ RE-ENABLE AUTO`, `Auto-Return` con rampas de `60 ms` y Takeover MIDI `SCALE` / `PICK-UP` / `JUMP`). *(✅ AMPLIADO A 16 CARRILES C++20 POR HASH `uint32_t` en `McxPatternSequencer.h`, `McxPatternJsonAdapter.h` y `McxPhase15LivePerfTests.cpp` T5.)*
- [x] **Documentación de integración de `PerformanceDeck`:** redactadas [`ABDShared/docs/integration/INTEGRACION_PERFORMANCE_DECK.md`](../ABDShared/docs/integration/INTEGRACION_PERFORMANCE_DECK.md) y [`ABDShared/Components/PerformanceDeck/README.md`](../ABDShared/Components/PerformanceDeck/README.md) (indexadas en `ABDShared/docs/README.md`).

### Bloque 4 — Secuenciador / Matriz de 16 Pasos (Estilo Groovebox MC-303), Pianola y Transporte
- [x] **Motor C++20 y Contrato de Patrón Universal en `ABDShared` (`PatternSequencerEngine.h` & `abd_pattern.schema.json`):**
  - C++20 RT-safe en `ABDShared/Code/SynthCore/PatternSequencerEngine.h` basado en ticks PPQ (96/480), bucles de compases múltiples (1..32), reproducción de notas, acentos Roland (`vel > 100`), swing MPC y automatización de parámetros continua.
  - Contrato JSON `abd_pattern.schema.json` y `abdPattern.ts` en `@abdsynths/contracts` (validado con 31/31 tests).
  - Test suite en C++ (`testPatternSequencerEngine`) en `SynthCoreTests.cpp`.
- [x] **Utilidad Universal `PianoRollModal` en `ABDShared` (`ABDShared/Components/PianoRoll/`):**
  - Desarrollada la utilidad universal modeless (`pianoRollModal.js`, `pianoRollCanvas.js`, `pianoRollVelocityLane.js`, `pianoRollViews.js`) en módulos `< 200` líneas.
  - **Vistas duales:** *Piano Roll Cromático* (teclado vertical) y *Drum Grid Rítmico* (nombres de los instrumentos del kit).
  - **Carril inferior de velocidad y automatización:** Detección de acento analógico Roland con línea de umbral destacada en **100** (`vel > 100 = ROLAND ACCENT`) y etiqueta `[ACC]`.
  - **Grabación y reproducción de movimiento de parámetros (*Motion Recording*):** Registro continuo de curvas para Cutoff, Resonance, Pan, etc. con reproducción reactiva en los controles visuales.
  - Validada con Vitest en `ABDShared/tests/pianoRollModal.test.js` (5/5 tests pass).
- [x] **Integración en `ABDMCX0X` (Pianola, Paso a Paso y Pads):**
  - [x] Conectar la tira de 16 botones superiores (`McxStepStrip`: `PART SEL`, `PART MUTE`, `PART SOLO`, `STEP MUTE`, `ACCENT`, `SLIDE / GLIDE` + *chaser* en vivo), el transporte maestro (`McxMasterPanel`) y `PianoRollModal` al secuenciador nativo C++20 `McxPatternSequencer` (`Play`/`Stop`, `Loop`/`One-Shot`, `Bars`, `Swing`, patrones, *Motion Recording*, `onNotePreview`). *(Verificado en `.\build.bat full` — `8/8` CTest.)*
  - [x] Conectar la matriz de pads (`MpcPadModal` con selector `REC Q: OFF|1/8|1/16|1/32`, modos `DRUM`/`CHROM`/`16 LVL` de velocidad y `IN-KEY`) hacia `PianoRollModal`. *(Grabación en vivo en segundo plano independiente de si el Piano Roll está abierto — teclado WebUI/pads y MIDI entrante C++ —, Note Repeat/Roll, Pad Perform `CHORDS` y `16 Levels` `VEL|TUNE` verificados en CTest y Vitest).*
- [x] **Secuenciador / Matriz de 16 Pasos Directa por Parte (`stepMatrix` — `McxStepStrip` + `McxStepStripTrRec`):**
  - Tira/matriz de 16 pasos estilo groovebox física MC-303 / TR-REC (`WebUI/src/ui/McxStepStrip.ts` + `McxStepStripTrRec.ts`) para programar, disparar y monitorizar patrones rítmicos o melódicos en tiempo real por parte.
  - Botones con LEDs de paso (`step-led`), modos `TR-REC` (Drum/Cromático), `ACCENT`, `SLIDE / GLIDE` y cabezal *chaser* en vivo.
  - Selección de parte activa mediante selector instantáneo y edición rápida de notas por paso.
- [x] **Transporte extendido en `CompactTransportBar` + C++20:** ubicado centrado en `McxNavbar` (`mode: 'navbar'`, `compact-transport-navbar.css`), liberando Rack 19'' y Master como dos columnas laterales de alto completo colapsables independientemente (`McxNavbarAndSideCols.test.ts`). Incluye `RTZ`, `Rew`/`FF` por compás, `Play`, `Pause`, `Stop`, `Record` (*Overdub/Replace*), `Loop`, `Metrónomo`, `Count-in (0..2 compases)`, edición inline de BPM, **`Tap Tempo` dedicado** con pulso visual (`compactTransportBar.js` + `McxMasterPanel.ts`) y **selector explícito `SYNC: HOST | INT`** conectado al backend C++20 (`McxEngine::setHostSyncEnabled`, `McxPhase15LivePerfTests.cpp` T6).
- [x] **Utilidades MIDI de Inserción por Parte:**
  - [x] **Note Repeat / Roll**, **Pad Perform** (`CHORDS` tríadas diatónicas), **16 Levels** (`VEL | TUNE | CUT | DEC | ATT` vía `onPadParamPreview`), **MPC Swing (`50..75 %`) + Humanize**, **`GrooveArpeggiator`** y volcado directo **`Print -> SEQ`** de Arp y Acordes al Piano Roll (`McxPrintArpToPattern.ts` + `McxPrintPatternWiring.ts` + `GrooveArpeggiatorModal.js` + `McxMidiModalsFactory.ts`).
- [x] **Estudio e Integración de Bancos Sliced (Loops tipo REX2 / Recycle — Opción A vía `.abdbank`):**
  - El parsing/descompresión `.rx2`/`.rex`/`.rcy` y corte por transitorios se mantiene centralizado en `ABDNeuModMakr` + `ABDShared` (`DwopDecompressor` + `rawSamplerParsers` con `muteGroup: 1` y `sourceBpm`), exportando un `.abdbank` canónico sin duplicar decoders en `ABDMCX0X` (`cli/export/writeTargets.ts` + `sliceSequenceBuilder.ts` + fix en `patchBuilder.ts`).
  - Reproducción sincronizada al tempo sin timestretching destructivo mediante `drumKits[].defaultSequence` (`McxDrumKitPatch` en `abdStructuredRompler.ts` + `RomplerBankIndex` + `RomplerBankIndexLoader`).
  - Mapeo automático de slices a matriz de 16 pads con bancos `A/B/C/D` (hasta 64 slices), disparo *One-Shot* y *choke groups* dedicados (`muteGroup: 1`), más vista previa de forma de onda PCM con botón `WAVE` ON/OFF en `MpcPadMatrix` (`mpcPadWaveHelper.js`) y dentro de las notas de `PianoRollCanvas` (`pianoRollWaveHelper.js` + `wavePeaks` en `RomplerPresetSerializer.cpp`).
  - Carga automática única de la secuencia por defecto y etiquetas de slices (`ps.sliceMap`) al secuenciador y Piano Roll para edición/reordenación (`McxSlicedLoopSync.ts` + `McxSlicedLoopSync.test.ts`).
- [x] **Funciones Avanzadas de Cuantización y Shuffle / Swing (✅ VERIFICADO):**
  - Cuantización de notas (tanto en grabación en vivo como post-edición): rejillas `1/4`, `1/8`, `1/8T`, `1/16`, `1/16T`, `1/32` y `1/64` (`applyQuantizeGrid` en `McxPatternSequencerRecord.cpp` + `pianoRollContract.js`).
  - Parámetro de intensidad de cuantización (*Quantize Strength / Magnetismo* de 0 % a 100 %).
  - Algoritmo de Shuffle / Swing configurable (rango 50 % a 75 %) con micro-timing en pulsos pares.
  - Presets y función de humanización (`Soft`, `Med`, `Loose`) sobre tiempo y velocidad.
  - [x] **Soporte de Secuencias para Bancos Sliced Loop / REX2:**
    - Carga automática de la secuencia / patrón por defecto cuando un `.abdbank` incluye `defaultSequence` (slices mapeados a notas consecutivas con sus puntos de disparo originales) vía `McxSlicedLoopSync` + `McxAbdbankParser` + `McxSoundBankManager`.
    - Edición, audición, re-ordenación y previsualización `WAVE` opcional de slices en el Piano Roll (`drum` / slice grid) y Pads (`A/B/C/D`).
  - [x] **Importación y Exportación de Secuencias (`.abdseq` / JSON):**
    - [x] Exportar secuencias a descarga de navegador en formato JSON `.abdseq` y carga mediante selector/drag-drop en `PianoRollModal`.
    - [x] Persistencia directa en `<WorkingDir>/Sequences/` desde el explorador del instrumento (`McxSequenceLibrary.ts`, `McxSequenceLibraryWiring.ts`, `McxSequenceBridgeHelpers.h`, barra `SEQ LIB` en `PianoRollModal`).
- [x] **Modo Canción (`Song Mode`) y Escenas en Vivo (`1..8`) cuantizadas al compás (Bloque 4B — ✅ VERIFICADO `10/10` CTest):** `McxSongAndScenes` + `McxSongJsonCodec` + `McxSceneBar` (`Alt+1..8`) + `McxSongDrawer` (`Ctrl+M`) + `McxPhase9SongScenesTests.cpp` (`T1..T8`, `100 % pass`). **Exportación:** `McxMidiExporter` (SMF Type 1 Pattern/Song + *Drag-to-DAW*), `McxWavWriter` (`renderEngineOfflineWav` 16-bit estéreo Master/Part/Bank/Stems en C++/JUCE 9/WASM) y `McxExportModal` (✅ VERIFICADO).

### Bloque 4B — Soporte Multi-Banco `.abdbank` por Pista (`✅ VERIFICADO — Punto 1 / 9/9 CTest`)
- [x] **Mezcla Multi-Banco `.abdbank` en Wave Pool Unificado (`McxPhase8MultiEngineTests` T4..T6):**
  - Permitir que diferentes pistas de las 16 partes carguen simultáneamente sonidos de distintos contenedores `.abdbank` (`McxMultiBankManager` + `RomplerWavePool` compartido en `McxEngine`).
  - Coexistencia en el *Wave Pool* unificado sin colisión de identificadores (`(bankId, waveId)`) y deduplicación por *refcounting*.
  - Carga selectiva on-demand vía `RomplerBankIndex` (`McxLibraryService` indexa disco con `0` bytes PCM decodificados y carga solo las ondas del Tone/Kit elegido con GC diferido `collectUnusedWaves()`).

### Bloque 5 — Performance Avanzada, Multi-Motor, Multi-Out y Hardware vía MIDI Learn
- [x] **Performance en directo:** **Track/Pad/Bank Mute cuantizado al compás ✅ (`3a`)** (`McxQuantizedMuteState.h` + `McxQuantizedMuteController.ts` + `Q·BAR`), **capas por pad C++20 RT-safe ✅ (`3d`)** (*Velocity Zones / Round-Robin / Random* en `McxPadLayerSelector.h` + `McxPartState.h` + `McxEngineControl.cpp` + `McxPhase15LivePerfTests.cpp` T4), **Q-Links contextuales UI ✅ (`3b`)** (`McxQLinksModel.ts` + `McxQLinksBar.ts` `MIX|TONE|RACK|PADS|MST` + `AUTO` en barra colapsable) y **Megamix cuantizado al compás ✅ (`3c`)** (`McxMegamixController.ts` + `McxMegamixModal.ts` con 8 slots `.mcxprj`, cuantización `1B|2B|4B` y `BPM: LOCK|PROJ`).
- [ ] **Guardado Dual DAW + Multi-Out VST3 + Nuevos Motores:** chunk referencial ligero vs bundle portable `.abdbank` con *tree-shaking*; salidas estéreo auxiliares opcionales en VST3; ampliación de motores por parte (`VA`, `FM`, `Spectral/DDSP`).
- [x] **Hardware Externo como Controlador de Entrada (`MIDI Learn`):**
  - [x] **Aprendizaje N:M y Mapeo CC Runtime (`McxMidiLearnWiring.ts` — ✅ VERIFICADO):** `createMidiLearnStore`, `attachMidiLearnUI` y matriz `createMidiLearnDrawerContent` sobre parámetros de mezcla (`Part Level`, `Part Pan`, envíos `A..D`, filtro, envolvente, drive, EQ, LFOs y `Master Volume`) con persistencia (`abdmcx0x.midiLearn.v1`) y despacho WebMIDI (incl. NRPN `CC99/CC98/CC6`).
  - [x] Autodetección desde disco (`McxMidiLearnDiskLibrary.h` / `<WorkingDir>/MidiLearn/<device>.json` + `McxMidiLearnAutoDetect.ts`): perfiles `roland_mc303`, `boss_dr5`, `roland_tb303`, `emu_emax2` y `generic_cc` escaneados en JUCE y navegador con matching por puerto MIDI y Universal Identity Reply (`F0 7E ... 06 02 ... F7`).

---

### Backlog Compartido (`ABDShared`) — Componente Modular de Rack de Efectos, Inserciones y Carátulas Canónicas
- [x] **Arquitectura de Enrutamiento Flexible (Multi-Entrada & MultiBus):**
  - Implementado en `ABDShared::MultiBusFxRack` (`MultiBusFxRackModal`, `MultiBusFxRackLcd`): 4 buses de envío estéreo (A..D) asignables a 8 bahías físicas del armario modular 19'' o ruteo interno.
  - Topologías intercambiables: Paralelo, Cascada Serie (1->2 | 3->4, etc.) y Mixto con matriz CRT LCD reactiva.
  - Sincronía determinista de bahías (`syncSlotIndices()`, `rackSlots.indexOf(b)`) para ruteo consistente de títulos, selectores y carátulas.
- [x] **Modal de Edición Dedicada por Efecto con Carátula Propia (`FxFaceplateModal` en `ABDShared`):**
  - Al pulsar `[ Editar Carátula B# ]`, se abre `FxFaceplateModal` con su propia interfaz fotorealista:
    - `Re201Faceplate.js` (Roland Space Echo con cinta animada y selector de 12 modos).
    - `ZitaReverbFaceplate.js` (visualizador de curva y damping).
    - `BbdChorusFaceplate.js` (Roland Juno BBD con modos I, II, I+II).
    - `StereoDelayFaceplate.js` (delay BPM sync con ping-pong).
    - `SaturationFaceplate.js` (emulación de cinta y válvulas con 4 curvas de saturación).
    - `GenericFxFaceplate.js` para cualquier algoritmo adicional.
- [x] **Cadena de Plugins e Inserciones MIDI en la Pista (`McxToneTabMidiFx`):**
  - Estructuración en 4 etapas: (1) Fuentes & Edición de Secuencia (Pianola y Pads MPC 4x4), (2) Inserción MIDI 1: Arpegiador Groove (`GrooveArpeggiatorModal`), (3) Inserción MIDI 2: Escala y Transposición, y (4) Macros de Pista (offsets semánticos no destructivos).
  - Selector de Cuantización de Entrada (`REC Q: OFF | 1/8 | 1/16 | 1/32`) en `MpcPadModal.js` para grabación en tiempo real en la pianola con 0 ms de latencia auditiva.
- [ ] **Calibración Física de Efectos (`ABDAudioLab`):**
  - Medir en hardware real (**Roland MC-303**, **Boss DR-5**) las curvas `TIME/RATE`, `EFX LEVEL`, tiempos de tap y respuestas al impulso para pasar `RolandGsMc303FxProfile::kMeasuredHardware` de `false` a `true`.

---

### Fase 12B — Puerta de Saneamiento Pre-Fase 13 (Completada antes de Fase 13)

> Plan de ejecución detallado, anclajes por archivo y lista completa de verificación en [PLAN_SANEAMIENTO_PRE_FASE13.md](file:///d:/desarrollos/ABDSynths/ABDMCX0X/DOCS/PLAN_SANEAMIENTO_PRE_FASE13.md).

- [x] **Oleada P0 — Bloqueantes Críticos DSP, Realtime, Contratos y Modales (`[CR-01]`..`[CR-11]`):**
  - Corregir ruta Master y Multi-Bus FX cuando existen bahías activas en `McxOutputAndFx`, implementar bypass real/Dry-Wet y ramas DSP faltantes en `McxRackChassis`, eliminar mutaciones desde el hilo UI hacia el DSP en `PluginEditor` / `McxRackBridgeHelpers`, evitar cortes y doble procesado en inserciones directas y remapear rutas al mover ranuras + cablear parámetros reales en `McxRackSlotBridge`.
  - Reparar tabla `mcxParamIds.ts` y contrato `GlobalLfoModal`, corregir escala de velocidad `8..127` en `McxMidiModalsFactory`, arreglar `McxSynthModal` (pantalla en blanco y modo modeless), exportar `_drainMidiOut` con selección real de puerto WebMIDI, corregir `PianoRollModal` (`this.opts`/`partIndex` y cuantización) y pasar `MpcPadModal` a `show()`.
- [x] **Oleada P1 — Sincronía de los 3 Mundos (C++ / WASM / WebUI) y Persistencia (`[ME-06]`..`[ME-08]`, `[DT-01]`..`[DT-03]`, `[DT-06]`):**
  - Cablear controles placebo de `multiBusFxRackModal.js`, WASM y `McxMasterPanel`, persistir nombres de presets guardados, asegurar resincronización DAW/WebUI vía `uiReady` sin sobrescribir con `localStorage`, centralizar sincronía de pista/formato en `McxAppState`, desacoplar `onAudioStatus` y sustituir `lfoPhase` simulado por telemetría DSP real.
- [x] **Oleada P2 — Ergonomía `1280x720`, Ventanas Modeless y Claridad UX (`[ME-09]`, `[DT-04]`, `[DT-05]`):**
  - Ajustar rejilla horizontal (Rack + tiras + Master/Transport), estandarizar ventanas modeless con drag/z-order y limpieza de listeners `keydown`, reemplazar `window.prompt()` en `McxRackColumn`, añadir `SOLO ACTIVE — CLEAR`, limpiar controles muertos (`NUKE`, Macros vacío) y completar i18n/atajos.
- [x] **Oleada P3 — Saneamiento DRY, Tokens CSS, SVG y Límites `< 300` / `< 200` (`[ME-01]`..`[ME-05]`, `[ME-10]`, `[DT-07]`):**
  - Definir los 11 tokens CSS faltantes, erradicar colores fijos y emojis/glifos textuales por SVG `currentColor` en `ABDShared` y `ABDMCX0X`, dividir `GrooveArpeggiator.h` y archivos JS/CSS sobredimensionados en `ABDShared`, consolidar copias duplicadas, retirar archivos muertos y resolver los errores `tsc`.
- [x] **Oleada P4 — Cobertura Automática e Infraestructura Pre-Fase 13:**
  - Añadir tests CTest/Vitest de regresión para P0-P1 y dividir archivos puente críticos antes de ampliar a `kNumParts = 64`.

---

### Fase 13 — Expansión a 64 Pistas (`8×8` Bancos `A..H`), Router MIDI DAW Real y Live Performance
- [x] **13A — Core C++20 64 Pistas, Router MIDI Físico Real y Escenas 64-bit (`✅ VERIFICADO 13/13 CTest + JUCE 9 + WASM`):**
  - Expansión de `McxEngine`, `GrooveShuffleEngine`, `McxCommandQueue`, `McxPatternSequencer` (compacto, 0 % CPU en reposo para pistas desactivadas) y `McxBankManagerBridge` (`abd_mcx0x_preset_v2` con compatibilidad `v1`) a **64 partes** organizadas en `McxBankLayoutState` (Bancos **A+B** activos inicialmente `0..15`, resto limpios/desactivados).
  - Router multipuerto nativo **`McxNativeMidiRouter.h`**: solo dispositivos físicos reales del SO con nombres exactos (cero puertos ficticios, apertura perezosa bajo demanda en WinMM/CoreMIDI) + colas SPSC lock-free bidireccionales y libertad total para compartir `(puerto, canal)` entre pistas internas o hardware.
  - Máscaras de 64 bits (`std::uint64_t` + JSON `muteMask64` en 4 palabras de 16 bits) en `McxSongAndScenes` y verificación completa en `Tests/McxPhase12SixtyFourPartsTests.cpp`.
- [x] **13B — Consola `8×8`, Rail de Bancos `A..H`, Pines/Cascada, Puertos Reales y `StepButtonStrip` (`✅ VERIFICADO tsc + Vitest 10/10 + build.bat full`):**
  - **Rail vertical izquierdo `McxBankRail`:** hasta 8 bancos (`A..H` + `+`), cada uno con token de color WCAG (`ABDShared/Assets/styles/tokens/bank-colors.css`), indicador de actividad LED y respiración suave en banco activo (`prefers-reduced-motion`).
  - **Mezclador de 8 canales visibles (`~105 px` a `1280×720`) y motor puro `McxBankLayout.ts`:** identidad DSP estable (`partId 0..63`), pines protectores (con *"Desfijar banco"*), borrado dejando hueco libre + `+ Añadir parte` exclusivamente en el primer hueco libre, compactación/renombrado de bancos vacíos preservando puerto/canal MIDI, y reordenación Drag & Drop / popover `"Mover a..."` con cascada automática que salta pines y crea banco de desbordamiento hasta `H`.
  - **Puertos MIDI reales en `McxInstrumentRouteModal` y `McxSettingsModal`:** selectores reales IN/OUT en `INT`, `EXT` y `A+B` + habilitación y refresco de interfaces del SO.
  - **Emparejamiento en `McxStepStrip` + Popover WCAG (`ABDShared/stepButtonStrip.js`):** bloques de color por banco (`A+B`, `C+D`, último banco impar siempre a la derecha p.ej. `B+C`, solo `A` + derecha deshabilitada si únicamente existe `A`, huecos deshabilitados) y popover con nombre de pista y estado de mute.
- [x] **13C — Song/Scenes `A..H × 8` (`muteMask64`), Live Mute-Bank y Cierre Documental:**
  - Matriz de mutes dinámica por bancos activos (`A..H × 8`) en `McxSongDrawer` con botón **Mute Bank** por fila y serialización sin pérdida sobre `muteMask64`.
  - Botón rápido en vivo de **Mute Bank** (`M`) en `McxBankRail` sin cambiar la pista enfocada y atajos en directo `Alt+1..8` (cola compás), `Shift+Alt+1..8` (disparo inmediato), `Alt+A..H` (cambio de banco) y `Shift+Alt+A..H` (mute de banco en vivo).
  - Tests en `WebUI/src/ui/McxSongScenes64.test.ts` y actualización completa del `ROADMAP.md`.

---

### Fase 14 — Reproductor E-mu Emax II (`emax_synth`) e Ingesta `emax2_disk`
- [x] **14A — Motor `ISoundEngine` clean-room y registro multi-motor:**
  - `ABDShared::EmaxSoundEngine` modularizado en `ABDShared/Code/SynthEngines/Emax/` (`EmaxWaveSincReader.h`, `EmaxSoundEngine.cpp`, `EmaxSoundEngineParams.cpp`, `EmaxSoundEngineRender.cpp`, todos `< 260` lín.) con `supportsDrumMode: false`, carga directa de `.abdbank` en `McxMultiBankManager` (conservando `kEmaxTypeIndex`), generador interno de 16 bits por arquetipo cuando no hay PCM externo y auto-sleep sin voces activas.
  - Corregidos en auditoría: activación de capa primaria para `voice = 0`, mapeo completo del rango `filterQ` (`0..1` -> `Q 0.55..5.5`) y offset positivo de velocidad en ataque AHDSR.
  - `McxEngineRegistry` registra `emax_synth` en la ranura `7` (desplazando `abyssmind_synth` a la `8`) y `kMaxEngineTypes = 12`; el descriptor declara `supportsBankArchives: true`. **Cifra histórica de la Fase 14:** desde `c3bb6f1` (2026-11-30) la capacidad es **32** y el registro tiene 19 motores en los slots 0–18 (`emax_synth` sigue en `7` y `abyssmind_synth` en `8`).
- [x] **14B — Menús del OS, carátula oficial y panel WebUI:**
  - SSOT en `ABDShared/Components/SynthEngines/Emax/` (`emaxParamSpecs.js` con `EMAX_FACTORY_PRESETS`, `emaxMenuView.js`, `EmaxEnginePanel.js`, `emax-panel.css`), carátula oficial `emu-emax2.webp` (`512×228`, SHA256 `18a1145fad7e`), enlace CDD en `unifiedEngineControlSpecs.js` y fallback `McxEngineCatalogDefaults.ts` con los 8 presets reales.
- [x] **14C — DSP G/H y promoción a `ABDShared::DspCore`:**
  - Promovidos `DspEmaxHChipFilter.h` (`abd::dsp::EmaxHChipFilter`, dos biquads `Q2.14` con LUT coseno logarítmica de 512 entradas a `39.0625 kHz`, *slew* `>> 6` y `softSaturate`/`quantize16`) y `DspTb303DiodeLadder.h` (`abd::dsp::Tb303DiodeLadderFilter`) a `ABDShared/Code/DspCore/` cumpliendo `IsFilterStage<T>`.
  - Detalle del modelo G/H en [`DOCS/EMAX_II_DSP_MODEL.md`](DOCS/EMAX_II_DSP_MODEL.md).
- [x] **14D — Ingesta `emax2_disk` en `ABDNeuModMakr`:**
  - Detector repartido en `Emax2Layout.ts` / `Emax2Core.ts` / `Emax2Zones.ts` / `Emax2Detector.ts`, conversión PCM16 LE byte a byte a WAV y delegación en `importSfzText`; API `detect()`, `listZones()` y `describe()`. Contrato y límites en [`ABDNeuModMakr/DOCS/EMAX2_INTAKE.md`](../ABDNeuModMakr/DOCS/EMAX2_INTAKE.md).
  - Validación: `npm run verify` **111/111** suites; prototipo EXB previo `HipHopProducer_full.abdbank` con 840 ondas / 210 tonos y `errors: []`. Imagen `.EZ2` real (copia temporal, `100,528,128` B) detectada en `0x13F000`: 11 presets / 6 samples / 70 zonas; el puntero de heap `0x0C8` se normaliza restando `CPU_BASE = 0x8000`.
- [ ] **Pendiente para Fase 14 (no bloqueante):** ampliar la validación a más bancos `.EB2/.EM2/.EZ2` con voz primaria/secundaria y 88 zonas; renders de hardware para ajustar curvas; TDM nativo a 39.0625 kHz con upsampling explícito del host. Controles MIDI en pantalla diferidos a Fase 2.

---

### Backlog & Análisis Técnico: Sidechain Ducking Dual (Audio vs MIDI) y Rack FX
- [x] **Implementación Activa de Ducking Dual (Audio + MIDI):**
  - **Detección por Audio (Envelope Follower sobre Pista de Batería/Bombo):** En producción de estudio clásica (compresores VCA estilo SSL Bus, DBX 160 o DAWs como Ableton Live / FabFilter Pro-C), el ducking se dispara mediante una señal de audio real (Key Input). El seguidor de envolvente detecta el pico o valor RMS de la pista de bombo (Pista 9 o cualquier pista configurada como `isDrumKit`), reaccionando instantáneamente a la dinámica real del sonido.
  - **Disparo Rítmico por Notas MIDI (Ghost Trigger / MIDI Pumping):** En producción electrónica moderna (estilo Nicky Romero Kickstart, Cableguys VolumeShaper, LFO Tool), se prefiere el disparo por evento MIDI (notas 35 y 36 de bombo en la pista o una pista oculta "ghost"). Esto garantiza una envolvente de decaimiento limpia y musicalmente perfecta independientemente de si el sample de bombo es largo, corto o está muteado acústicamente.
  - **Funcionamiento Dual en ABDMCX0X:** El chasis de efectos y el motor `McxEngine` combinan ambas señales (`manualDuckGate_ || (midiDuckEnabled_ && kickDuckEnvelope_ > 0.05f) || (audioDuckEnabled_ && audioDuckEnvelope_ > 0.08f)`), permitiendo trabajar con loops/muestras de audio o secuencias MIDI sin configuración manual previa.
- [x] **Sidechain Ducking Avanzado (✅ VERIFICADO en C++20/WASM/JUCE/`ABDShared`):**
  - Selector de pista de sidechain dedicada (`sourcePart`: `Auto` o cualquiera de las pistas `P01..P64`) en `McxSidechainConfig` y `multiBusFxSidechainBar`.
  - Filtro paso-alto biquad de 2 polos (`hpfHz` configurable `40..300 Hz`) en la rama de detección para subgraves.
  - Parámetros accesibles desde UI: profundidad (`depthDb` `-48..-3 dB`), ataque (`1..100 ms`), liberación (`20..1000 ms` o sync `1/16`, `1/8`, `1/4`) y slider `duckAmt` por bahía en `FxFaceplateModal`.
- [x] **Revisión del Rack de Efectos y Monitor CRT LCD (✅ VERIFICADO en C++20/WASM/JUCE/`ABDShared`):**
  - [x] **Diagrama de Flujo Vectorial Dinámico y Encadenamiento en Serie:** En `MultiBusFxRackLcd` (`multiBusFxRackLcdPaths.js`), dibujo dinámico SVG de las 10 topologías (`0..9`), atenuación de ramas desconectadas/en bypass y flechas/controles de encadenamiento en serie (`OUT: MASTER | -> B#` / `chainTargetSlot`).
  - [x] **Centralización de Carátulas Canónicas en `ABDShared`:** Definición completa de estilos (`fx-faceplates.css`), contratos (`fxFaceplateBridge.ts`), registro (`fxFaceplateRegistry.js`), modal (`FxFaceplateModal.js`) y carátulas dedicadas fotorealistas (`Re201`, `ZitaReverb`, `BbdChorus`, `StereoDelay`, `Saturation`, `Flanger`, `MidasEq`, `FairComp` y `MoodFilter` + `Generic`) 100% centralizadas y consumidas desde `ABDShared`.

---

### Futuras Mejoras de Arquitectura & Investigación Cross-Project (Backlog Estratégico)

- [ ] **Investigación y Convergencia de Arpegiadores Cross-Project:**
  - Auditar en profundidad las implementaciones de arpegiador de toda la suite de proyectos (`ABDMS2000`, `ABDEep`, `ABDMCX0X`, `ABDNeuModMakr`, etc.) para extraer lo mejor de cada una (modos UP/DOWN/ALT/RANDOM/CHORD/POLY, swing/groove template, ratcheting, probabilidad por paso, longitud variable y mutación melódica).
  - Diseñar un módulo o motor unificado en `ABDShared::SynthCore` que sea 100% compatible y sustitutivo para todos los sintes y grooveboxes de la suite, garantizando cero roturas de API y máxima expresividad musical.

- [ ] **Serialización Estandarizada de Parámetros de Canción / Estado Global:**
  - Revisar la persistencia de canciones (`Song Mode` / Escenas / Partes) para asegurar que el 100% de los parámetros y estados de cada parte (incluyendo macros, capas, routing, micro-parámetros y envolventes) queden guardados sin excepción ni pérdida.
  - **Soporte Polimórfico Multi-Motor Obligatorio:** El serializador debe tratar de forma nativa la diversidad de motores (`ISoundEngine`). Una parte puede estar ejecutando `StructuredRompler`, `MCS-48 Micro-Synth`, `External MIDI` o futuros motores (`JUNiO-601`, `MS2000`).
  - Investigar e implementar un patrón estándar de serialización distribuida siguiendo las mejores prácticas de la industria (p. ej. *Visitor / Tree Serializer* / `ISerializablePart` o interfaz unificada `exportState()` / `importState(json)` por parte y motor):
    - Cada motor (`ISoundEngine`) serializa su propio sub-árbol tipado bajo `"engineState": { "typeId": "mcs48_synth", "version": 1, ... }` mediante `serializeStateJson()` / `deserializeStateJson()`.
    - Cada parte o motor expone su esquema canónico completo de parámetros con tipos, rangos y valores por defecto.
    - El guardado de canción solicita el snapshot estándar a cada parte activa y compone el árbol JSON unificado de forma atómica y determinista.
    - Garantizar migración limpia con compatibilidad hacia atrás (`schemaVersion`) e inmunidad a cambios internos o adición de nuevos motores en la suite.

- [x] **Gestión de Proyectos, Plantillas y Recientes en la Barra de Navegación (Estilo Akai MPC / Logic Pro):**
  - Desacople completo del menú `Archivo` de la `Navbar` (eliminadas las dependencias heredadas del ROMpler para dejar el núcleo neutro):
    - **Nuevo Proyecto Vacío (`Ctrl+N`):** Limpieza total a estado inicial en blanco (una sola pista activa en Banco A-01 / Part 0 vacía y en Init Tone, todas las demás pistas 2..64 deshabilitadas, secuencias limpias sin notas ni loops demo, rack de efectos modular de 8 bahías y envíos purgados a cero, layout de un solo banco).
    - **Plantillas de Inicio de Proyecto (Starter Templates):**
      - *Vacío (Desde Cero):* Proyecto con 1 pista activa y vacía en Banco A-01.
      - *Demo de Fábrica (MC-303):* Restauración completa de las 16 partes, tonos y patrones de demostración.
      - *Iniciador 8 Pistas Básico:* Banco A precargado con 8 pistas diferenciadas (Kick, Snare, HiHat, Perc, Bass, Keys, Lead, Pad).
      - *Electrónica / Synthwave:* Ritmo 4-on-the-floor con bombo TR, contratiempo y bajo acid.
      - *Directo 64P (MIDI Externo):* 64 pistas activas enrutadas en modo `EXT MIDI` a través de los bancos A..H.
    - **Guardar / Abrir Proyecto (`.mcxprj` / `Ctrl+S`, `Ctrl+O`, `Ctrl+Shift+S`):** Serialización completa determinista e importación directa.
    - **Proyectos Recientes:** Persistencia en `localStorage` con fecha y BPM.
  - **Jerarquía Canónica de Bancos y Presets ([DOCS/GUIA_BANCOS_ROMPLER_Y_PRESETS.md](DOCS/GUIA_BANCOS_ROMPLER_Y_PRESETS.md)):** Bancos de Pistas (`A..H`) en el carril superior; Bancos de Sonido PCM (`.abdbank`) y selección de instrumentos asignados exclusivamente al motor `ROMpler` por pista en su modal/panel; Presets (`.abdpart`) como estado procesado de la pista.

- [ ] **Integración de Sintetizadores Multi-Motor (`ABDMCS48SE` y futuros sintes de la suite):**
  - Guía maestra redactada en [`DOCS/GUIA_INTEGRACION_MULTIMOTOR.md`](DOCS/GUIA_INTEGRACION_MULTIMOTOR.md) y estándar canónico de las 4 capas asépticas + Definition of Done en [`SYNTH_ENGINE_INTEGRATION_GUIDE.md`](../ABDShared/Docs/integration/SYNTH_ENGINE_INTEGRATION_GUIDE.md).
  - [x] Integrar el sintetizador de microcontrolador 8-bit `ABDMCS48SE` (`GenericMcs48Machine` + `MonoVoice`) mediante adaptador `Mcs48SoundEngine` en `ABDShared::SynthEngines` vinculando directamente las fuentes originales por CMake (cero duplicación / cero forks).
  - [x] Registrar el tipo en `McxEngineRegistry` (conmutación en caliente de motor por pista con mapeo transparente de modulaciones a `TrackModRouter`).
  - [x] SSOT WebUI canónico en `ABDShared/Components/SynthEngines/Mcs48/mcs48ParamSpecs.js` consumido tanto por el standalone (`registry.gen.js`) como por el panel embebido.
  - [x] Carátula dedicada `Mcs48EnginePanel.js` en `ABDShared` sin duplicación, con soporte para knobs de voz, telemetría LCD y presets.
  - [x] **Desacoplo del Keybed en Modo Embebido:** Supresión del teclado virtual (`@abdsynths/midi-keyb`) en el panel embebido para evitar redundancia y ahorrar espacio vertical; notas, pitch bend y benders son despachados exclusivamente por el host.
  - [x] **Consumo Canónico en Standalone (`ABDMCS48SE`):** Refactorizado `ABDMCS48SE/WebUI` (`index.html`, `main.js`, `registry.gen.js`) para consumir directamente `Mcs48EnginePanel` desde `ABDShared`, eliminando la duplicación de marcado y scripts en el plugin individual (100% DRY, verificado con `vite build`).
  - [x] **Separación Canónica Gestor de Bancos vs Sintetizadores:** El Gestor de Bancos (`ABDBankManager` / `McxBankDrawer`) queda asignado exclusivamente a la Librería PCM / Rompler (`.abdbank`, ROMs, drum kits de muestras); los sintetizadores (`mcs48_synth`, etc.) son autónomos sin botón «Banco...» en su carátula, y la carga desde el gestor conmuta polimórficamente a Rompler.
  - [x] **Blindaje DSP en Release (Anti-Click NoteOff):** En `Mcs48SoundEngine`, corrección de caída de reloj de CPU a 8 Hz en `noteOff` (mantenimiento de afinación de `activeNote_` en fase de liberación) y reordenación del filtro DC Blocker sobre la señal cruda del DAC antes de la envolvente, eliminando el chasquido/crujido transitorio.
  - [x] **Integración y Revisión de `tb303_synth` (`Tb303SoundEngine`, slot `6`, `15/15`):** Núcleo DSP Roland TB-303 Devilfish en `ABDShared/Code/SynthEngines/Tb303/` (filtro diodo TeeBee promovido a [`DspTb303DiodeLadder.h`](../ABDShared/Code/DspCore/DspTb303DiodeLadder.h), escalado proporcional de `envMod` + sensibilidad a velocidad/acento, 16 presets de fábrica contrastados con `coarse` `-12/0/+12` y 7 presets limpios sin overdrive), paridad completa `15/15` en UI (`coarse`, `fine`, aislamiento `[hidden]` con `.tb303-panel [hidden]` / `.tb303-stage-grid:not([hidden])` en `tb303-panel.css`), capa aséptica `tb303ParamSpecs.js` (`TB303_FACTORY_PRESETS`, `tb303NormToDomain` / `tb303DomainToNorm` / `tb303WireToDomain` / `tb303DomainToWire`), contratos [`roland_tb303_parameter_spec.json`](../ABDShared/Contracts/roland_tb303_parameter_spec.json) + [`roland_tb303.json`](../ABDShared/Contracts/roland_tb303.json), sincronía instantánea de controles en `McxPartEngineBridge` + `McxParamRouter.h` y pre-escucha en grave `A2` (`45`, `vel 0.90`).
  - [ ] Incorporación de motores adicionales (`JUNiO-601`, `ABDMS2000` Virtual Analog).

- [x] **Revisión e Integración de Efectos de ABDMS2000 (Microcódigo Motorola DSP56362) — ✅ INTEGRADO (`6/6` algoritmos `68..73` en Rack 19'' + carátulas `Ms2000FxFaceplates.js`):**
  - Auditar y reutilizar directamente desde `ABDShared/Code/DspEffects/` los algoritmos modelados a nivel de microcódigo del chip DSP56362 del sintetizador MS2000:
    - **ModFX (Efectos de Modulación Vintage):**
      - *Stereo Chorus / Flanger (`DspMS2000ChorusFlanger.h`):* LFO parabólico $s(\phi) = 2x - x|x|$, buffers DRAM circulares en contrafase 180° y saturación suave de línea de retardo.
      - *3-Phase Ensemble (`DspMS2000Ensemble.h`):* 3 fases espaciadas a 120° con oscilador secundario *shimmer* y matriz de mezcla tri-tap analógica.
      - *4-Stage Phaser (`DspMS2000Phaser.h`):* 4 etapas all-pass biquad en cascada con barrido exponencial cuadrático y realimentación resonante.
    - **DelayFX (Líneas de Retardo Estéreo Sincronizadas):**
      - *Stereo / Cross / Pan Delay (`DelayFX.h` / `DspStereoDelay.h`):* Modos estéreo puro, rebote cruzado ping-pong e intercambio L/R sincronizados a subdivisiones de tempo (PPQ / BPM).
    - **Voice Distortion & Resonator (`DspMS2000VoiceDistortion.h`):**
      - Saturador no lineal $\times 256$ con emulación de resonador de cabina de altavoz a 3.4 kHz mediante transformada bilineal.
  - **Integración en el Armario Rack Modular 19'' de ABDMCX0X:**
    - Exponer los nuevos algoritmos en el selector de bahías (`McxRackEngineType` en `McxRackSlot.h`, `McxRackChassis.cpp`, `McxRackSlotBridge.cpp`) y en el catálogo WebUI (`multiBusFxRegistry.js`).
    - Diseñar e incorporar sus carátulas de faceplate dedicadas en `ABDShared/Components/FxFaceplates/` (estética industrial MS2000 con acabados teal/azul oscuro y serigrafía vintage) conectadas a `FxFaceplateModal.js`.
    - Garantizar 100% DRY: enlace directo a los archivos canónicos de `ABDShared` sin forks ni código duplicado, auto-sleep dinámico con 0% CPU en reposo y serialización determinista de parámetros en el estado de canción.

---

### Estudio de Recursos y Expansión Futura (`_RESOURCES` — Pendiente de Estudio)

> Auditoría técnica read-only de `D:\desarrollos\ABDSynths\_RESOURCES` (`132.805` archivos / `~58,5 GiB`) conservada como backlog estratégico. **Regla estricta:** nunca versionar ROMs, dumps de firmware (`ms2000\firmware\`, `roms\`), `.ebl`, `.rx2` ni binarios/SDK propietarios (`v-machine`, `vst2sdk`, `MidiQuestPro`, `BrainMapper`); aplicar *gate* legal previo (GPL/AGPL vs MIT/Apache-2.0 / reescritura clean-room).

- [x] **Frente 5 (En integración activa) — Nuevos Efectos DSP Boutique/Hardware para el Rack 19'' (`26 -> 30` motores):**
  - `golana_reverb` (`fxId: 78`, `McxRackEngineType::GolanaReverb = 27`): modos Room, Spring Tank (cadena dispersiva all-pass), Paley 8×8 Hall FDN y Metal (`Golana-main/firmware/src/fx.c`).
  - `iterum_delay` (`fxId: 79`, `McxRackEngineType::IterumDelay = 28`): delay multimodo de 11 eras (`Digital`, `80s 12-Bit`, `BBD MN3005`, `Tape Multi-Head`, `Ping-Pong`, `Multi-Tap`, `Reverse`, `Shimmer`, `Granular`, `Spectral`, `Freeze`) inspirado en `krate-audio-main/plugins/iterum` (MIT).
  - `re201_wdf` (`fxId: 80`, `McxRackEngineType::Re201Wdf = 29`): Tone Stack WDF 5F6-A + histéresis magnética de cinta Jiles-Atherton RK4 + tanque de muelles Waveguide (`RE201models-main`).
  - `kr106_chorus` (`fxId: 81`, `McxRackEngineType::Kr106Chorus = 30`): emulación calibrada con `ngspice` del chorus Juno-6/60/106 dual MN3009 BBD con filtros TPT SVF `BBDFilter`, pérdida CTE y ruido/clics de reloj (`kr106/Source/DSP/KR106Chorus.h`).

- [ ] **Ampliación `ABDNeuModMakr` y Catálogo `.abdbank` / Loops (Pendiente de Estudio):**
  - Reparar contrato `nmm_list_formats` (devuelve array donde se espera record).
  - [x] Conversión EXB → `.abdbank` validada (`HipHopProducer_full.abdbank`: `847` `.ebl` → `847` WAV, `840` ondas / `210` tonos, `errors: []`) e ingesta `emax2_disk` implementada (ver Fase 14).
  - [ ] Pendiente: detección automática `.exb` (antes de Akai S900), soporte E5S1 / `.ebl` e ingesta directa `.7z` para los `155` bancos E-MU en `_RESOURCES\samplers\E-MU (EXB)` (prototipo `HipHopProducer_full.abdbank` validado con `840` ondas / `210` tonos / `<= 1 LSB`).
  - Añadir parser REX2 (`.rx2`, chunks `REX2HEAD`/`SLCE`/`SDAT`) para los `24` loops reales de `_RESOURCES\rex recycle` (`Bossanova.rx2`, `Rock-1.rx2`, `Samba.rx2`, `Rhumba.rx2`, `RockPop_70.rx2`, `Soul_75.rx2`).
  - Promover bancos validados desde `PENDING` (`Roland_CM32L_V102`, `Roland_D110_V110`, `Roland_MT32_Drums`) e ingestar nuevos `.syx`/kits (`673` `.syx` D-50, `38` `.syx` JV-880, `188+` `.syx` Casio CZ, `240` presets Juno `kr106`, kits WAV MC-303/808/909/R-8, `.sf2`/`.AKP`/`.xpm`).

- [ ] **Candidatos a Nuevos Motores `ISoundEngine` y Unificación Multi-Motor (Pendiente de Estudio):**
  - [x] Ampliada `kMaxEngineTypes` en `Source/DSP/Core/McxEngineRegistry.h` de `12` a **`32`** (`c3bb6f1`, 2026-11-30), por encima del `16`/`24` que pedía este punto: hoy hay **19 motores** en los slots 0–18 (`emax_synth` en `7`, `abyssmind_synth` en `8`, `kRolandS7xxTypeIndex = 18`), así que quedan 13 huecos libres antes de volver a tocarla.
  - **Completar C++ de motores ya listados en catálogo UI:** portar `juno601_synth` (`ABDJUNiO601` + `kr106`), `ms2000_synth` (`ABDMS2000`) y `abyssmind_synth` (`ABDOmegaUnified`) a `ABDShared::SynthEngines`.
  - **Tabla de los 10 candidatos nuevos evaluados (verificando 0 colisiones de `typeId`):**

| Prioridad | `typeId` / Clase propuesta | Fuentes clave bajo `D:\desarrollos\ABDSynths\_RESOURCES\` | Notas técnicas / Licencia |
| :---: | :--- | :--- | :--- |
| **1** | `gurdy_synth` / `GurdySoundEngine` | `ghoulbox-fm1-dungeon-synth-ghoulbox.zip!.../firmware/src/eng_gurdy.c` (135 lín.) | C simple (`< 300` lín.), drones/cuerda frotada; GPL-3.0-only |
| **2** | `cz101_synth` / `Cz101SoundEngine` | `casio\CZengine-master\engine.c`, `casio\casio_cz101_rom_disassembly-master\`, `casio\CZ\CZ.sysex.txt` (+ hermano `ABDCZ101`) | Phase Distortion + `188+` bancos `.syx` CZ; revisar licencia/patente |
| **3** | `fm6_synth` / `GhoulboxFm6SoundEngine` | `ghoulbox...zip!.../firmware/src/fm6_core.c`, `eng_fm6.c`, `fm4_convert.c` | FM 6-op / 32 algos (`msfa` Apache-2.0) + `1.152` patches DX7 en `FSVR` |
| **4** | `tb303_synth` / `Tb303SoundEngine` (**Integrado**) | `fm1-x0x-main.zip!.../firmware/src/dsp/bass303.c` → `ABDShared/Code/SynthEngines/Tb303/` | Portado a C++20 runtime-SR con `accent`/`slide`/RAT y `Tb303EnginePanel` |
| **5** | `obxd_synth` / `ObxdSoundEngine` | `OB-Xd-master.zip!.../Source/Engine/SynthEngine.h`, `ObxdVoice.h`, `Filter.h` + 24 `.fxb` | Analógico Oberheim; desacoplar `PluginProcessor.h` y revisar GPLv2/v3 |
| **6** | `fs1r_synth` / `Fs1rFormantFmSoundEngine` | `FSVR-main\src\fs1r\chips\ymp706.cpp`, `vop3_core.h`, `tables.h` + `1.885` `.syx` | 8-op FM + Formantes (`893` params en `parameterDescriptions_fs1r.json`); GPL-3 + datos Yamaha |
| **7** | `s950_synth` / `S950SoundEngine` | `Mz950-main\Plugin\Source\S950\Engine.h`, `Voice.h`, `ConformanceCheck.cpp` | Emulación sampler S900/S950 medida en HW; AGPLv3 |
| **8** | `ppg_wave_synth` / `PpgWavetableSoundEngine` | `wave-main.zip!.../Source/Dsp/PpgWaveRom.cpp` (0 refs JUCE), `WdvEnvelope.cpp` | Wavetables 8-bit; aislar de JUCE/AGPLv3 y ROM externa |
| **12** | `minimoog_synth` / `MinMgSoundEngine` (**Integrado**) | referencia externa `ca-72-main\crates\ca72\src\voice.rs` (GPL-3, **no portar**) | Reimplementación clean-room en C++20: 3 VCO `OscVcoMinMg`, ladder, 2 contornos, glide, ruedas; sin tablas ni presets copiados |
| **10** | `sc55_synth` / `Sc55SoundEngine` | `roland\sc55\Nuked-SC55-master.zip!.../src/pcm.cpp`, `mcu.cpp` | Emulación ciclo-exacto GM/GS (fase posterior, requiere ROMs externas) |

- [ ] **ROMs Roland pendientes de revisión (`_RESOURCES\roms\` — oráculos de escucha, clean-room):** apuntado para un tramo posterior:
  - `Roland GC-8 ROM V1\`
  - `Roland D-20 ROMS (w-o control)\`
  - `Roland D50 PCM ROMs\`
  - Ya revisada y decodificada: `Roland TR-626_Sound_Rom\` (zip + `.bin` original y `UnScrambled`, 256 KB c/u); el motor `tr_digital_synth` usa PCM derivado de ROM/dumps originales generado por `Scripts/generate_tr_drums_rom_samples.py`; la calibración DSP sigue `measured=false`.
  - Revision REA 2026-11-30: ZIP 405.131 B (sha256 229ca981..., entropia 7,9988) y dos binarios de 262.144 B (f93e8163..., 6ea662e7...; entropia 7,0893). PCM de 8 bits centrado en 0x80 y 30 zonas; el `UnScrambled` es permutacion de direcciones (histograma identico, L1=0). Ghidra 12.1.4 esta disponible, pero el adaptador Windows solo admite PE y raw-6502: no aplica descompilar un ROM de muestras.
  - Inventario de ROMs de batería 2026-11-30: DMX resuelto (`Stock DMX Sounds EPROM` + `Standard DMX Cymbals Sound EPROM`, µ-law G.711; 8 previews con correlación 1.000 y crash/ride reconstruidos de 4 segmentos con correlación >0.999); SP-12 desempaquetado (12-bit sin signo @27,5 kHz, interleave MS/LS 2:1, tablas de 19 bytes por instrumento al final de MS1..MS4) pero sin mapa offsets↔pads verificado; TR-727 sin ROM de samples local (sólo OS de 16 KiB, sin coincidencias contra los 15 WAV `Orig/`), por lo que sigue con dump WAV. Ninguno cambia `measured=false`.
  - [ ] **TR Digital — continuación (`tr_digital_synth`, 10 kits, 2026-11-30):** DX/DR-550MKII/DR-660 añadidos; quedan pendientes:
    - Smoke test visual en vivo en Standalone/VST3: cargar 10 presets, nombres, faceplates, pads, mute groups (DX/Boss).
    - SP-12: verificar mapa offsets↔pads de las 8 EPROM (`SP12LS/MS`) contra 32 WAV de referencia; pasar a ROM sólo con verificación.
    - [x] TR-505: correlación FFT verificada; pads 0/2/4/5/6/7/8/9 desde ROM (0.77–0.95; pad2 0.873, pad4 0.945); hats/crash/ride siguen con WAV por EG/VCA, documentado.
    - Sync `ABDNeuModMakr/vendor/@abdsynths/shared/Components/SynthEngines/TrDrums/` con los cambios de panel/covers/specs.
    - Más cajas desde `PENDING/` (una a una): candidatas ROM Linn LM-1/Linndrum/9000, Alesis HR16/SR16, Drumtraks, Simmons SDS5/7, Drumulator (caveat u-law no oficial); WAV TR-808/909, RX5, etc. Priorizar las que tengan ROM local y 16/16 pads GM.
- [ ] **Modelos IA Offline y Utilidades MIDI/UI (Pendiente de Estudio):**
  - `AIModels/` (`basic_pitch_model.onnx`, `DeepFilterNet3_onnx.tar.gz`, `htdemucs_f7e0c4bc.th`): validar arquitectura y licencias para análisis/extracción offline de presets en `ABDNeuModMakr` (nunca DSP RT).
  - Efectos adicionales identificados para futuras rondas: `vop3_fx_block` (clean-room `FSVR`), `fm106_chorus_reverb_fx` (`roland\juno\fm-106-main`), `d50_fx_reference` (`Di-111`), componentes SVG/CSS MIT de `ui_componants-main`, y generadores MIDI (`free-midi-chords`, `midi-arpeggiator`).
  - **Colección M-Wave FM-1 (`_RESOURCES\m-wave\` — pendiente de revisión/adaptación):**
    * `fm1-chord-main.zip` (6 MB): Motor de acordes, voicings, detección y rasgueo para Chord Mode.
    * `FM-1-RE-main.zip` (26 MB): Ingeniería inversa de firmware y arquitectura de síntesis FM-1.
    * `InfeKt-FM1-main.zip` (9 MB): Motor DSP tipo Virus / wavetable adaptado a FM-1.
    * `hortator-main.zip` (8.9 MB): Secuenciación modular, lógica polirrítmica y arpegios.
    * `FM1-Animatek-main.zip` (1.4 MB): Modulación gráfica, macros y animaciones de sonido.

---

### Unificación UI DRY (`UnitKit`, `UnitEngineShell` y `UnitFxShell`)

> Hoja de ruta operativa compartida en [`../ABDShared/Docs/status/MASTER_EXECUTION_PLAYBOOK_UNITKIT.md`](../ABDShared/Docs/status/MASTER_EXECUTION_PLAYBOOK_UNITKIT.md) y progreso transversal en [`../ABDShared/ROADMAP.md`](../ABDShared/ROADMAP.md) (`ADR-008`: `0` overrides en `ABDMCX0X` con skin `'ms2000'` y tallas `xs..lg`; estética hardware icónica preservada en standalone vía `registerUnitOverride`).

- [x] **`T0.0` (Base `ABDShared`):** Núcleo `UnitKit`, `core.css`, exports en `package.json`, `ADR-008` y actualización completa de `ABDShared/Docs/`.
- [x] **`T0.1` (Bloque 0 — Rescate):** Rescate desde `_Deprecados/ABDSharedAssets` (`CONTROLS_CATALOG_REFERENCE.md`, `ADR-009`, `demo/`, tests puros) y retirada de `ABDSharedAssets` del workspace.
- [x] **`T0.2` (Bloque 0 — Temas):** Ordenación de temas Dark/Light (`themes-light.css`, 11 pares completos, `themeCatalog.js`, `tokens.test.js` y `themeSystemContract.test.js`).
- [x] **`T0.3` (Bloque 0 — Skins):** Modularización de `Controls/skins/index.js` (4 módulos `< 200` líneas) y corrección de `var(--white)` / rutas PNG.
- [x] **`T0.4` (Bloque 0 — `UnitKit` extendido):** `unitKitExtendedControls.js` (faders verticales, `NumberBox`, `Switch`/`EffectLEDButton`), acciones/colapso en tarjetas, `showHeaderBar` y `spec.labelKey` vía `@abdsynths/i18n`.
- [x] **`T0.5` (Bloque 0 — Carcasa Standalone):** `StandaloneSynthShell` (`Components/UnitKit/unitStandaloneShell.js`) con tema Claro/Oscuro, `FitStage`, `Drawer`, limpieza `pagehide` y hook `viewMode: 'hardware' | 'unified'`. (`2026-11-28`)
- [x] **`T1.1`–`T1.14` (Bloque 1 — Completo):** Los 17 motores internos + `GenericEnginePanel` (`Mcs48` validado también en `ABDMCS48SE`) unificados sobre `UnitEngineShell` + `UnitKit` (`0` overrides, `'ms2000'`), CSS/helpers legacy eliminados y suites completas + builds en verde. (`2026-11-29`)
- [x] **`T2.1`–`T2.4` (Bloque 2 — Completo, 28 Faceplates FX):** Todos los faceplates FX unificados sobre `UnitFxShell` + `UnitKit` (`0` overrides, `'ms2000'`), carátulas consolidadas `<= 512px`, fix modal FX (`height: fit-content`) y `fx-faceplates.css` limpiado (`84L`, `0 #hex/rgb/rgba`). (`2026-11-29`)
- [x] **`T3.1`–`T3.6` (Bloque 3 — Completo, Standalone Flagships):** Unificación sobre `UnitKit` completada en `ABDNeural` (`T3.1`), `ABDMS2000` (`T3.2`), `ABDAxionikVS` (`T3.3`), `ABDCZ101` (`T3.4`), `ABDEep` + `AbyssMindEnginePanel` (`T3.5`) y `ABDJUNiO601` (`T3.6`) conservando identidades físicas, skins y contratos nativos (`2026-11-30`).
- [x] **`T4.0`–`T4.6` & `T5.1`–`T5.5` (Bloques 4–5 — Motores Asépticos `SynthCore`, `UnitKit v2`, `UniversalLcd`, `ModMatrix v2` y `ABDEep` unificado):** Detalle completo en [`../ABDShared/ROADMAP.md`](../ABDShared/ROADMAP.md). (`2026-12-01`)
- [x] **`T5.6` — Unificación y Paridad Completa de Motores y Performance en `ABDMCX0X` (cerrado `2026-12-02`):**
  - [x] **Oleadas 1–4 (`UnitKit v2` + `UniversalLcd`):** 13 motores migrados (`Tb303`, `MinMg`, `La50`/CM-32L, `Mcs48`, `StructuredRompler`/JV-880, `TrDrums` 808/909/Digital y 7 samplers `Akai`/`Emax`/`Eos`/`RolandS7xx`), herencia de tema Claro/Oscuro en `MpcPadModal` y `PerformanceDeck`. (`2026-12-01`)
  - [x] **`T5.6b` + Deuda SSOT `AbyssMind` + `Control Seq` / `PolyChord` + `z-index`:** `abyssMindExtraSpecs.js` (0 duplicación de literales/enums con `ABDEep`), `mountKitControlSequencer` (`unitKitControlSeq.js`) + pestaña `Control Seq` en `AbyssMindEnginePanel`, `McxPolyChordRouter.ts` + `ChordModal` (Chord Memory / PolyChord por parte) en `McxChordModal.ts`, contador global único `__abdFloatingZCounter` (`dialogDragCore.js` + `DiagnosticProbeI18n.js` + `GrooveShuffleModal`) y reorganización `2×2` + `Visor SysEx` / `MIDI Learn` en `McxToneDrawer`. (`2026-12-01`)
  - [x] **Continuación `T5.6` (`ABDMCX0X` — cerrado `2026-12-02`):**
    1. **FX internos de 4 slots + routing (`0..9`) por instancia en `AbyssMindSoundEngine` (`AbyssMindFxRack.h`)** + pestaña `FX Rack` / `FX Internos` (`abyssMindFxView.js`) en `AbyssMindEnginePanel`, retirando el secuestro de bahías `4..7` del `MultiBusFxRack` global al cargar presets.
    2. **DSP `abd::synth::ControlSequencer` conectado en `AbyssMindSoundEngine`** (alimentando `ABD::ModSource::kControlSequencer` y disparador `envTriggerMode == 4` por bloque/muestra) + decodificación de los 32 pasos en SysEx DeepMind (`raw[117..154]`), JSON (`unpackAbyssMindHexToFlatParams`) y estado C++.
    3. **Hidratación automática de presets hacia `Arp` y `Chord / PolyChord` por parte (`McxPresetPerfHydrator.ts`)** desde SysEx (`raw[155..164]`) y JSON al cargar/conmutar presets desde `McxPartEngineBridge`, con guarda opcional **`LOCK ARP/CHORD`** (`ps.lockPartPerf`, `#mcx-btn-lock-part-perf` en `McxToneTabMidiFx` / `McxToneDrawer`).
    4. **Revisión transversal de motores + suite completa compilada:** `PolyChord` (`McxPolyChordRouter` + `McxChordModal`) cubre a nivel de host todas las partes cromáticas de los 18 motores y `ControlSequencer` DSP nativo queda acotado a `abyssmind_synth`. Verificado en verde: `ABDShared` Vitest (`4/4` archivos, `16/16` tests), C++ Headless + `CTest` (`22/22` tests al 100%, incluidos `T9`–`T10` en `AbyssMindSoundEngineTests`), WASM (`mcx0x_dsp`), `audit_line_limits.py` (`0` errores), Vite `WebUI/dist`, `ABDMCX0X` Vitest (`36/36` archivos, `154/154` tests) y binarios nativos JUCE `Standalone` + `VST3` (`ABDMCX0X_All`).
- [x] **`T5.6c` (`ABDBankManager` en `ABDEep` — cerrado `2026-12-02`):** contrato dual [`behringer-deepmind12`](../ABDShared/Code/BankManager/Contracts/Models/behringer-dm12.ts) + `abd-abyssmind-pro` (`A..H` × 128 = `1024`, `buildBulkSysEx`, `systems: ['sysex', 'native']`), codec [`behringerDm12ProCodec.ts`](../ABDShared/Code/BankManager/Contracts/Models/behringerDm12ProCodec.ts) para transporte lossless de `patch.params` (`AbyssMind Pro`) y degradado 242 B SysEx, materialización en `ABDEep/WebUI/abdbank/` (`sync:abdbank`) y bridge bidireccional [`abdeep_bank_manager_bridge.js`](../ABDEep/WebUI/js/abdeep_bank_manager_bridge.js) (`preset.read/write/capture`, `bank.read/write`, `hardware.*`). (`146/146` archivos / `5214/5214` tests Vitest + `bundle` en `ABDEep`; `11/11` / `151/151` tests en `ABDBankManager`).
- [x] **`T5.7` (Auditoría de cierre Bloque 5 — cerrado `2026-12-02`):** límites `< 200L` (`unitKitControls.js` 190L y `Scripts/audit_line_limits.py` con `0` errores), `0 #hex`/`rgb`/`rgba` numéricos en todo el CSS unificado del Bloque 5/6 y `multi-bus-fx-rack/*.css`, paridad Claro/Oscuro en las 11 familias de temas (22 CSS) y gate E2E [`bloque5SuiteAudit.test.js`](../ABDShared/tests/bloque5SuiteAudit.test.js) (`AbyssMindEnginePanel` 5 tabs + 4 slots FX, 4 variantes `UniversalLcd` y `WebFrame v2`). En verde: `ABDShared` (`119/119` archivos, `1088` pasados / `1` skipped en `Scope/icons.test.js`), `ABDMCX0X` (`36/36`, `154/154` + `vite build`) y `ABDEep` (`146/146`, `5214/5214` + `npm run bundle`). **Bloque 5 cerrado al 100 %.**

---

### Bloque 6 — Unificación Integral de Modales, Herramientas y Lenguaje Visual (`WebFrame v2` + `UnitKit`, 2026)

> **Objetivo:** Eliminar la fragmentación visual y de interacción entre las **28 superficies flotantes** de `ABDMCX0X` y `ABDShared` (herramientas, editores de sintetizador, efectos, modales transaccionales, drawers y popovers), convergiendo sobre **un único marco de ventana (`WebFrame v2` / `createModalDialog`)**, **un único kit interior (`UnitKit`)** y las prácticas nativas de plataforma web de 2026.

#### 1. Diagnóstico de la Auditoría (`2026-12-01`)

1. **Dos generaciones de contenedores conviviendo:**
   - **11 modales ya en `WebFrame` (`createModalDialog`):** `McxSynthModal` (17 motores sobre `UnitEngineShell`), `McxInstrumentRouteModal`, `McxChordModal`, `McxSysExInspectorModal`, `McxSoundBankModal`, `McxSettingsModal`, `McxSavePresetModal`, `McxRenameBankModal`, `McxMegamixModal`, `McxGlobalDrawer`, `McxExportModal` (+ `BankManagerModal` en `ABDShared`).
   - **13 diálogos con `<dialog>` artesanal propio (cabeceras, botones `X`/`✕`, pestañas y CSS distintos):** `McxToneDrawer` (*Ajustes de Parte*), `McxMidiLearnWiring` (construye `<dialog>` manual y recorta `.drawer-header`), `GrooveArpeggiatorModal`, `MpcPadModal`, `PianoRollModal`, `GrooveShuffleModal`, `GlobalLfoModal`, `MultiBusFxRackModal`, `FxFaceplateModal` (recrea el DOM en cada `open()`), `MidiFaceplateModal`, `PerformanceDeck` + `PerformanceParamPicker`, `DiagnosticProbeModal`, `AboutDialog` (focus-trap manual en vez de `showModal()`), `compactStereoVu`, y los modos flotantes no embebidos de `ChordModal` / `ControlSequencerModal`.
   - **4 drawers/popovers contextuales:** `McxBankDrawer`, `McxSongDrawer`, `McxMixerPopovers` (`popover`), `FxPickerModal` / `coverPopup`.
2. **Defectos técnicos transversales detectados en `WebFrame` y modales actuales:**
   - **`aria-modal="true"` forzado en ventanas *modeless*:** `ModalDialog.js` marca `aria-modal="true"` y `role="dialog"` incluso al abrir con `.show()` (`options.modal !== true`), contradiciendo el uso real de groovebox (tocar teclado/mezclador/transporte con ventanas abiertas).
   - **Cierre simultáneo con `Escape`:** cada diálogo registra su propio `window.addEventListener('keydown', Escape)` sin arbitraje por pila `z-index`, cerrando varias ventanas flotantes a la vez en lugar de cerrar únicamente la ventana superior activa.
   - **6 estilos distintos de pestañas y botones:** `.abd-kit-tab`, `.mcx-drawer-tab`, `.abd-chord-tab`, `.mcx-rack-picker-tab-btn`, parejas `btn-accent`/`btn-outline` (p. ej. en `McxChordModal`) y `.mcx-midifx-action-btn`.
   - **Redundancias y mezcla de idiomas ES/EN en `McxToneDrawer` (*Ajustes de Parte*):** `TR` (`followTranspose`) duplicado en ambas pestañas; badge `ROM · EDITOR DSP` erróneo cuando la pista usa un motor VA (`TB-303`, `Minimoog`, `AbyssMind`); `CH 01` repetido en cabecera y tarjeta; `1 bar · 0 notes` hardcodeado en inglés en `McxToneDrawerSync.ts`.

#### 2. Mejores Prácticas 2026 Adoptadas (Estándar Plataforma Web + UX Audio)

1. **Taxonomía estricta de 3 primitivas nativas (nunca mezclar):**
   - **Tipo 1 — Modal Transaccional Bloqueante (`mode: 'modal'`):** solo para guardar/renombrar/exportar/ajustes críticos/confirmaciones. Se abre **siempre** con `dialog.showModal()` (top-layer nativo, fondo `inert`, retorno automático de foco al botón invocador sin `OverlayFocus` manual), sin `role="dialog"` ni `aria-modal` redundantes, con `autofocus` explícito en el campo primario o acción segura, `<form method="dialog">` (reseteando `dialog.returnValue = ''` al cerrar), `closedby="any"` o `"closerequest"` (con fallback por caja `getBoundingClientRect()` en `pointerdown` + `pointerup` donde `closedBy` no exista) y contención de scroll (`dialog:modal { overscroll-behavior: contain }` + `dialog::backdrop { overflow: hidden; overscroll-behavior: contain }`).
   - **Tipo 2 — Ventana Flotante de Estación de Trabajo (`mode: 'modeless'`, por defecto en `ABDMCX0X`):** editores DSP, Ajustes de Parte, Piano Roll, Arpegiador, Pads, Acordes, Groove, Rack FX, LFOs, Performance, MIDI Learn, SysEx. Se abre con `dialog.show()` (**sin** `aria-modal`), permite seguir tocando y mezclando en paralelo, arrastre restringido al viewport (nunca ocultar la cabecera ni tapar foco según WCAG 2.4.11), pila global única `__abdFloatingZCounter`, y **gestor único de `Escape` LIFO** (cierra solo la ventana `modeless` de mayor `z-index` cuando ningún `<select>` o `[popover]:popover-open` interno esté abierto).
   - **Tipo 3 — Menús, Selectores y Previews (`popover="auto"`):** `FxPicker`, `PerformanceParamPicker`, `McxMixerPopovers` y `CoverPopup` sobre Popover API nativa en top-layer con light-dismiss automático.
2. **Pestañas accesibles y sin saltos de layout (`UnitKit Tabs`):**
   - Una sola fila (`flex-wrap: nowrap`, `overflow-x: auto` con `scrollIntoView({ block: 'nearest', inline: 'nearest' })`), estilada desde `[role="tab"][aria-selected="true"]` con indicador geométrico `::after` (`border-block-end: 2px solid var(--color-accent)`, WCAG 1.4.1, sin cambiar `font-weight`/`padding`), `focusgroup="tablist nomemory"` + `focusgroupstart` en la activa, y `padding`/`border`/`background` siempre en el contenedor hijo `.abd-kit-pane-body` (nunca en `[role="tabpanel"][hidden="until-found"]`).
3. **Transiciones discretas de entrada/salida respetando movimiento reducido:**
   - Entrada suave (`120ms`, `opacity` + `scale(0.98 -> 1)`) con `@starting-style` y `transition-behavior: allow-discrete` en declaración separada (nunca dentro del shorthand `transition`), restringiendo `transform` a `@media (prefers-reduced-motion: no-preference)` y dejando fade corto (`80ms`) en `prefers-reduced-motion: reduce`.

#### 3. Lenguaje Visual Común Obligatorio (`Anatomía de 4 Zonas`)

Todas las ventanas flotantes de `ABDMCX0X` y `ABDShared` compartirán exactamente la misma estructura y escala:

- **Tallas canónicas (`size`):**
  - `sm` (`min(420px, 94vw)`): Guardar Preset, Renombrar Banco, About, Sonda 440 Hz, Groove & Shuffle.
  - `md` (`min(660px, 95vw)`): Arpegiador, Pads MPC 4×4, Acordes / PolyChord, LFOs Globales, Asignación/Ruteo de Pista, Exportar, Ajustes Globales, Sesión Global.
  - `lg` (`min(880px, 96vw)`): Ajustes de Parte (`McxToneDrawer`), Matriz MIDI Learn, Visor SysEx, Faceplates FX/MIDI 19'', Megamix.
  - `xl` (`min(1100px, 96vw)`): Editor de Sintetizador (`McxSynthModal`), Piano Roll, Rack Multibus FX, Performance Deck, Bank Manager.
- **Zona 1 — Cabecera única (`.abd-modal-head`, `36px`):** `[BADGE]` monoespaciado + `<h2 class="abd-modal-title">` en mayúsculas + `.abd-modal-sub` contextual a la izquierda; máximo 1–2 acciones contextuales `.abd-kit-btn` + botón cerrar cuadrado **`26×26px` con `MODAL_ICON_CLOSE`** a la derecha (prohibido texto `'X'`/`'✕'`).
- **Zona 2 — Barra secundaria opcional (`.abd-modal-subbar`, `34px`):** exclusivamente `.abd-kit-tablist` a la izquierda + slot auxiliar a la derecha (`UniversalLcd` strip, `ON/OFF` maestro o selector de preset).
- **Zona 3 — Cuerpo (`UnitKit`, `.abd-modal-body`):** `padding: var(--space-3)`, `gap: var(--space-3)`, tarjetas `.abd-kit-card` (`head` `26px` con título + badge técnico), controles `UnitKit`, grids uniformes CSS Grid (`2×2` / `4×4`, nunca `flex-wrap` irregular) y botones unificados `.abd-kit-btn` (`30px`).
- **Zona 4 — Pie transaccional opcional (`.abd-modal-foot`):** solo en modales `mode: 'modal'` (`Cancelar` + acción primaria con `<form method="dialog">`); las ventanas `modeless` aplican cambios en tiempo real sin barra inferior de Aceptar/Cancelar.
- **Política de idioma:** 100 % localizado al idioma activo (`es` / `en`), manteniendo únicamente tecnicismos universales de audio (`Pitch`, `Swing`, `Pan`, `Drive`, `SysEx`, `MIDI Learn`, `BPM`, `dB`, `Hz`).

#### 4. Plan de Ejecución por Oleadas (`T6.0` .. `T6.5`)

- [x] **`T6.0` — Evolución del núcleo `WebFrame v2` (`ModalDialog.js` + `modal-dialog.css` + Pila LIFO `Escape` + Estándar en `WEB_FRONTEND_FRAMEWORK.md`):** (`2026-12-01`)
  - Añadidos `mode: 'modal' | 'modeless'`, tallas `size: 'sm' | 'md' | 'lg' | 'xl'`, slots canónicos `subbar` y `footer`, doble clic en cabecera para re-centrar y *clamp* al viewport en `dialogDragCore.js`.
  - Retirados `role="dialog"` / `aria-modal="true"` forzados en modo `modeless`; activados `showModal()` + `closedby` + `attachLightDismissFallback` + `overscroll-behavior: contain` en `mode: 'modal'`.
  - Coordinador global `Escape` LIFO único sobre `__abdFloatingZCounter` (`registerFloatingDialog`), animación `@starting-style` + `prefers-reduced-motion`, `.abd-kit-btn` y documentación normativa en [`../ABDShared/Docs/ui-ux/WEB_FRONTEND_FRAMEWORK.md`](../ABDShared/Docs/ui-ux/WEB_FRONTEND_FRAMEWORK.md).
- [x] **`T6.1` — Unificación y depuración funcional de `Ajustes de Parte` (`McxToneDrawer`) y `McxChordModal`:** (`2026-12-01`)
  - Migrado `McxToneDrawer.ts` a `createModalDialog({ size: 'lg', mode: 'modeless' })` (`WebFrame v2`) con pestañas canónicas `.abd-kit-tablist` en `.abd-modal-subbar` y botones `.abd-kit-btn` (`McxToneDrawerSync.ts`, `McxToneTabMix.ts`, `McxToneTabMidiFx.ts`).
  - Eliminado el toggle `TR` duplicado de `SALIDA & CANAL` (manteniendo un único control en `MIDI / MACRO`), retirado el `CH 01` duplicado de `#mcx-drawer-route-pill` y localizado dinámicamente el resumen `1 compás · 0 notas · Swing ...%` en `es`/`en` (`TB-303 Acid Bass` correspondía al preset 0 del `structured_rompler`, mientras `tb303_synth` ya mapea a `303`).
  - Migrado `McxChordModal.ts` a `WebFrame v2` (`size: 'md'`, `mode: 'modeless'`, pestañas `.abd-kit-tablist` en `subbar`, botones `.abd-kit-btn` en `footer` oculto al pasar a `PolyChord`, y ocultación de la doble cabecera embebida de `ChordModal`).
- [x] **`T6.2` — Migración de las 4 herramientas de pista en `ABDShared` (`Arp`, `Pads`, `Groove`, `PianoRoll`):** (`2026-12-01`)
  - Migradas `GrooveShuffleModal.js` (`sm`), `MpcPadModal.js` (`md`), `GrooveArpeggiatorModal.js` (`md`) y `PianoRollModal.js` (`xl`) sobre `createModalDialog` (`WebFrame v2`, `mode: 'modeless'`, LIFO `Escape`, botones `.abd-kit-btn` y controles en `subbar`).
  - Eliminadas las cabeceras/botones `X` artesanales y reglas duplicadas de `<dialog>` en `groove-shuffle.css`, `mpc-pad-modal.css`, `groove-arpeggiator-modal.css` y `piano-roll.css` (retirando además el `rgba(...)` de sombra fija en `piano-roll.css`).
- [x] **`T6.3` — Migración de herramientas Master y Diagnóstico (`Rack FX`, `Faceplates`, `Global LFO`, `Performance`, `MIDI Learn`, `Probe`, `Stereo VU`):** (`2026-12-01`)
  - Migrados `MultiBusFxRackModal.js` (`xl`), `GlobalLfoModal.js` (`md`), `FxFaceplateModal.js` (`lg`), `MidiFaceplateModal.js` (`lg`), `McxMidiLearnWiring.ts` (`lg`), `CompactStereoVu` (`sm`) y `DiagnosticProbeModal.js` (`sm`) a `createModalDialog` (`WebFrame v2`) con coordinador `Escape` LIFO, botones `.abd-kit-btn`, barra `subbar` unificada y cero `rgba(...)` hardcodeados.
  - Migrado el ciclo `modeless` de `PerformanceDeck` sobre `WebFrame/dialogDragCore` (`registerFloatingDialog` LIFO + drag viewport clamp) y convertido `PerformanceParamPicker` junto a `FxPickerModal` al patrón `popover="auto"` con fallback seguro.
- [x] **`T6.4` — Normalización de Modales Transaccionales (`mode: 'modal'`) y Modales Embebibles Duales (2026-12-01):**
  - Pasar `McxSavePresetModal`, `McxRenameBankModal`, `McxExportModal`, `McxSettingsModal`, `McxSoundBankModal` y `AboutDialog` a `mode: 'modal'` real (`showModal()`, `autofocus`, `<form method="dialog">`, pie `.abd-modal-foot`), retirando el focus-trap manual de `AboutDialog`.
  - Asegurar que `ChordModal` y `ControlSequencerModal` usen `WebFrame v2` cuando se abren como diálogo independiente (`ABDEep`) y rendericen sin cabecera duplicada cuando van embebidos en una pestaña (`UnitEngineShell` / `McxChordModal`).
- [x] **`T6.5` — Limpieza de CSS muerto, Auditoría de Idioma ES/EN, Docs de Shells y Verificación Integral de Modales (`2026-12-01`):**
  - Eliminar reglas duplicadas de `<dialog>` en `mcx-*.css` y `ABDShared/Assets/styles/components/*.css`, verificar `< 200` líneas por módulo, `0` `#hex`/`rgb`/`rgba` literales, contraste Claro/Oscuro en las 11 familias de temas, alinear los 6 documentos de Shells de `ABDShared` (`UNIT_UI_KIT_AND_SHELL_GUIDE.md`, `DESIGN_SYSTEM_GUIDE.md`, `FX_FACEPLATES_AND_MODAL_INTEGRATION.md`, `INTEGRATION_GUIDE.md`, `SYNTH_SUITE_KIT_AND_DUAL_HOST_STANDARD.md`, `MASTER_EXECUTION_PLAYBOOK_UNITKIT.md`) con el estándar `WebFrame v2`, y suites Vitest + builds Vite en verde en `ABDShared`, `ABDMCX0X` y `ABDEep`.
