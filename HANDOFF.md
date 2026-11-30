# HANDOFF — ABDMCX0X

> **Última actualización:** 2026-11-27 · **Estado actual:** **Migración total al 100% de modales en ABDMCX0X a `createModalDialog` (`WebFrame`) incluyendo `McxGlobalDrawer` y `GrooveShuffleModal`, Unificación canónica de cabeceras (`[Badge 9px Mono] [Título 12px Sans Bold Uppercase] [Subtítulo 9.5px Mono] [X 26×26px]`), Panel Hardware Fiel de Minimoog Model D (5 columnas + tira extendida + 6 rangos `LO..2'` + switches Mixer/Glide/Decay), Multi-Out DAW `16×2` verificado con `pluginval` (Nivel 5, exit `0`) y Familia Akai (S950/S3000/S5000/Z4/Z8/MPC4000) completada.** Vitest: **141/141 en ABDMCX0X (28 suites)** y **ABDShared** en verde (`minMgEnginePanel.test.js` 2/2, `akaiZ48EnginePanel.test.js` 6/6, `grooveShuffleModal.test.js` 4/4).

---

## 0. Estado Actualizado (2026-11-27)

- **Migración Total al 100% de Modales Locales a `createModalDialog` (`WebFrame` en `ABDShared`):**
  - **`McxMegamixModal.ts` (< 90 lín.):** Migrado a `createModalDialog`, con `qbars` y `bpm-lock` en `actionsWrap`, renderizado de tarjetas en `body`.
  - **`McxChordModal.ts` (< 175 lín.):** Migrado a `createModalDialog`, integrando los 16 pads, selectores de escala/voicing/strum y botones de acción en `body`.
  - **`McxSysExInspectorModal.ts` (< 150 lín.):** Migrado a `createModalDialog`, montando `Identity Req` y `Send Edited` en `actionsWrap`.
  - **`McxSynthModal.ts` (< 160 lín.):** Migrado a `createModalDialog`, integrando `[Cambiar Instrumento]` en `actionsWrap` y `EnginePanelHost` en `body`.
  - **`McxInstrumentRouteModal.ts` (< 190 lín.):** Migrado a `createModalDialog`, con píldora de pista en cabecera y pestañas de ruteo/presets.
  - **`McxSoundBankModal.ts` (< 140 lín.):** Migrado a `createModalDialog`, con lista de bancos y buscador.
  - **`McxSavePresetModal.ts` (< 110 lín.):** Migrado a `createModalDialog`, con formulario de guardado y badges.
  - **`McxRenameBankModal.ts` (< 115 lín.):** Migrado a `createModalDialog`, con chips rápidos, soporte `closedby="any"` y persistencia reactiva.
  - **`McxExportModal.ts` (< 160 lín.):** Migrado a `createModalDialog`, con SMF Type 1, drag-to-DAW y bounce offline WAV.
  - **`McxSettingsModal.ts` (< 175 lín.) y `McxSettingsModalView.ts`:** Migrados a `createModalDialog`, eliminando cabecera duplicada y normalizando título/badge.
- **Estandarización Universal de Tipografías y Cabeceras en toda la Suite:**
  - Homogeneizadas todas las modales en `WebUI/src/styles/mcx-base.css`, `mcx-bottom-drawers.css` y `ABDShared/Assets/styles/components/`:
    * Títulos: `font-family: var(--font-sans); font-size: 12px; font-weight: 800; letter-spacing: 0.05em; text-transform: uppercase;`.
    * Badges: `font-family: var(--font-mono); font-size: 9px; font-weight: 900; letter-spacing: 0.05em; text-transform: uppercase;`.
    * Subtítulos: `font-family: var(--font-mono); font-size: 9.5px; font-weight: 600; color: var(--color-text-dim);`.
    * Botón de cierre: universal de 26×26px con SVG 14×14 en viewBox 24×24 y hover acento.
  - Ajustados `global-lfo-modal/shell.css`, `multi-bus-fx-rack/shell-lcd.css`, `mpc-pad-modal.css` y `mcx-bottom-drawers.css`.
- **Saneamiento Definitivo de MIDI Learn:**
  - Eliminada la segunda cabecera interna redundante en `McxMidiLearnWiring.ts` (`.drawer-header.remove()`).
  - Listener directo de cierre en el botón $[X]$ de la cabecera principal (`closeDrawer()`), asegurando cierre inmediato tanto por botón como por Escape nativo.
  - Traducción al español (i18n): `ÚLTIMA ENTRADA MIDI:`, `Aprender Movimiento`, `+ Fila Manual`, `Sin Asignaciones MIDI Learn Activas`, etc.
- **Arquitectura de Envíos (Sends A..D) y Rack de Efectos 19'' Coherente:**
  - Mapeo inicial 1:1 `sendTargets = [0, 1, 2, 3]` en `McxRackColumn.ts`, `McxToneDrawerFxPicker.ts` y `main.ts`.
  - Tarjetas de envío interactivas: al hacer clic en cualquiera de las 4 tarjetas `[data-send-target]` se abre el popover selector para rutear a cualquier bahía activa (`B1..B8`) o `DESCONECTAR (OFF)`. Si no hay efecto cargado, muestra `+ B{slot}: ELEGIR FX` para permitir carga directa.
  - Insignias visuales `ENV A..D` en los módulos ocupados del Armario Rack 19''.
- **Corrección en Formateo Bipolar Akai Z4/Z8 Sampler:**
  - En `AkaiZ48EnginePanel.js`, implementación de redondeo simétrico (`rSym`) en `fmt()`, resolviendo la discrepancia de `Math.round(-49.5)` de JavaScript y dejando el test `akaiZ48EnginePanel.test.js` en verde (5/5).
- **Pruebas y Verificación Automatizada:**
  - **ABDMCX0X:** 141/141 tests pasando (28 suites de Vitest).
  - **ABDShared:** 838/839 tests pasando (80 suites de Vitest, 1 skipped intencional).
- **Pendientes activos priorizados (ver `ROADMAP.md`):**
  1. **Migración `WebFrame` en otros sintetizadores de la suite:** Extender `createModalDialog` hacia los proyectos independientes (`ABDMS2000`, `ABDEep`, `ABDJX3P`).
  2. **Ingesta REX2 (`.rx2`) en `ABDNeuModMakr`:** Integrar la decodificación de slices hacia keygroups de `.abdbank`.
  3. **Calibración física en `ABDAudioLab` (no bloqueante):** Capturar respuestas al impulso de unidades hardware físicas para curvas de efectos (`kMeasuredHardware = false`).

---

