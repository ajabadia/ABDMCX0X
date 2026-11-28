# Auditoría de límites de líneas — 2026-11-28

> **Alcance:** todo el repo (14 `.h/.cpp` en `Source`/`Tests` + 182 ficheros web).
> **Naturaleza:** medición y anotación. Sin refactor, **sin commits** y **sin tocar los 16 ficheros con
> cambios en curso**. Las cifras son `wc -l` a fecha de hoy, banners incluidos.

## 1. Regla

| Ámbito | Límite |
|---|---|
| C++ (`.h`, `.hpp`, `.cpp`) | **< 300** |
| Web (`.ts`, `.tsx`, `.js`, `.jsx`, `.mjs`, `.cjs`, `.css`, `.html`), cualquier ruta | **< 200** |

Fuente: `DOCS/BRIEF_9_DECISIONES.md` §79 y `HANDOFF.md`. Fuera de la regla, por no ser código escrito a mano:
`*.gen.ts` (`parameters.gen.ts`, generado por `Scripts/registry_generator.js`), `WebUI/public/banks/*.json`
y `MidiLearn/*.json` (datos), y los artefactos de build `build*/` (en la raíz), `WebUI/dist/`,
`node_modules/`, más `.git/`, `.codebase-memory/`, `.freebuff/` y `__pycache__/`.

Los límites son **estrictos**: un fichero que *llega* al límite ya falla (299 líneas de C++ pasan,
300 no; 199 de web pasan, 200 no).

## 2. Comprobación automática

`Scripts/audit_line_limits.py` es la fuente de verdad (misma regla y mismo alcance que este documento).
Falla si un fichero supera el límite sin justificar; `--strict` falla además con los banners `DEUDA`.

```bash
npm run lint:lines                        # = python Scripts/audit_line_limits.py
npm run lint:lines -- --list              # además lista cada fichero y su estado
npm run lint:lines -- --strict            # sólo pasan las excepciones
```

El script poda exactamente esa lista (`build*` solo en la raíz: `build/`, `build_headless/`, `build_*`),
y salta los `*.gen.ts`. `build.bat` lo ejecuta como gate antes de compilar (si hay `python` en el PATH).
Justificaciones admitidas:

1. **Banner** en las 10 primeras líneas: `LÍMITE < 300 superado (fecha). EXCEPCIÓN|DEUDA` (C++) o
   `Line limit: < 200 (exception|debt fecha …)` (web).
2. **Allowlist** `Scripts/line_limits_allowlist.txt` (`ruta<TAB>líneas`) para los ficheros bloqueados
   por cambios en curso. El tope debe ser **exacto** (igual a las líneas actuales): no admite holgura.

El allowlist no puede convertirse en un bypass silencioso. El gate falla si una entrada tiene holgura
(tope distinto del tamaño real, en cualquier dirección), si el fichero ya cumple el límite, si ya lleva
banner propio, si la ruta no existe, si no es un fuente que el gate analice, si cae dentro de un
directorio excluido o si está duplicada. Añadir una entrada es siempre una línea de diff con un número
concreto, y el recuento `allowlist: N` aparece en cada ejecución (también en el gate de `build.bat`).

Comandos manuales equivalentes:

```bash
find Source Tests -type f \( -name "*.h" -o -name "*.hpp" -o -name "*.cpp" \) -print0 \
  | xargs -0 wc -l | awk '$1>=300 && $2!="total"' | sort -n

find . -type f \( -name "*.ts" -o -name "*.tsx" -o -name "*.js" -o -name "*.jsx" -o -name "*.mjs" \
  -o -name "*.cjs" -o -name "*.css" -o -name "*.html" \) \
  -not -path "./node_modules/*" -not -path "./build/*" -not -path "./build_headless/*" \
  -not -path "./WebUI/dist/*" -not -path "./.git/*" -not -path "./.codebase-memory/*" \
  -not -path "./WebUI/public/banks/*" -not -name "*.gen.ts" -print0 \
  | xargs -0 wc -l | awk '$1>=200 && $2!="total"' | sort -n
```

## 3. Resultado

**30 ficheros**: 12 C++ y 18 web, todos los web dentro de `WebUI/src`. El resto del árbol está por
debajo del umbral (medido, §3.4) y por tanto no lleva banner.

| Estado | Nº |
|---|---:|
| Excepción aceptada (§3.1) | 3 |
| Deuda con corte definido (§3.2) | 11 |
| Bloqueado por cambios en curso (§3.3) | 16 |