## 1. Estado Actual de Verificaciones y Componentes (Snapshot 2026-11-20)
- **Novedades de esta Sesión (Armario Rack FX 19'', Ducking Dual y Hoja de Ruta 64 Pistas):**
  - **Limpieza y Reorganización de Cabecera (Navbar) y Barra LCD Superior:**
    * En [`McxNavbar.ts`](WebUI/src/ui/McxNavbar.ts) (173 lín.), se retiraron el selector de temas (`#nav-theme-select`), el botón de claro/oscuro (`#btn-scheme`), el selector de idiomas (`#btn-locale`), el botón de pánico (`#btn-panic`) y el botón de ajustes (`#btn-settings`) de la barra de navegación; todas estas funciones permanecen intactas y accesibles canónicamente a través del menú *Edición* (`Ajustes Globales...` con `Ctrl+,`, `Esc`, etc.).
    * El título `ABDMCX0X` se desplazó a la derecha (`brandPosition: 'right'`) en [`mcx-base.css`](WebUI/src/styles/mcx-base.css) (129 lín.), quedando a la derecha junto al botón de estado de audio (`[Audio Activo]`).
    * En [`index.html`](WebUI/index.html) (126 lín.) y [`McxAppState.ts`](WebUI/src/app/McxAppState.ts) (183 lín.), se eliminó el bloque `.mcx-voice-meter` (32 LEDs y texto duplicado), ya que el LCD superior refleja en tiempo real las voces activas (`0/64 VOCES`).
    * Se reorganizó la barra superior: a la izquierda se ubican los controles de Escenas y Modo Canción (`#mcx-scene-bar-host`), en el centro la pantalla LCD informativa (`.mcx-lcd`) y a la derecha el osciloscopio de señal (`.mcx-scope-wrap`).
  - **Dock de Transporte Horizontal bajo Rack FX y Master:**
    * En [`index.html`](WebUI/index.html) y [`mcx-workspace.css`](WebUI/src/styles/mcx-workspace.css) (104 lín.), el chasis modular del rack y la consola master se acortaron verticalmente situándose en la fila superior `.mcx-right-top-row`.
    * La barra de transporte (`CompactTransportBar`) se extrajo de `McxMasterPanel` y se ubicó en un dock horizontal inferior dedicado (`.mcx-transport-dock#mcx-transport-mount`) ocupando todo el ancho combinado (~356 px).
    * En [`compact-transport-bar.css`](../ABDShared/Assets/styles/components/compact-transport-bar.css) (131 lín.), la variante horizontal se rediseñó con CSS Grid: a la izquierda se apilan verticalmente el display de BPM (con botones ±1 y tap-tempo) y los selectores de Loop y Metrónomo; a la derecha se amplían prominentemente los botones principales (`Play`, `Stop`, `Record`) a 42 px de alto, 50 px mín. de ancho e iconos SVG de 16 px.
    * Eliminado el botón redundante `FX RACK` en [`McxMasterPanel.ts`](WebUI/src/ui/McxMasterPanel.ts) (184 lín.).
  - **Ergonomía de Consola de Mezcla (Solo y Mute al Pie del Fader):**
    * En [`McxMixerConsole.ts`](WebUI/src/ui/McxMixerConsole.ts) (186 lín.), la fila `.mcx-strip-ms-row` (`[S] Solo` y `[M] Mute`) ha sido reubicada inmediatamente debajo del fader vertical y vúmetro (`.mcx-strip-fader-section`), facilitando el acceso rápido táctil en la base del canal.
  - **Ducking Dual-Mode (Audio Envelope Follower + Disparo MIDI Rítmico):**
    * *Envolvente por Audio (`McxEngine.cpp` 289 lín.):* Seguidor de pico que rastrea en el bucle de renderizado la energía acústica real de la pista de batería/bombo (`pIdx == 9 || isDrumKit`) con decaimiento exponencial según `sampleRate`.
    * *Disparo por Nota MIDI (`McxEngineControl.cpp` 223 lín.):* Detección de notas de bombo 35 y 36 que activan `kickDuckEnvelope_`.
    * *Compuerta Combinada RT-Safe:* `fxCtrl.gates[0] = manualDuckGate_ || (midiDuckEnabled_ && kickDuckEnvelope_ > 0.05f) || (audioDuckEnabled_ && audioDuckEnvelope_ > 0.08f)`.
    * *Control y Reseteo Limpio:* Métodos `setAudioDuckEnabled`, `isAudioDuckEnabled`, `setMidiDuckEnabled`, `isMidiDuckEnabled` en `McxEngine.h` (254 lín.) y purga a `0.0f` en `allNotesOff()` (`McxEngineAllocation.cpp` 151 lín.).
    * *Test Automatizado:* Verificado en `Tests/McxPhase10RackChassisTests.cpp` (254 lín., caso `T9`).
  - **Armario Rack FX Modular 19'' & Patchbay de 4 Envíos (`Source/DSP/FX/`):**
    * *Chasis DSP Heap-Allocated (`McxRackChassis.h/.cpp`):* 8 bahías con `std::unique_ptr<std::array<SlotDsp, kMaxSlots>>` eliminando cualquier riesgo de stack overflow, auto-sleep dinámico por debajo de -80 dBFS (0% CPU), vúmetros duales IN/OUT con clip-hold y serialización/deserialización JSON (`p1`, `p2`, `chain`, `customName`).
    * *Patchbay y Encadenamiento en Serie (`McxOutputAndFx.h/.cpp`):* Ruteo de 4 envíos auxiliares hacia bahías activas de rack y encadenamiento en serie entre ranuras (`chainTarget`), preservando envío a master sum.
    * *Nombres de Bahía Personalizados Bidireccionales:* Exportación en WASM (`_setRackSlotName`), integración en `mcx0xWorklet.js`, `McxHostBridge.ts`, `McxRackSlotBridge.ts` y edición directa en cabecera de `FxFaceplateModal.js` (`.abd-fx-modal-name-input`) con persistencia en `localStorage`.
    * *Filtro Inteligente en Modales:* La modal de conexiones y el *Tone Drawer* (`McxToneTabMix.ts`) filtran sus selectores mostrando solo bahías con efectos cargados identificadas por su nombre personalizado.
    * *Tests C++:* 11/11 suites pasando al 100% en CTest (`Tests/McxPhase10RackChassisTests.cpp`).
  - **Apertura de Fase 13: 64 Pistas (Bancos A..D de 16 Pistas) y Modo Canción / Performance:**
    * Especificación arquitectónica documentada en `ROADMAP.md`: organización en 4 bancos de 16 pistas con conmutador en consola y tira de pasos, máscara de mute de 64 bits (`std::uint64_t`), secuenciador de 64 partes con doble búfer lock-free y orquestación por compás en `McxSongAndScenes`.
- **Novedades Anteriores (Input Quantize, Sincronía de Bahías y Pestaña MIDI FX):**
  - **Cuantización de Entrada en Pads MPC (`MpcPadModal.js` 179 lín., `mpc-pad-modal.css` 154 lín., `MpcPadModal.d.ts` 35 lín.):** Selector integrado `REC Q: [ OFF | 1/8 | 1/16 | 1/32 ]` en la cabecera del diálogo modeless. Latencia cero (0 ms) para audición en vivo mediante disparo inmediato de `bridge.noteOn()`. Al grabar en la pianola, se conecta en `McxMidiModalsFactory.ts` (78 lín.) con `pianoRollModal.recordNoteOn(note, vel, quantize)` para alinear ticks a la rejilla configurada.
  - **Sincronía Determinista de Bahías en Armario Rack FX (`McxRackColumn.ts` 180 lín., `multiBusFxViews.js` 186 lín., `multiBusFxRackModal.js` 197 lín.):** Resuelto el desajuste al mover ranuras con ▲/▼ mediante `syncSlotIndices()` (actualización de `.slot = i` en memoria y localStorage) y generación de opciones con `rackSlots.indexOf(b)`. Título (`ENVÍO A..D: EFECTO`), badge (`B1..B8`), `<select>` y botón `[ Editar Carátula B# ]` alineados sin cruces. Icono `✕` de cierre sustituido por SVG monocromático.
  - **Reorganización de la Cadena de Pista MIDI FX (`McxToneTabMidiFx.ts` 75 lín.):** Estructurado en 4 etapas: (1) Fuentes & Secuencia (Piano Roll, Pads MPC 4x4, Groove/Swing con resumen de notas), (2) Inserción 1: Arpegiador Groove (toggle + modal dedicada), (3) Inserción 2: Escala & Transposición (seguimiento global en vivo), y (4) Macros de Pista (offsets no destructivos con reset a 0%).
- **Novedades Anteriores (Purga de Emojis por SVG, Asignación vs. Edición y Carátulas):**
  - **Purga de Emojis y Monocromatismo (`ABDShared/Assets/Icons/`):** Sustituidos al 100% todos los emojis del sistema (`🎹`, `📂`, `💾`, `🔔`, `🔁`, `🔴`, etc.) por SVG monocromáticos con `currentColor` (`piano.svg`, `play.svg`, `stop.svg`, `record.svg`, `folder.svg`, `database.svg`, `edit.svg`, `close.svg`) en `McxInstrumentRouteModalView.ts` (127 lín.), `McxSynthModal.ts` (160 lín.), `structuredRomplerPanel.js` (197 lín.), `McxSavePresetModal.ts` (120 lín.), `McxMasterPanel.ts` (189 lín.) y `compactTransportBar.js` (196 lín.).
  - **Separación de Responsabilidades Pista vs. Modal de Edición:** Eliminado el combobox `<select>` genérico de la cabecera de `McxSynthModal.ts` (160 lín.) y la carátula duplicada. La ventana de edición pasa a mostrar un título limpio `[P01] ABD Structured Rompler` y un botón contextual `[ Cambiar Instrumento ]` hacia el diálogo de pista.