Criterio aplicado: **excepción** sólo si el desborde es ≤ 4 líneas **y** el fichero es una única
responsabilidad sin costura interna; si existe una costura real (serialización, transporte, vista vs
interacción, sección CSS delimitada) es **deuda**, por poco que se gane.

### 3.1. Excepciones aceptadas

| Fichero | Líneas | Motivo (verificado en el código) |
|---|---:|---|
| `WebUI/src/ui/McxStepStripTrRec.ts` | 203 | 4 funciones puras de TR-REC (`getTicksPerStep`, `findNotesAtStep`, `buildTrRecPadState`, `toggleTrRecStep`); `toggleTrRecStep` no tiene otro consumidor, un módulo aparte no reduce complejidad. +3. |
| `WebUI/src/ui/McxPerformanceModal.ts` | 202 | Una sola clase envoltorio sobre `PerformanceDeck` (de `@abdsynths/shared`); sin costura interna. +2. |
| `WebUI/src/styles/mcx-strip-fader-vu.css` | 204 | Una tira de canal: mute/solo, fader y torre VU; los 3 bloques son el mismo componente. +4. |

### 3.2. Deuda con corte definido

| Fichero | Líneas | Corte propuesto | Requisito |
|---|---:|---|---|
| `WebUI/src/ui/McxBankLayout.ts` | 450 | Códec JSON (`serializeBankLayoutJson`, `deserializeBankLayoutJson`) → `McxBankLayoutJson.ts`; mutaciones (`addBank`, `addPartInFirstFreeSlot`, `deletePart`, `togglePin`, `movePart`…) → `McxBankLayoutOps.ts`; quedan tipos y consultas | actualizar imports (hay test) |
| `WebUI/src/ui/McxBankInteractions.test.ts` | 416 | `createBridgeMock()` (~80 l.) → `McxBankInteractionsFixtures.ts` **y** partir el único `describe` en 2 suites: raíl/pins/mute (`it` 1–6) y tira de pads, solo jerárquico y modal (`it` 7–9) | vitest descubre solo |
| `Source/Plugin/McxNativeMidiRouter.h` | 381 | Clase única no plantillada, ~24 métodos inline (incl. `run()`): mover definiciones a `McxNativeMidiRouter.cpp` | alta del `.cpp` en `CMakeLists.txt` |
| `Source/Sequencer/McxEngineSequencer.cpp` | 375 | Transporte/reloj (`setSequencerPlaying`, `syncHostTransport`, `processSequencerAndClock`, getters, `seek/return`) → `McxEngineTransport.cpp`; quedan callbacks, init, escenas/song y mute cuantizado | +1 línea en `DspSources.cmake` |
| `Source/DSP/Core/McxEngineControl.cpp` | 330 | Routing de notas (`emitExternalNoteOn/Off`, `dispatchNoteOn/OffToOutputs`, `trigger*`, `release*`) → `McxEngineNotes.cpp`; quedan configuración global y slots de rack. No contiene CC/PB/AT | +1 línea en `DspSources.cmake` |
| `Source/Plugin/McxHardwareDetectBridgeHelpers.h` | 320 | `emitSysExTrace` + tap MIDI (`open`/`close`/`handleIncomingMidiMessage`) → `McxHardwareDetectSysExTrace.h`; quedan `emitHardwareCatalog` y `handleHardwareDetectJsEvent` | ninguno |
| `Source/DSP/Core/McxBankLayout.h` | 303 | Códec JSON (`appendJsonEscaped`, `serializeJson`, `deserializeJson`) → `McxBankLayoutJson.h`; quedan ~170 l. de estado. **1 solo consumidor** (`McxEngine.h`) | ninguno |
| `WebUI/src/styles/mcx-soundbank-modal.css` | 246 | 2 secciones ya marcadas en el fichero: `.mcx-rompler-*` (barra selectora) y `.mcx-soundbank-*` (modal) | ninguno |
| `WebUI/src/ui/McxBankLayout.test.ts` | 231 | Partir en 2 suites `*.test.ts`: motor/pins (`it` 1–6) y render de puertos MIDI + JSON de bancos (`it` 7–8) | vitest descubre solo |
| `WebUI/src/ui/McxStepStrip.ts` | 216 | Handlers `handleModeChange`, `handlePadClick`, `handlePadLabelClick` → `McxStepStripHandlers.ts` | ninguno |
| `WebUI/src/ui/McxBankRail.ts` | 349 | `render()` → `McxBankRailRender.ts`; helpers de drag (`setActivePartDrag`, `hasActivePartDrag`, `readPartDragPayload`) → `McxBankDrag.ts` | ninguno |