- **Novedades Anteriores (Armario Rack FX Modular, Carátulas y Ruteo de Inserción):**
  - **Fase 4: Carátulas Canónicas y FxFaceplateModal en `ABDShared` (`Components/FxFaceplates/`):**
    * Contrato canónico `ABDShared/Contracts/fxFaceplateBridge.ts` (130 lín.) con `FxDescriptor`, `FxParamSpec`, `FxFaceplateBridge`, `FxFaceplateInstance` y `createMemoryFxBridge`. Exportado en `Contracts/index.js` y `index.d.ts`.
    * Registro universal `ABDShared/Components/FxFaceplates/fxFaceplateRegistry.js` (119 lín.) con metadatos de fábrica y fábrica polimórfica.
    * 5 Carátulas dedicadas en `faceplates/`: `Re201Faceplate.js` (139 lín., 12 modos, animación SVG cinta), `ZitaReverbFaceplate.js` (108 lín., curva reverb), `BbdChorusFaceplate.js` (113 lín., modos I, II, I+II), `StereoDelayFaceplate.js` (113 lín., BPM sync, ping-pong) y `SaturationFaceplate.js` (113 lín., 4 curvas armónicas), más `GenericFxFaceplate.js` (90 lín.) para cualquier algoritmo adicional.
    * Contenedor modal universal `FxFaceplateModal.js` (151 lín.) con bypass (0% CPU), presets, ducking, slider dry/wet y footer con telemetría DSP.
    * Estilos 100% tokenizados `fx-faceplates.css` (118 lín., 0 colores hardcodeados) en `Components/FxFaceplates/styles/` y `Assets/styles/components/`, importados en `Assets/styles/index.css` y exportados en `ABDShared/package.json`.
    * Suite Vitest `ABDShared/tests/fxFaceplates.test.js` (129 lín.).
  - **Fase 5: Inserciones de Canal Directas por Pista de Audio (`routeMode !== 1`):**
    * En `McxPartState.h`: añadido `int insertSlot { -1 }; // -1 = None, 0..7 = Slot 1..8`.
    * En `McxEngine.h` y `McxEngineControl.cpp`: métodos `setPartInsertSlot(partIdx, slotIdx)` y `getPartInsertSlot(partIdx)`.
    * En `McxEngine.cpp`: procesamiento directo `outputAndFx_.getChassis().processSlot(p.insertSlot, ...)` antes del channel strip fader solo para pistas de audio (`p.routeMode != ExternalMidi`).
    * En `WasmBridge.h`, `WasmRackBridge.cpp` y `wasm/CMakeLists.txt`: exportados `_setPartInsertSlot` y `_getPartInsertSlot`.
    * En `mcx0xWorklet.js` (198 lín., idéntico byte a byte en `WebUI/public/wasm/`): manejadores de mensajes `SET_RACK_*` y `SET_PART_INSERT`.
    * En `WebUI/src/bridge/McxHostBridge.ts` (195 lín.): métodos `setRackSlot*` y `setPartInsertSlot`.
    * En `WebUI/src/bridge/McxRackSlotBridge.ts` (94 lín.): puente entre `FxFaceplateModal` y `McxHostBridge`.
    * En `WebUI/src/ui/McxRackColumn.ts` (177 lín.): clic en bahía abre `FxFaceplateModal`, bypass/del/up/dn/add conectados al motor DSP.
    * En `WebUI/src/ui/McxToneTabMix.ts` (134 lín.) y `McxToneDrawerSync.ts` (162 lín.): selector de `INSERCIÓN DIRECTA` (Bahías 1..8 / Directo), deshabilitado automáticamente en modo `EXT MIDI`.
    * En `Tests/McxPhase10RackChassisTests.cpp` (212 lín.): añadido test `testT9_TrackInsertRouting()` (9/9 pass).
  - **Separación de Responsabilidades Pista vs. Modal de Edición:** Eliminado el combobox `<select>` genérico de la cabecera de `McxSynthModal.ts` (160 lín.) y la carátula duplicada. La ventana de edición pasa a mostrar un título limpio `[P01] ABD Structured Rompler` y un botón contextual `[ ⇄ Cambiar Instrumento ]` hacia el diálogo de pista.
  - **Reorganización Jerárquica de Asignación (`McxInstrumentRouteModalView.ts` 127 lín., `McxInstrumentRouteModal.ts` 169 lín., `mcx-route-modal.css` 90 lín.):** Flujo natural en 3 pasos: (1) Destino (Interno DSP / Externo MIDI / A+B), (2) Instrumento concreto (selector de motor interno o puerto/canal MIDI externo), (3) Formato musical (solo elegible si el motor es dual; auto-fijado con pill informativo si el motor es 100% cromático o 100% drum por contrato). Añadido acceso directo `[ 🎹 Editar Instrumento ]`.
  - **Arranque Anti-FOUC y Splash Overlay:** Resuelto el parpadeo de texto sin maquetar en Times New Roman al cargar la página mediante `<link rel="stylesheet">` inmediato en `<head>`, regla `body:not(.is-ready) > :not(#mcx-splash) { visibility: hidden; }` y splash `#mcx-splash` minimalista con transición suave. Sincronizado en `WebUI/index.html` (120 lín.) y `WebUI/src/main.ts` (197 lín.).
  - **Soporte de Carátulas de Banco (.abdbank) y Metadatos de Motor:** Creado `DEFAULT_ENGINE_METADATA` y `renderEngineCoverHtml` en `ABDShared/Components/SynthEngines/enginePanelRegistry.js` (143 lín.) con jerarquía en cascada de 3 niveles: (1) Carátula incrustada en `.abdbank` (`coverWebpDataUrl`), (2) Carátula de chasis por defecto del motor, (3) Icono SVG vectorial + acento semántico del motor.
  - **Rediseño del Panel del Rompler (`ABDShared`):** Eliminada la cabecera duplicada redundante en `structuredRomplerPanel.js` (197 lín.); en `romplerPartialsView.js` (190 lín.) se rebalanceó el Vector 2D / Glide (pad XY a la izquierda, controles verticales a la derecha) y se agruparon los 15 potenciómetros en 3 sub-bloques semánticos (`Oscilador & Tono`, `Filtro & Dinámica`, `Envolvente Amp ADSR`).
  - **Propagación en ABDMCX0X:** Conectado `coverDataUrl` en `BridgeWasmTypes.ts` (138 lín.), `McxPartEngineBridge.ts` (166 lín.), renderizado de thumbnail en los botones de canal de `McxMixerConsole.ts` (185 lín., `mcx-mixer-strips.css` 187 lín.) y carátula interactiva en el modal `McxSynthModal.ts` (169 lín.).
  - **Documentación:** Generado `DOCS/INTEGRACION_CARATULAS_Y_BANCOS.md` (frontera Host vs. Plugin, jerarquía visual, integración con `ABDNeuModMakr` y equivalencia con `FxFaceplates`).
- **Pipeline Unificado Verificado al 100% (`.\build.bat full` — 5/5 Pasos):**
  - `[1/5]` Artefactos de parámetros generados exitosamente desde CDD v2.0.
  - `[2/5]` Headless C++20 Core + Tests compilados en Release sin warnings.
  - `[3/5]` CTest: **10/10 suites pasando al 100% en 0.78s** (`McxPhase0Tests`..`McxPhase9SongScenesTests` completos, `8/8` tests en Phase 9 incl. T8 roundtrip JSON).
  - `[4a/5]` Bundle WebUI offline generado con Vite (`WebUI/dist/`) en `1.58s`.
  - `[4b/5]` JUCE 9 Standalone (`ABDMCX0X.exe`) y VST3 (`ABDMCX0X.vst3`) compilados sin errores.
  - `[5/5]` WebAssembly compilado con Emscripten Ninja (`mcx0x_dsp.js` + `mcx0x_dsp.wasm`) y desplegado a `WebUI/src/wasm/` y `WebUI/public/wasm/`.
- **5 Ajustes de Integración y Auditoría de Contrato con `ABDShared` (✅ VERIFICADO):**
  - **1. Bridge Presets & CoarseKey (`McxPartEngineBridge.ts` 161 lín.):** variable privada `remotePresetName`, actualización en `loadFactoryPreset` y `applyRemoteState`, prioridad `remotePresetName || ps.name || dto?.currentPreset` en `getPresetName()`, soporte `coarseKey` (retorna nota MIDI numérica, fallback 60) y default `pitchKeyTrack: 0` en `DRUM_SLOT_DEFAULTS`. Emisión dual de presets y engine state garantizada en `PluginEditor.cpp`.
  - **2. Rompler Flatten Defaults (`McxRomplerStateFlatten.ts` 124 lín.):** fallback `porta.legato` corregido a `1` (coincide con C++ `RomplerPatch::portamentoLegatoOnly { true }`) y completado `buildDefaultRomplerFlatState()` con `'porta.legato': 1`, `'p1.wave': 0`, `'p1.pw': 0.5`, `'p1.morph': 0`, `'p1.pitchEnvSemi': 0`, `'p1.filterEnvOct': 2`, `'filter2.morph': 0`, `'lfo1.target': 0`, `'lfo1.sync': 0`, `'lfo1.trigger': 0`, `'lfo2.target': 0`, `'lfo2.sync': 0`, `'lfo2.trigger': 0`.
  - **3. Secuenciador Slide Legato (`McxEngineSequencer.cpp` 256 lín.):** `seqOnNoteOn` guarda `prevLegato = p.portamentoLegatoOnly;`, fija temporalmente `portamentoLegatoOnly = false;` en pasos `slide == true` durante `triggerPartNoteOn` y restaura ambos (`portamentoEnabled` y `portamentoLegatoOnly`), asegurando deslizamiento TB-303 constante sin requerir solapamiento manual de nota. Getters/setters con `(void)` para compilar con 0 warnings C4834 / `-Wunused-result`.
  - **4. Aislamiento DOM y Sync Visual (`McxToneDrawer.ts` 198 lín., `mcx0xWorklet.js` 189 lín., `PluginEditor.cpp` 286 lín., `main.ts` 197 lín.):** protección con `closest('#mcx-engine-panel-slot')` en listener `click` de `McxToneDrawer` contra interferencias con controles de los paneles de motor; sincronización visual hacia `enginePanelHost?.setParamVisual(...)` para `'porta.enabled'`, `'porta.legato'` y `'porta.timeMs'`; recarga de estado de motor de la parte enfocada en `RESET_FACTORY` (WASM + Native + WebUI).
  - **5. Reenvío MIDI CC64 Sustain Pedal (`McxEngine.h` 241 lín., `McxEngineAllocation.cpp` 149 lín., `McxHardwareInbound.cpp` 173 lín., `PluginProcessor.cpp` 291 lín., `McxPhase8MultiEngineTests.cpp` 295 lín.):** métodos `routeMidiChannelCc(ch, cc, val)` y `setPartSustainPedal(partIdx, down)` que reenvían CC64 (`val >= 64`) al hook virtual `setSustainPedal(down)` de `ISoundEngine` en la parte correspondiente; cubierto en CTest con caso `T8` en `McxPhase8MultiEngineTests`.
- **Fase 4 — Bloque 4B — Modo Canción (`Song Mode`) y Escenas en Vivo (`1..8`) Cuantizadas al Compás (✅ VERIFICADO AL 100% EN CTEST Y BUILD UNIFICADO):**
  - **Core C++20 (`Source/Sequencer/`):** [`McxSongAndScenes.h/.cpp`](Source/Sequencer/McxSongAndScenes.h) + [`McxSongJsonCodec.h`](Source/Sequencer/McxSongJsonCodec.h) (126 lín., con `if (ch == '\0') break;` y decaimiento explícito a puntero de `sc.name`) implementando 8 escenas con máscara 16-bit de mute, transposición `-24..+24 st` y nombre + arreglo en doble buffer *lock-free* hasta `64` bloques, bucle o one-shot con `0xFC`, integrados en la frontera exacta de compás de [`McxPatternSequencer`](Source/Sequencer/McxPatternSequencerPlayback.cpp) (`barBoundaryPending_`), [`McxEngineSequencer.cpp`](Source/Sequencer/McxEngineSequencer.cpp) (`seqOnNoteOn` audibilidad sin cortar `NoteOff`, sync PPQ del DAW en `syncHostTransport`) y [`DspSources.cmake`](DspSources.cmake).
  - **Puentes Lock-Free, DAW & WASM:** `McxUiCommand` (`TriggerScene`..`JumpSongBlock`) en [`McxCommandQueue.h`](Source/Core/McxCommandQueue.h), [`McxSongBridgeHelpers.h`](Source/Plugin/McxSongBridgeHelpers.h), persistencia DAW `mcxSongScenesJson` en [`PluginProcessor.cpp`](Source/Plugin/PluginProcessor.cpp) (291 lín.), [`McxEditorBridgeHelpers.h`](Source/Plugin/McxEditorBridgeHelpers.h), 11 funciones `WASM_EXPORT` en [`WasmBridge.h`](Source/Wasm/WasmBridge.h) / [`WasmSongBridge.cpp`](Source/Wasm/WasmSongBridge.cpp) / [`wasm/CMakeLists.txt`](wasm/CMakeLists.txt), y [`mcx0xWorklet.js`](WebUI/src/wasm/mcx0xWorklet.js) (189 lín., idéntico en `WebUI/public/wasm/`).
  - **WebUI (`< 200` lín./archivo, 0 colores hardcodeados):** [`McxSceneBar.ts`](WebUI/src/ui/McxSceneBar.ts) en `.mcx-lcd-strip` (`Alt+1..8`, `Shift+Clic` captura), [`McxSongDrawer.ts`](WebUI/src/ui/McxSongDrawer.ts) + [`McxSongDrawerViews.ts`](WebUI/src/ui/McxSongDrawerViews.ts) (`Ctrl+M` / botón `SONG` / Tools, matriz de mutes `P01..P16` y bloques lineales), [`McxSongWiring.ts`](WebUI/src/app/McxSongWiring.ts), [`McxSongBridge.ts`](WebUI/src/bridge/McxSongBridge.ts), [`BridgeWasmTypes.ts`](WebUI/src/bridge/BridgeWasmTypes.ts) (`parseTelemetryPayload` compartido), [`songLocales.ts`](WebUI/src/i18n/locales/songLocales.ts) y [`mcx-song-scenes.css`](WebUI/src/styles/mcx-song-scenes.css).
  - **Tests C++:** Suite [`Tests/McxPhase9SongScenesTests.cpp`](Tests/McxPhase9SongScenesTests.cpp) (291 lín., `T1..T8`) pasando al 100% en CTest.
- **Fase 4 — Bloque 4A — Rediseño UX WebUI (`1280×720`), `McxInstrumentRouteModal` y `McxToneDrawer` en 3 Pestañas (✅ VERIFICADO EN VIVO HMR — Pendiente `.\build.bat full` y commit del usuario):**
  - **Consola Mezclador 16 Canales (`McxMixerConsole.ts`, `mcx-mixer-strips.css`, `mcx-strip-fader-vu.css`, `mcx-strip-controls.css`):** Eliminadas las 3 filas microscópicas (`CH/TR`, `PAN/60ms`, `A/B`); botones `PART`/`PADS`/`SEQ`/`NUKE` y `M`/`S` ampliados a `24 px`; cabecera con selector interactivo de **Motor y Ruta** (`INT·ROM`, `INT·DRM`, `EXT·C01`, `A+B·ROM`).
  - **Modal `McxInstrumentRouteModal` (`McxInstrumentRouteModal.ts`, `McxInstrumentRouteModalView.ts`, `mcx-route-modal.css`, `McxEngineCatalogDefaults.ts`, `McxMultiEngineWiring.ts`):** `<dialog closedby="any">` + fallback de cierre externo, formato `Cromático`/`Drum Map`, destino `INT`/`EXT`/`A+B`, motor + preset polimórfico, puerto/canal MIDI, `TR Global` y botón `▶ Probar sonido`.
  - **Cajón de Parte en 3 Pestañas (`McxToneDrawer.ts`, `McxToneDrawerSync.ts`, `McxToneDrawerViews.ts`, `McxToneTabMotor.ts`, `McxToneTabMix.ts`, `McxToneTabMidiFx.ts`, `mcx-drawer-tabs.css`):** `MOTOR` (incluye panel de macros Hardware para `external_midi`), `CANAL / MEZCLA` (sin recorte en `ENVÍO D` ni truncado en `VOLUMEN`) y `MIDI FX` (Arpegiador, Transposición, accesos a Piano Roll / Groove y offsets `82..88`). Todo verificable a `1280×720` sin scroll vertical en `MOTOR` ni `CANAL / MEZCLA` (`0` errores de consola).