### 3.3. Bloqueadas (cambios en curso; no se han tocado)

`WebUI/src/app/McxAppState.ts` 552 · `Source/Core/McxMultiBankManager.cpp` 432 · `Tests/McxPhase8MultiEngineTests.cpp` 393 ·
`Source/DSP/Core/McxEngineRegistry.cpp` 377 · `Source/DSP/FX/McxOutputAndFx.cpp` 365 · `Source/Plugin/PluginProcessor.cpp` 327 ·
`Tests/McxPhase10RackChassisTests.cpp` 307 · `Source/Wasm/WasmBridge.cpp` 300 · `WebUI/src/ui/McxSongDrawerViews.ts` 261 ·
`WebUI/src/styles/mcx-base.css` 256 · `WebUI/src/main.ts` 243 · `WebUI/src/ui/McxSongDrawer.ts` 238 ·
`WebUI/src/styles/mcx-bottom-drawers.css` 229 · `WebUI/src/app/McxMidiLearnWiring.ts` 206 ·
`WebUI/src/app/McxSessionHydrator.ts` 204 · `WebUI/src/app/McxSoundBankManager.ts` 201

Están fijados en `Scripts/line_limits_allowlist.txt` con un tope **exacto**: si alguno crece o encoge, el
gate falla y obliga a dividir o a cambiar el número de forma explícita. Las dos suites bloqueadas se dividirán con el
patrón `.inc`/`Sections.h` de §3.2 en cuanto se estabilicen.

### 3.4. Rutas con margen estrecho (conformes)

`vite.config.ts` 188 · `Scripts/registry_generator.js` 191 · `WebUI/index.html` 143 ·
`WebUI/public/wasm/mcx0xWorklet.js` 199 · i18n `en.ts`/`es.ts` 198/199 · `vitest.config.ts` 9.

La antigua hoja del raíl (725) ya está cortada: sus seis ficheros conformes se listan en §8.
Las dos suites ya cortadas (§9): `Tests/McxPhase6CoreInfraTests.cpp` 156 +
`McxPhase6CoreInfraTestsSections.inc` 180 · `Tests/McxPhase12SixtyFourPartsTests.cpp` 126 +
`McxPhase12SixtyFourPartsTestsSections.h` 210.

## 4. Mecánica de build (verificada, condiciona los cortes)

- **CTest:** `add_executable(<Name> Tests/<Name>.cpp)` + `add_test(NAME <Name> COMMAND <Name>)`. El target
  manda: un `.inc`/`.h` incluido por ese mismo `.cpp` no cambia el binario ni el registro.
  Precedentes ya en el repo: `McxSequencerExtTests.h` en `McxPhase7SequencerTests.cpp`,
  `McxRackExtTests.h` en `McxPhase10RackChassisTests.cpp`, y desde §9
  `McxPhase6CoreInfraTestsSections.inc` (splice dentro de `main()`) y
  `McxPhase12SixtyFourPartsTestsSections.h` (runner `inline` llamado desde `main()`).
- **Fuentes C++:** `DspSources.cmake` lista los `.cpp` **a mano** (no hay `file(GLOB)`), así que todo `.cpp`
  nuevo exige una línea ahí — fichero hoy con cambios en curso, de ahí el orden de prioridad.
- **vitest:** `include: ['WebUI/src/**/*.test.ts']` → una segunda suite `*.test.ts` se descubre sola y un
  helper `*Fixtures.ts` no se colecta.

## 5. Orden sugerido

Hecho: `mcx-bank-rail.css` (725, sin requisitos) → §8. Hecho: `Phase6` y `Phase12` → §9.

1. `McxBankLayout.ts` (450) y `McxBankRail.ts` (349), cubiertos por `McxBankLayout.test.ts`.
2. `McxBankInteractions.test.ts` (416) y `McxBankLayout.test.ts` (231).
3. C++ sin CMake: `McxBankLayout.h`, `McxHardwareDetectBridgeHelpers.h`.
4. C++ con CMake (`McxEngineControl`, `McxEngineSequencer`, `McxNativeMidiRouter`): coordinar con quien
   tenga `DspSources.cmake` / `CMakeLists.txt`.

## 6. Mantenimiento