- **Punto 1 — Infraestructura Multi-Motor (`McxEngineRegistry`), Presets Polimórficos `ISoundEngine` y Cableado Multi-Banco On-Demand (✅ VERIFICADO — `5/5 build.bat full`, `9/9` CTest `100 %` en `0.72s`):**
  - **Registro RT-Safe & Pools Estáticos (`Source/DSP/Core/`):** Extraído `McxPartState.h` (111 lín.) y creado `McxEngineRegistry.h/.cpp` (120 / 220 lín.) pre-alojando `RomplerVoicePool`, `RomplerWavePool` compartido, 16 `StructuredRomplerEngine` y 16 `McxNullSoundEngine` (`"external_midi"`), más `registerEngineType` / `registerCustomEngineType`.
  - **Conmutación Limpia y Presets Polimórficos (`McxEngine.h` 219 lín., `McxEngineMultiEngine.cpp` 248 lín.):** `selectPartEngineType`, `selectPartEngineById`, `setPartSoundEngine`, re-enlace dinámico de roles semánticos en `TrackModRouter` sin fugas entre motores y API de presets `ISoundEngine` (`getPartFactoryPresetCount/Name`, `loadPartFactoryPreset`, `getPartCurrentPresetName`), sin acoplamiento `if/else` al Rompler.
  - **Multi-Banco On-Demand y GC Diferido:** `McxMultiBankManager.h/.cpp` (64 / 152 lín.) + `McxLibraryService.h/.cpp` (94 / 237 lín.) + `McxLibraryBankScanner.cpp` (142 lín.) indexan `.abdbank` con `RomplerBankIndex` (`0` PCM decodificados) y decodifican selectivamente el Tone/Kit pedido (`seekg` / memoria) sin colisión `(bankId, waveId)` entre las 16 pistas, con `collectUnusedWaves()` seguro cuando `activeVoiceCount() == 0`.
  - **Puentes & Tests:** IDs `95..96` en `McxParamRouter.h` (290 lín.), `McxCommandQueue.h` (207 lín.), `McxEngineBridgeHelpers.h` (116 lín.), `PluginProcessor.*` / `PluginEditor.*`, `WasmInternal.h` / `WasmBridge.*` / `WasmBankAndEngineBridge.cpp` (`EXPORTED_FUNCTIONS` WASM), `BridgeWasmTypes.ts` / `BridgeWasm.ts` / `McxHostBridge.ts` / `mcx0xWorklet.js` (195 lín.) y nueva suite `Tests/McxPhase8MultiEngineTests.cpp` (267 lín., `T1..T6`).
- **Fase 2 (Plan Maestro) — Motor Secuenciador PPQ Nativo C++20 + MIDI Clock `0xF8` + WebUI Espejo Pasivo (✅ VERIFICADO — `5/5 build.bat full`, `8/8` CTest `100 %` en `0.64s`):**
  - **Emisor MIDI Clock (`Source/MIDI/McxMidiClockEmitter.h`, 119 lín.):** Emisión sample-accurate a `24 PPQ` de `0xF8` Clock (`priority = 0` + `baseSampleOffset`), `0xFA` Start, `0xFB` Continue y `0xFC` Stop sobre `McxMidiOutQueue`, JUCE-free y zero-alloc.
  - **Motor PPQ (`Source/Sequencer/`):** `McxPatternSequencer.h` (132 lín.), `McxPatternSequencer.cpp` (264 lín.), `McxPatternSequencerPlayback.cpp` (137 lín.) y `McxEngineSequencer.cpp` (126 lín.) conectados por sub-bloques `kMaxChunk = 64` en `McxEngine` (`McxEngine.cpp` 269 lín.), `DspSources.cmake`, `McxParamRouter.h` (pasos `59..61` + IDs `90..94`) y `McxCommandQueue.h`. Incluye doble buffer lock-free por parte sincronizado con `setStep`, `GrooveShuffleEngine` por parte (`50..75 %` -> `0..1`), 4 carriles de *Motion Recording*, ligadura *slide*, `pause()` idempotente y `syncHostTransport`.
  - **Puentes Host & WASM:** `McxHostTransportSync.h` (`AudioPlayHead`), `McxPatternJsonAdapter.h`, `McxEditorBridgeHelpers.h`, `PluginProcessor.*`, `PluginEditor.cpp`, `WasmBridge.*` y `wasm/CMakeLists.txt`.
  - **WebUI Espejo Pasivo del Reloj DSP:** Eliminado `setInterval` de `McxStepStrip.ts`; conectados `McxMasterPanel.ts`, `PianoRollModal`/`McxModalsFactory.ts` (192 lín., incl. `recordMotion` hacia C++ y `onNotePreview`), `McxPianoRollSync.ts`, `McxAppState.ts`, `McxInputAndTelemetry.ts`, `mcxParamIds.ts`, `BridgeWasm.ts`, `McxHostBridge.ts` y `mcx0xWorklet.js` (194 lín. idéntico en `WebUI/public/wasm/`). `vite build` verde (`1.72s`, 157 módulos) y `tsc --noEmit` sin errores en los archivos editados/nuevos (persisten solo 11 errores preexistentes en módulos no tocados: `mcxI18n.ts`, `McxBankDrawer.ts`, `McxBankDrawerViews.ts`, `McxNavbar.ts`, `McxSavePresetModal.ts`).
  - **Tests Fase 2 y Full Build:** `Tests/McxPhase7SequencerTests.cpp` (272 lín., `T1..T8`) verificado al 100 % en CTest (**`8/8` suites en `0.64s`**), Standalone `ABDMCX0X.exe`, `ABDMCX0X.vst3` y Emscripten WASM `[12/12]` compilados y desplegados sin errores.
- **Fase 3 — Aislamiento del `StructuredRompler` en `ABDShared::SynthEngines` y Chasis Polimórfico (✅ VERIFICADO — `5/5 build.bat full`, `14/14` `ABDShared_StructuredRompler_Tests`, `18/18` `McxPhase6CoreInfraTests`):**
  - Extraídos `ISoundEngine.h`, `TrackModRouter.h` y `StructuredRompler/*` (`RomplerVoicePool`, `StructuredRomplerEngine`, `RomplerBankLoader`, `RomplerFactoryPatches`) a `ABDShared/Code/SynthEngines/` (100 % JUCE-free C++20, todos los archivos `< 300` lín.).
  - `McxEngine` refactorizado como chasis host multi-motor (`engineSlots_[16]`, `getPartSoundEngine`/`setPartSoundEngine`, `modRouter(partIdx)`, `romplerPool_` compartido con callback `onRomplerVoiceStolen`), retirando `Filter 2` de `McxChannelStrip.h`, delegando en adaptadores header-only (`McxBankLoader.h`, `McxFactoryBank.h`) y eliminando 11 archivos duplicados (`McxBankLoader.cpp`, `McxFactoryBank.cpp`, `McxRomTables.h`, `McxEnvelope5Stage.*`, `McxFilterBank.*`, `McxPartialExciter.*`, `McxVoice.*`).
  - Añadido Test #8 en `Tests/McxPhase6CoreInfraTests.cpp` (`TrackModRouter` modulando `StructuredRompler` de forma no destructiva); `build.bat full nopause` en verde al 100 % (Headless, `7/7` CTest, Vite WebUI, JUCE 9 Standalone + VST3 y Emscripten WASM).
- **Bloque 6 — Saneamiento Deuda WebUI, Tokenización 100 % y Puente Fase 6 (✅ VERIFICADO):**
  - `WebUI/src/styles/mcx0x.css` (2.574 lín. $\to$ manifiesto `@import` de 23 lín.) modularizado en **21 archivos CSS** (`< 180` lín. c/u) con **0 colores hardcodeados** (`CSS_COLOR_HITS=0`, `TS_COLOR_HITS=0`), tokens validados contra `ABDShared/Assets/styles/tokens.css`, y modos `.is-midi-ext` / `.is-midi-mode`.
  - `WebUI/src/main.ts` (644 $\to$ 189 lín.) descompuesto en `WebUI/src/app/` (`McxAppState.ts` 167, `McxPianoRollSync.ts` 54, `McxModalsFactory.ts` 196, `McxInputAndTelemetry.ts` 103); `McxStepStrip.ts` reducido (207 $\to$ 194 lín.); **100 % de archivos manuales WebUI `< 200` lín.** (`OVER_200_COUNT=0`).
  - Puente Fase 6 conectado (`mcxParamIds.ts` `82..89`, `partMidiPeaks` en `McxHostBridge.ts`, `BridgeWasm.ts`, `mcx0xWorklet.js` 174 lín. + `public/wasm/`, `wasm/CMakeLists.txt`), bugs `#mcx-strips` $\to$ `#part-list`, `patternSwing` y `updateParamLive` corregidos, y `vite build` en verde (`1.80s`, 157 módulos).
- **Blindaje Core C++20 de la Pieza Central Groovebox (✅ VERIFICADO — 7/7 suites CTest pasando al 100 %, `McxPhase6CoreInfraTests` 17/17 pass):**
  - **Concurrencia RT-Safe y Fin de Colisión de Canales:** Nueva cola SPSC lock-free `Source/Core/McxCommandQueue.h` + `Source/State/McxApvtsApplier.h` indexada por `partIdx` exacto (`PluginProcessor.cpp`, `WasmBridge.cpp`), manteniendo `kNumParts = 16` retrocompatible con `McxPhase0..5Tests`.
  - **Tubería MIDI Out Unificada y Multi-Contrato:** Enlace directo `McxEngine` $\to$ `McxHardwareBridge::outQueue_`, emisión real `0x90`/`0x80` con `portIndex`/`priority` y `GrooveArpeggiator` en `ExternalMidi`/`BothAB`, `midiMessages.clear()` anti-rebote VST3, `dispatchNotes = false` anti-doble disparo, `latchedNoteMap_[128]` anti-notas-colgadas, `autoDetectFromIdentityReply` *zero-alloc*, `nrpnStates_[16]` y perfiles/puertos por pista.
  - **Diezmador, EQ Estéreo, Latencia y Telemetría Dual:** `Source/MIDI/McxMidiModDecimator.h` (35 Hz CC / 18 Hz NRPN con caché `CC99/CC98` y *backpressure* 75 %), `McxChannelStrip::Biquad::copyCoeffsFrom`, `McxTrackSemanticOffsets`, `liveZeroLatency` + `setLatencySamples()`, `partMidiPeaks_` (`PluginEditor.cpp` / `WasmBridge.h`), roundtrip `sourceKind`/`midiPortIndex` en `McxBankManagerBridge.cpp`, y nueva suite `Tests/McxPhase6CoreInfraTests.cpp` (todos los C++ `< 300` líneas).
- **Pipeline Unificado (`build.bat full nopause` — 5/5 Pasos Pasando al 100 %):**
  - `[1/5]` Registros generados desde contrato semántico CDD v2.0.
  - `[2/5]` Headless C++20 Core compilado en Release con MSBuild sin warnings.
  - `[3/5]` CTest suite: **7/7 suites pasando al 100 %** (`McxPhase0Tests` 21/21, `McxPhase1Tests` 15/15, `McxPhase2Tests` 58/58, `McxPhase3Tests` 21/21, `McxPhase4Tests` 11/11 incluyendo Slice 7, `McxPhase5Tests` 7/7, `McxPhase6CoreInfraTests` 18/18).
  - `[4a/5]` Bundle WebUI offline generado con Vite (`WebUI/dist/`).
  - `[4b/5]` Binarios JUCE 9 Standalone (`ABDMCX0X.exe`) y VST3 (`ABDMCX0X.vst3`) generados con éxito.
  - `[5/5]` Compilación WebAssembly (`wasm/build_wasm.bat` con Ninja y Emscripten `-O2`) desplegada en `WebUI/src/wasm/` y `WebUI/public/wasm/`.
- **Motor de Secuenciador Unificado y Pianola Universal (`ABDShared`):**
  - **`PatternSequencerEngine.h` (`ABDShared/Code/SynthCore/`):** Motor C++20 RT-safe basado en ticks PPQ (96/480), compases múltiples (1..32), despacho de notas, acentos Roland (`vel > 100`), ligadura slide y grabación continua de movimiento de parámetros (*Motion Recording*). Testeado en `SynthCoreTests.cpp`.
  - **`abd_pattern.schema.json` & `abdPattern.ts` (`ABDShared/Contracts/`):** Contrato JSON y tipos TypeScript para patrones y automatización, validado en Vitest (31/31 tests pass).
  - **`PianoRollModal` (`ABDShared/Components/PianoRoll/`):** Utilidad modeless universal con soporte dual (Piano Roll Cromático y Drum Grid Rítmico), carril inferior de velocidad con resaltado de umbral de **Acento Roland en 100**, y carril de movimiento de parámetros con reproducción en controles visuales. Validada en Vitest (5/5 tests pass).
- **Rack FX Polimórfico en 3 Niveles (`ABDShared/Components/MultiBusFxRack/`):**
  - Arquitectura desacoplada en 3 niveles (**Categoría -> Algoritmo -> Presets**) en los 4 slots de envío + 10 topologías de ruteo clásicas (0..9) con pantalla LCD vectorial interactiva. Validada en Vitest (6/6 tests pass).
- **Promoción Transversal DRY a `ABDShared` & Nuke Universal (`PerformanceDeck`):**
  - **`LcdTextFormatter.h` / `LcdMenuFormatter.h`:** C++20 header-only puro en `ABDShared/Code/SynthCore/` para pantallas LCD 16x2 y 20x2, completamente desacoplado de enums locales de DWGS. `ABDMS2000` refactorizado para consumirlo DRY.
  - **`StickPlayer.h`:** Motor determinista de reproducción de trayectorias vectoriales en tiempo real en `ABDShared/Code/SynthCore/`.
  - **`VelocitySensitivityCurves.h`:** Curvas canónicas de dinámica (Lineal, Exponencial, Logarítmica, S-Curve, Fija) en `ABDShared/Code/SynthCore/`.
  - **`PerformanceDeck` (Nuke Aséptico Universal):** Creado en `ABDShared/Components/PerformanceDeck/` (`performanceDeck.js`, `.css`, `.d.ts`) y exportado en `@abdsynths/shared/components`. Panel deslizante superior con `TrajectoryStick2D` (con **grabación de movimiento en vivo `REC/PLAY/LOOP/SVG trail`**), 4 perillas macro, 6 controladores físicos de expresión con perillas bipolares de profundidad, y selector de límite de voces. 100% tokenizado y `< 200` líneas.
  - **Verificación C++:** Slice 7 en `ABDMCX0X/Tests/McxPhase4Tests.cpp` y tests unitarios en `ABDShared/Code/SynthCore/SynthCoreTests.cpp`.
- **Arquitectura de Interfaz Ergonómica de la Groovebox (WebUI):**
  - **Área Central Scrollable:** Espacio entre la tira de 16 pasos y el teclado inferior (`.mcx-workspace`) con scroll suave vertical y horizontal y scrollbars estilizadas con tokens de tema.
  - **Morph Vectorial 2D:** Joystick X/Y y zona drag-and-drop de bancos `.abdbank` ubicados a la izquierda (`.mcx-panel--left`).
  - **Consola Mezclador de 16 Canales (`McxMixerConsole.ts`):** 16 tiras verticales de canal (`.mcx-strip`) con cabecera `P01..16`, botón conmutador `DRM`/`CHR`, botón de sonido con icono de categoría y nombre, selector de canal MIDI `CH1..16`, botón `TR` (seguir transposición), botones `[ M ]` (Mute) y `[ S ]` (Solo), mini-slider de Glide/Portamento (`GLD` 0..500 ms con valor numérico, atenuado para pistas de batería), y fader de volumen con porcentaje.
  - **Selección Contextual:** Ubicada debajo del mezclador, permite conmutar entre Tono y Macros en Vivo / Efectos Master y el Drum Rack de 16 pads interactivos.
  - **Tira de 16 Botones Hardware (`StepButtonStrip`):** Promovida canónicamente a `ABDShared/Components/Controls/` e integrada en `ABDMCX0X` con 5 modos (`PART SEL`, `PART MUTE`, `STEP MUTE`, `ACCENT`, `SLIDE / GLIDE`) y animación chaser en tiempo real.