- Todo fichero nuevo nace por debajo del límite: el allowlist es sólo para deuda preexistente, nunca
  para estrenar un fichero por encima.
- Si se supera con una costura real → banner `DEBT` con el corte + fila en §3.2.
- Si se supera ≤ 3 líneas sin costura → banner `EXCEPTION` + fila en §3.1.
- Formato del banner: `LÍMITE < 300 superado (AAAA-MM-DD). ESTADO: corte`. Sin cifras: se desfasan en
  cada edición; la medición vive en este documento.
- `npm run lint:lines` (y el gate de `build.bat`) deben estar en verde: es lo que evita que esto vuelva
  a pudrirse en silencio.
- Al estabilizarse un fichero bloqueado: anotarlo con banner o dividirlo, y **borrar su entrada** del
  allowlist (el gate falla si la entrada queda obsoleta).

## 7. Re-medición tras EOS/EIII (2026-11-28)

Medición repetida con `git ls-files` + recuento de líneas y con `npm run lint:lines` tras el corte EOS y
la reparación de números de muestra truncados:

| Ámbito | Antes | Ahora | Resultado |
|---|---:|---:|---|
| C++ `Source`/`Tests` ≥ 300 | 14 | 14 | Sin ficheros nuevos sobre el límite; `McxPhase8MultiEngineTests.cpp` sigue en 393 dentro del allowlist |
| Web ≥ 200 | 19 | 19 | Sin cambios; las tres excepciones y las 14 deudas conservan sus cifras |
| `npm run lint:lines` | OK | OK | `por encima: 33 · excepciones: 3 · deuda anotada: 14 · allowlist: 16 · errores: 0` |

Los ficheros nuevos del trabajo E-mu viven en `ABDShared`/`ABDNeuModMakr`, fuera del alcance de este
repositorio: `E3SampleNumberRepair.ts` tiene 114 líneas y su test 91, ambos por debajo de 200 aunque se
aplicara la regla web. `E3BankParser.ts` pasó de 400 a 451 líneas al conectar el reparador; sigue siendo
deuda **externa** (lector + mapeo + propagación de muestras en un solo módulo), con la reparación ya
extraída a su propio fichero. No se añade banner ni fila aquí porque la regla y el gate de este documento
no cubren otro repo. No se han refactorizado los 16 ficheros bloqueados ni ejecutado `build.bat full`.

## 8. Corte ejecutado: `mcx-bank-rail.css` (2026-11-28)

Primer pago de §3.2 y el caso sin requisitos. La hoja de 725 líneas se partió por los prefijos que ya
anunciaba su banner, pero **cuatro ficheros no bastan**: 725 / 4 = 181 líneas de media y no hay costura
en esos puntos, así que dos de los cuatro bloques —raíl (352 l.) y modal de renombrado (227 l.)— se
subdividieron por su costura interna. Resultado: seis ficheros, todos por debajo de 200.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/styles/mcx-bank-rail.css` | 96 | host, cabecera, barra de modos y lista del raíl |
| `WebUI/src/styles/mcx-bank-buttons.css` | 114 | `.mcx-bank-btn` + estados active/mute/solo, LED, drop target, motion/hover/forced-colors |
| `WebUI/src/styles/mcx-bank-item-parts.css` | 148 | letra, meta, flags, nombre, barra de actividad, botón añadir, pill de cabecera + renombrar, `pointer-events` |
| `WebUI/src/styles/mcx-rename-bank-dialog.css` | 147 | `<dialog>` de renombrado: caja, cabecera y campos del formulario |
| `WebUI/src/styles/mcx-rename-bank-actions.css` | 85 | pie/acciones del modal con sus estados de foco, motion, hover y forced-colors |
| `WebUI/src/styles/mcx-bank-popovers.css` | 144 | acciones de tira (`.mcx-strip-*`/`.mcx-unpin-*`), popovers (`.mcx-popover-*`/`.mcx-move-*`) y listas MIDI |

El corte fue mecánico (slices contiguos de línea, sin reescribir ningún selector), así que la cascada y
la especificidad no cambian: `mcx0x.css` importa los seis en el mismo orden en que estaban las reglas.
Al bajar del límite, `mcx-bank-rail.css` perdió el banner `DEUDA` y su fila de §3.2.

Verificado: `npm run lint:lines` → `por encima: 32 | excepciones: 3 | deuda anotada: 13 | allowlist: 16 |
errores: 0` (exit 0); no se perdió ni duplicó ninguna línea no vacía (711 comprobadas en orden); llaves
balanceadas y LF en los seis ficheros; `vite build` completo en verde, lo que prueba que la cadena de
`@import` resuelve. §7 es la medición **anterior** a este corte.

## 9. Corte ejecutado: suites Phase6 y Phase12 (2026-11-28)

Segundo pago de §3.2 con el patrón de §4: el `.cpp` sigue siendo el único fuente del target, así que
`add_executable`/`add_test`, el nombre del binario y el nombre en CTest no cambian. **CMake intacto.**

| Fichero | Líneas | Papel |
|---|---:|---|
| `Tests/McxPhase6CoreInfraTests.cpp` | 156 | bloques 1–4, `check`, `renderRmsL` y `main()` |
| `Tests/McxPhase6CoreInfraTestsSections.inc` | 180 | bloques 5–8, **splicados dentro de `main()`** con `#include` (sin guardas, a propósito) |
| `Tests/McxPhase12SixtyFourPartsTests.cpp` | 126 | T1–T3, `main()` y la llamada al runner |
| `Tests/McxPhase12SixtyFourPartsTestsSections.h` | 210 | `testT4`–`testT7` como `inline` + `runSixtyFourPartSections()` |