- **Motor DSP, Glide y Acento Roland:**
  - **Portamento / Glide por Parte:** Suavizado integrado en `ABDShared::StructuredRompler` (`RomplerVoice`, configurable por parte con `portamentoTimeMs` en `paramId 56`) conforme a GM2/GS (CC 5 / CC 65).
  - **Acento Dinámico Roland:** Umbral de velocidad `vel > 100` verificado e implementado en voces melódicas y rítmicas (apertura extra de filtro VCF, pegada de ataque VCA y mordida de decay).
- **Rediseño del Rack de Efectos Master Polimórfico (`DOCS/INTEGRACION_FX_RACK_MODAL.md`):**
  - Especificación formal para desacoplar los envíos de tipos fijos y adoptar el modelo **ABDEep**: 3 niveles jerárquicos (**Categoría -> Algoritmo -> Presets**) en cada uno de los 4 slots de envío + topologías conmutables 0..9 (Serie, Paralelo, Pares, Cascada) con diagrama vectorial dinámico en LCD Canvas.
- **Internacionalización y Cero Colores Hardcodeados:**
  - 100 % de estilos en CSS y Canvas tokenizados con variables de `@abdsynths/shared`.
  - Diccionarios i18n modulares separados en `WebUI/src/i18n/locales/en.ts` y `locales/es.ts`.
  - Cobertura completa de i18n (`data-i18n`, `data-i18n-title`, `data-i18n-placeholder`).
- **Límites de Líneas Estrictos:** 100 % de ficheros C++ `< 300` líneas y ficheros TypeScript/JavaScript `< 200` líneas.

---

## 2. Reglas Inmutables y Arquitectura DRY
1. **Propiedad Intelectual limpia:** prohibido incluir Mask ROMs originales (`IC3`, `SC-55`, etc.), PCM de fábrica protegido, código GPLv3 o código sin licencia.
2. **Cero colores hardcodeados:** 100 % de estilos en `ABDMCX0X/WebUI` y `ABDShared` consumen tokens canónicos de `@abdsynths/shared/styles` (`--color-*`, `--font-*`, `--space-*`, `--radius-*`, `--shadow-*`).
3. **Seguridad en pila y Audio Thread Safety:** buffers grandes SIEMPRE en heap una sola vez en constructor (`std::unique_ptr` / `std::vector`), cero alocaciones de memoria ni bloqueos/mutexes en callbacks de audio.
4. **Límites de extensión:** C++ `< 300` líneas, JS/TS `< 200` líneas por archivo.
5. **Rutas compartidas clave en `ABDShared`:**
   - `ABDShared/Code/SynthCore/` (`GrooveArpeggiator.h`, `HardwareProfileHydrator.h/.cpp`, `MiniJsonParser.h`, `SemanticRoleHash.h`)
   - `ABDShared/Code/SynthEngines/` (`ISoundEngine.h`, `TrackModRouter.h`, `StructuredRompler/*`)
   - `ABDShared/Code/DiagnosticProbe/` (`DiagnosticSignalProbe.h`, `WebUI/`)
   - `ABDShared/Components/Controls/` (`stepButtonStrip.js`, `step-button-strip.css`)
   - `ABDShared/Components/bank/` (`bankShell.js`, `bankCard.js`, `bankChips.js`, `bankCategories.js`, `bankIcons.js`)

---

## 3. Tareas Pendientes Inmediatas (Hoja de Ruta Reordenada — Ver `DOCS/PLAN_MAESTRO_ARQUITECTURA_Y_REFACTOR_CORE.md`)
0. **✅ COMPLETADO — Validación Full Build (Fase 1 + Bloque 6 + Fase 3):**
   - Ejecutado `build.bat full nopause` con salida `0` (**5/5 verde**: Headless Core, `7/7` CTest, WebUI Vite `WebUI/dist`, JUCE 9 `ABDMCX0X.exe` / `ABDMCX0X.vst3` y `mcx0x_dsp.wasm` con `_getPartPeaks`/`_getPartMidiPeaks`).
0B. **✅ COMPLETADO — Fase 2 — Secuenciador PPQ Nativo en C++20 + MIDI Clock (`0xF8`):**
   - `McxPatternSequencer` (`96 PPQ`, doble buffer lock-free, `GrooveShuffleEngine`, 4 carriles de *Motion* y sub-bloques `kMaxChunk = 64`), `McxMidiClockEmitter.h` (`0xF8`/`0xFA`/`0xFB`/`0xFC`, `priority = 0`), `McxHostTransportSync.h` (`AudioPlayHead`), WebUI espejo pasivo y `Tests/McxPhase7SequencerTests.cpp` (`T1..T8`) verificados al 100 % con `.\build.bat full` (**5/5 verde**, **`8/8` CTest en `0.64s`**).
0C. **✅ COMPLETADO — Fase 3 — Aislamiento del `StructuredRompler` (`ISoundEngine` & `TrackModRouter`):**
   - Formalizados `ISoundEngine.h`, `TrackModRouter.h` y `StructuredRompler/*` (`RomplerVoicePool`, `StructuredRomplerEngine`, `RomplerBankLoader`, `RomplerFactoryPatches`) en `ABDShared/Code/SynthEngines/` (`14/14` pass) e integrados en el chasis polimórfico `McxEngine` (`McxPhase6CoreInfraTests` `18/18` pass).
0D. **✅ COMPLETADO — Punto 1 — Infraestructura Multi-Motor (`McxEngineRegistry`), Presets Polimórficos e Indexación `WavePool` On-Demand:**
   - Pre-alojados en `McxEngineRegistry` (`structured_rompler` + `external_midi` + slots custom), conmutación RT-safe + limpieza `TrackModRouter`, carga selectiva `McxMultiBankManager` / `McxLibraryBankScanner.cpp` (`0` PCM al escanear) + `collectUnusedWaves()`, puentes JUCE/WASM/WebUI y `Tests/McxPhase8MultiEngineTests.cpp` (`T1..T6`, **`9/9` CTest en `0.72s`**).
0E. **✅ COMPLETADO Y VERIFICADO — Fase 4 — Bloque 4A — Rediseño Consola (`McxInstrumentRouteModal` + `McxToneDrawer` en 3 Pestañas):**
   - Retiradas filas microscópicas en consola (`PART`/`PADS`/`SEQ`/`NUKE`/`M`/`S` a `24 px`), badge interactivo de Motor/Ruta, `<dialog>` `McxInstrumentRouteModal`, y `McxToneDrawer` en 3 pestañas (`MOTOR` con `EnginePanelHost` | `CANAL / MEZCLA` | `MIDI FX`) con `0` errores de consola y `MANUAL_WEB_OVER_200=0`.
0F. **✅ COMPLETADO Y VERIFICADO AL 100% (`.\build.bat full` 5/5 en verde, `10/10` CTest en `0.78s`, Standalone + VST3 + WASM) — Fase 4 — Bloque 4B (`Song Mode` + Escenas en vivo `1..8` cuantizadas al compás):**
   - Implementados `McxSongAndScenes`, `McxSongJsonCodec`, cuantización al compás en `McxPatternSequencer`, puentes SPSC/DAW/WASM, `Tests/McxPhase9SongScenesTests.cpp` (`T1..T8` pasando al 100%), `McxSceneBar` (`Alt+1..8`) y `McxSongDrawer` (`Ctrl+M`) con cero warnings (`CPP_OVER_300=0`, `MANUAL_WEB_OVER_200=0`, `WEB_COLOR_HITS=0`).