Detalle no obvio: `pumpAudio` vivía en el `.cpp` y T5 la usa, así que pasó al `.h` como `inline`
(`namespace abdmcx::test_phase12`) y el `.cpp` la importa con un `using`; T3 sigue llamándola sin cambios.
El `.h` incluye `<algorithm>` porque `pumpAudio` usa `std::min` y en el `.cpp` ese include viene después.

Verificación antes/después (misma salida de cada binario):

| Suite | Antes del corte | Después |
|---|---|---|
| `McxPhase6CoreInfraTests` | 23 passed / 0 failed (26 líneas de salida) | idéntico, `diff` vacío |
| `McxPhase12SixtyFourPartsTests` | 7/7 PASSED (9 líneas de salida) | idéntico, `diff` vacío |

`ctest -C Release -R "McxPhase6CoreInfraTests|McxPhase12SixtyFourPartsTests"` → **2/2 Passed** (tests #7 y
#13, 47,18 s y 48,13 s), exit 0. Banners `DEUDA` retirados de los dos `.cpp` y sus filas borradas de §3.2.

**Aviso de build:** `cmake --build build` completo **no** compila hoy, por trabajo en curso **ajeno a este
repo**: `ABDShared/Code/SynthEngines/Eos/EmuEosSoundEngine.cpp` (3× C2660 en `velocityLevelGain`,
`velocityPitchCents`, `velocityCutoffStops`) rompe `ABDShared_EosSynth` y con ello el relink de
`ABDMCX0X_Core`. Los dos targets de test se compilaron con `/p:BuildProjectReferences=false` contra el
`ABDMCX0X_Core.lib` vigente (09:52 de hoy): valida estos TU y su enlace, no la cadena completa.

## 9. Re-medición tras fidelidad EOS/EIII (2026-11-28)

Los helpers nuevos viven en `ABDShared`/`ABDNeuModMakr`, fuera del gate de este repositorio, así que se
midieron directamente. Ninguno supera el umbral correspondiente:

| Fichero | Líneas | Límite |
|---|---:|---:|
| `ABDShared/Code/SynthEngines/Eos/EmuEosZoneRules.h` / `.cpp` | 45 / 94 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosEnvelopeMap.h` / `.cpp` | 37 / 65 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosCordRouter.h` / `.cpp` | 48 / 58 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosSoundEngine.h` / `.cpp` | 174 / 260 | 300 |
| `ABDShared/Code/SynthEngines/Tests/EmuEosFidelityTests.cpp` | 145 | 300 |
| `ABDNeuModMakr/src/core/abdbank/emuEosBank.ts` | 111 | 200 |

`E3BankParser.ts` quedó en 453 líneas al propagar `velToFilterCents`; sigue siendo deuda externa ya
anotada en §7 (lector + mapeo + propagación de muestras), sin banner nuevo. El último `npm run lint:lines`
de la sesión dio `por encima: 30 | excepciones: 3 | deuda anotada: 11 | allowlist: 16 | errores: 0`: el
descenso frente a §8 viene de los cortes ajenos que seguían en curso, no de este incremento. No se han
tocado los 16 ficheros bloqueados ni ejecutado `build.bat full`.