0G. **SIGUIENTE HITO:** Refinar la visualización de la pestaña MOTOR en `McxToneDrawer` / Integrar el Nuke Aséptico (`PerformanceDeck`) / Rack FX Master Modular (`MultiBusFxRackModal`) / Fase 5 (`JunoEngine`, etc.).
1. **Integración del Nuke Aséptico (`PerformanceDeck`) en WebUI de `ABDMCX0X`:**
   - Montar el cajón superior deslizante `PerformanceDeck` desde `@abdsynths/shared/components`.
   - Conectar botón `PERF / NUKE` en la barra superior (`McxNavbar.ts`).
   - Conectar `TrajectoryStick2D` (con Motion Recording) al plano de morphing vectorial de la parte activa.
   - Conectar 4 macros y 6 controladores de expresión física (Pitch, Mod, AT, Breath, Foot, Expr) a los parámetros y modulación.
   - Conectar selector de límite de voces a `McxEngine::setMaxPolyphony`.
2. **Rediseño del Rack FX Polimórfico en `ABDShared` (`DspMultiBusFxRack` & `MultiBusFxRackModal`):**
   - Implementar la arquitectura **ABDEep**: 3 niveles jerárquicos (Categoría -> Algoritmo -> Presets) para los 4 slots de envío.
   - Topologías de ruteo conmutables (Modos 0..9: Serie, Paralelo, Pares, Cascada) con diagrama visual interactivo en Canvas/SVG con tema de LCD.
3. **Consola Mezclador Full-Height (16 Canales Alargados) & Paneles Deslizantes Inferiores (Bottom Drawers):**
   - **Consola 16 Canales Alargada:** Alargar las 16 tiras verticales de canal para aprovechar el 100 % del alto central (~480px libres a 1280x720): fader largo (120-140px), vúmetro estéreo, envíos auxiliares (`Send A/B`), `PAN`, `Mute` y `Solo` iluminados, `TR`, y potenciómetro `GLD` (glide).
   - **Lanzaderas de Cajón en Canal:** Botones `[ TONE ]` y `[ PADS ]` en cada tira para invocar el panel contextualizado.
   - **Cajón Deslizante "Tono & FX":** Despliegue inferior sobre los 16 canales, sin pestañas redundantes: sincronizado directamente con la tira superior de 16 botones (`StepButtonStrip` en `PART SEL` y `PART MUTE`). Solo se cierra con su botón `[ ✕ ]` o el toggle del canal.
   - **Revisión y Separación de Parámetros (Locales vs Globales en Deslizante):** Auditar uno por uno los parámetros de la deslizante para separar lo que es exclusivo de la parte/canal (filtros, envolventes, EQs, y envíos auxiliares Pre/Post-Fader) de lo que es global del Master Bus (conversor D/A, estructura general y algoritmos del Rack FX Master).
   - **Matriz de Pads Universal (`MpcPadMatrix` en `ABDShared`):** Componente 4x4 táctil y aséptico con Modo Ritmo (baterías, choke groups, notas), Modo Cromático (notas, octavas, selector de escalas, In-Key) y modo 16-Levels. Sincronizado también con la tira de 16 botones superiores.
   - **Botón de Colapso del Teclado Virtual:** Añadir botón de colapsar / descolapsar al dock del teclado virtual para maximizar el área de trabajo en pantallas táctiles compactas o al usar teclados MIDI físicos externos.
   - **Ergonomía Tablet Táctil 10 Pulgadas (1280x720 / 1280x800):** Hit targets de mínimo 44px; controles de lectura rápida en mesa vs edición profunda en drawers.
   - **Utilidad de Acordes (Chord Mode / Chord Performer):** Anotado para investigar referencias de mercado (MPC, Launchpad, Reason Scales & Chords) para disparo de acordes diatónicos, Chord Memory y rasgueo (*strum delay* en ms).
4. **Transposición Directa Interactiva por Teclado (MC-303 Style):**
   - Permitir transponer instantáneamente en directo manteniendo pulsado el botón `TRANSPOSE` y tocando una tecla del teclado (virtual o MIDI), fijando la raíz/semitonos de forma ergonómica sin necesidad de navegar menús.
5. **Bank Manager Especializado Rompler/Sampler:**
   - Adaptar el Bank Manager en ABDMCX0X para mostrar y navegar únicamente las partes de la librería rompler/multisample/drum kits de ABDMCX0X (sin mezclar las partes sintéticas de AxionikVS).
   - Estructura de sub-librerías por subcarpetas en `<WorkingDir>/Presets/Parts/` e índice `favorites.json`.
6. **Slice 2 — Formatos Propietarios y Crecimiento de Librería:**
   - Soporte y serialización completa de cápsulas y bancos `.abdbank`, presets de parte `.abdpart` y multis de 16 partes `.abdmulti`.

---

## 4. Entorno de Herramientas Verificado
- **Remoto GitHub:** `https://github.com/ajabadia/ABDMCX0X.git`
- **JUCE 9:** autodescubrimiento `JUCE_PATH` → `../ABDEep/JUCE` → `../ABDMS2000/GITS/JUCE` → `C:/JUCE`
- **Emscripten SDK:** `D:\desarrollos\emsdk\emsdk_env.bat` (con Ninja, `-O2`)
- **Node.js / pnpm workspace:** `ABDMCX0X` registrado en `D:\desarrollos\ABDSynths\pnpm-workspace.yaml`; Vite dev en puerto `5330` (`start.bat`).
- **WebView2 NuGet:** `%USERPROFILE%/AppData/Local/PackageManagement/NuGet/Packages`

---

## 5. Visión v2 Consolidada y Próximo Diseño (Ver `DOCS/VISION_GROOVEBOX_16P.md` y `ROADMAP.md`)
1. **Siguiente sesión recomendada — Fase 4 — Bloque 4B (`Song Mode` + Escenas en vivo `1..8`):** diseñar e implementar Escenas en vivo (`1..8` con mutes y transposición cuantizadas al compás) y lista lineal de bloques de canción sobre `McxPatternSequencer` (manteniendo 16 pistas limpias en Fase 4; escalado multi-banco a 64 pistas diferido).
2. **Transición a la Arquitectura Groovebox Modular de 16 Partes (`DOCS/VISION_GROOVEBOX_16P.md`):**
   - Motor único libre (sin modos limitadores `MC-303`/`DR-5`, conservando sus paletas como Temas Visuales puros).
   - 16 partes con `PartKind` libre (`Chromatic` o `DrumMap`, Parte 10 `DrumMap` por defecto), jerarquía de 3 niveles (`SystemSettings` / `MultiPreset` / `PartPreset`) y directorio de trabajo unificado compatible con `AxionikDB` (`Models/`, `Presets/Parts/`, `Presets/Multis/`, `Presets/Patterns/`, `Banks/`, `MidiLearn/`).
   - **Canal de parte:** Doble Filtro en serie (`Filter 1 → Filter 2`, edición en Drawers deslizantes), EQ Paramétrico ligero + Drive (`DspMidasEQ`/`DspSaturation`), 4 envíos (`Send A..D`, Pre/Post-Fader), 4 LFOs Globales + 2 LFOs Locales (mute + auto-skip 0 % CPU) + ModMatrix con Via-Attenuator (`ModMatrix.h`), Accent Acid por velocidad, y edición completa por sonido/pad en Drum Maps (paridad MC-303+).
   - **Promociones a `ABDShared`:** `DwgsWavetable` (desde `ABDMS2000` OSC 1), `MusicalScaleTransposer.h` + integración en `@abdsynths/midi-keyb`, `DspMultiBusFxRack` (4+ buses, generalizando `ABDEep`), Secuenciador Piano-Roll Modal basado en ticks PPQ (`1, 2, 4, 8...` compases, futuro `3/4`/`6/8`, grabación real + cuantizado + P-Locks), y Transporte completo + Modo Canción (`Song Mode`).
   - **Performance MPC/Groovebox & Transversales:** `16 Levels`, `Note Repeat`, `MPC Swing + Humanize`, `Pad Perform`, Megamix, Escenas/Hotcues `1..8`, Master Safety Limiter, `Undo/Redo` + `Compare`, Export `.mid`/`.wav`/Stems, Multi-Out VST3 opcional, y Hardware externo (fase final) únicamente como **controlador de entrada** cargando perfiles completos de `ABDShared` `MIDI Learn`.
