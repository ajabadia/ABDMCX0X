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
y `MidiLearn/*.json` (datos), `WebUI/abdbank/` (copia vendorizada de una app de terceros —`dexie`,
`jszip`, `file-saver` y su `src/`—, ignorada por git en `.gitignore:22` y con **0 ficheros rastreados**),
y los artefactos de build `build*/` (en la raíz), `WebUI/dist/`, `node_modules/`, más `.git/`,
`.codebase-memory/`, `.freebuff/` y `__pycache__/`.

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
no desciende en `WebUI/abdbank/` y salta los `*.gen.ts`. `build.bat` lo ejecuta como gate antes de compilar (si hay `python` en el PATH).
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

**23 ficheros**: 11 C++ y 12 web, todos los web dentro de `WebUI/src`. El resto del árbol está por
debajo del umbral (medido, §3.4) y por tanto no lleva banner.

| Estado | Nº |
|---|---:|
| Excepción aceptada (§3.1) | 3 |
| Deuda con corte definido (§3.2) | 4 |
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
| `Source/Plugin/McxNativeMidiRouter.h` | 381 | Clase única no plantillada, ~24 métodos inline (incl. `run()`): mover definiciones a `McxNativeMidiRouter.cpp` | alta del `.cpp` en `CMakeLists.txt` |
| `Source/Sequencer/McxEngineSequencer.cpp` | 375 | Transporte/reloj (`setSequencerPlaying`, `syncHostTransport`, `processSequencerAndClock`, getters, `seek/return`) → `McxEngineTransport.cpp`; quedan callbacks, init, escenas/song y mute cuantizado | +1 línea en `DspSources.cmake` |
| `Source/DSP/Core/McxEngineControl.cpp` | 330 | Routing de notas (`emitExternalNoteOn/Off`, `dispatchNoteOn/OffToOutputs`, `trigger*`, `release*`) → `McxEngineNotes.cpp`; quedan configuración global y slots de rack. No contiene CC/PB/AT | +1 línea en `DspSources.cmake` |
| `Source/Core/McxLibraryService.cpp` | 328 | Escritura y persistencia (`savePartPresetJson`, `saveMultiPresetJson`, `saveBankFile`, `engineBankSubfolder`) → `McxLibrarySave.cpp`; quedan el escaneo y el catálogo (`scanWorkingDir`, `scanPresetsFolder`, `scanModelsFolder`, favoritos, `findItemById`, `readCatalogBankBytes`) y el clasificador `inferSysexEngineKind`, que consume `McxLibraryBankScanner` | +1 línea en `DspSources.cmake` |

`McxLibraryService.cpp` entró aquí el 2026-12-01: era el único C++ sobre el límite sin anotar y **sin
cambios en curso**, así que no cabía en el allowlist (§6); se le puso banner `DEUDA` en la cabecera y las
328 líneas de la tabla lo incluyen.

### 3.3. Bloqueadas (cambios en curso; no se han tocado)

Revisado el 2026-11-30 y re-medido el 2026-12-01: **el lote multi-motor ya está commiteado en los siete C++/tests** (cargadores Akai
S56/S950/S3K/Z48, E-mu EOS/Emax, TR-808/909, MinMg, DAW state): `McxOutputAndFx.cpp`,
`McxPhase8MultiEngineTests.cpp` y `McxPhase10RackChassisTests.cpp` entraron en `6d7b065`, y
`McxMultiBankManager.cpp`, `PluginProcessor.cpp` y `WasmBridge.cpp` en `c3bb6f1`, ambos del 30-11. Sus
siete filas dan Δ = árbol−HEAD = 0, así que quedan anotables: el banner ya no pisa trabajo ajeno.
`McxEngineRegistry.cpp` era el último con cambios vivos —commiteado en `c3bb6f1` y ampliado después con
el slot AbyssMind—, y entró a HEAD en `6efb4e4` (377 → 381, +7/−3), así que su fila se remide a 381 y su
Δ = 0 ya no es la cifra heredada del 28-11 sino el valor real del árbol frente a HEAD.
Las nueve filas web se han vuelto a medir con el mismo criterio que las siete C++/tests —`wc -l` en el
árbol frente a `git show HEAD:<ruta> | wc -l`—: **ocho dan Δ = 0**, porque la ola de UI que acompaña al
lote (navbar, modal de acordes, tokens de modal) ya está en HEAD, y **`main.ts` da Δ = +2** (251 en el
árbol frente a 249 en HEAD, `+4/−2`): un diff sin commitear que añade los imports de `chord-modal.css` y
`control-sequencer-modal.css` y el cableado de `onOpenSysExInspector` y `onOpenMidiLearn`. Las cifras de
`Líneas` son el tamaño del **árbol de trabajo**, y la columna `Líneas en HEAD` repite la medición en HEAD
para que `Δ árbol−HEAD` sea siempre una resta de dos mediciones y no una cifra heredada.

| Fichero | Líneas | Líneas en HEAD | Δ árbol−HEAD | Último cambio | Qué lleva en curso |
|---|---:|---:|---|---|---|
| `WebUI/src/app/McxAppState.ts` | 552 | 552 | 0 | 28-11 13:20 | refs de navbar, modal de acordes e inspector SysEx, retirada del bank drawer; además imports de §11 |
| `Source/Core/McxMultiBankManager.cpp` | 432 | 432 | 0 | 28-11 00:46 | cargadores Akai S56/S950/S3K/Z48 (255 → 432) |
| `Tests/McxPhase8MultiEngineTests.cpp` | 393 | 393 | 0 | 28-11 09:22 | fixtures E-mu EOS y bancos de los motores nuevos |
| `Source/DSP/Core/McxEngineRegistry.cpp` | 381 | 381 | 0 | 28-11 00:04 | un vector de motores por familia (EOS, EMax, TR-808/909, digital, MinMg) |
| `Source/DSP/FX/McxOutputAndFx.cpp` | 365 | 365 | 0 | 26-11 13:30 | perfiles de reverb Akai (`setAkaiReverbUnit`) |
| `Source/Plugin/PluginProcessor.cpp` | 327 | 327 | 0 | 28-11 00:46 | helpers de bus/DAW state y los mismos cargadores Akai |
| `Tests/McxPhase10RackChassisTests.cpp` | 307 | 307 | 0 | 27-11 14:46 | ids de rack 84–92 (Z48, EB16) y `Count == 31` |
| `Source/Wasm/WasmBridge.cpp` | 300 | 300 | 0 | 28-11 00:46 | puente WASM de esos cargadores |
| `WebUI/src/ui/McxSongDrawerViews.ts` | 261 | 261 | 0 | 26-11 00:46 | botón de cierre del drawer de canción (una línea por otra) |
| `WebUI/src/styles/mcx-base.css` | 256 | 256 | 0 | 27-11 10:45 | tokens `--modal-*` |
| `WebUI/src/main.ts` | 251 | 249 | +2 | 01-12 18:52 (árbol, sin commit) | wiring de navbar/acordes y CSS de `ABDShared`; además imports de §11; el diff vivo añade inspector SysEx, MIDI learn y 2 CSS de modal |
| `WebUI/src/ui/McxSongDrawer.ts` | 238 | 238 | 0 | 26-11 00:46 | cierre con Esc y `setLcdLine2` |
| `WebUI/src/styles/mcx-bottom-drawers.css` | 229 | 229 | 0 | 27-11 09:26 | rediseño de `dialog.mcx-tone-dialog` |
| `WebUI/src/app/McxMidiLearnWiring.ts` | 206 | 206 | 0 | 27-11 10:47 | drag de diálogos de `ABDShared` y params de Perf XY |
| `WebUI/src/app/McxSessionHydrator.ts` | 204 | 204 | 0 | 28-11 13:19 | `userPresetsStore` al guardar presets; además imports de §11 |
| `WebUI/src/app/McxSoundBankManager.ts` | 201 | 201 | 0 | 27-11 12:44 | `bankProfile`, `compatibleEngines` y estado de catálogo |

Ocho de las nueve filas web están en HEAD y sin diff —para ellas `git diff --numstat HEAD` sale vacío—, así
que no hay trabajo ajeno que anotar: la ola de UI (navbar, modal de acordes, tokens de modal) está
commiteada, igual que los imports del corte §11 (`McxBankLayoutJson`/`Ops`/`Moves`) de `McxAppState.ts`,
`main.ts` y `McxSessionHydrator.ts`. La única fila viva es la de `main.ts`: su Δ = +2 es el diff sin
commitear descrito arriba, y su entrada del allowlist se ha fijado al tamaño actual (251, antes 243) para
que el gate la acepte mientras ese diff siga vivo.

Están fijados en `Scripts/line_limits_allowlist.txt` con un tope **exacto**: si alguno crece o encoge, el
gate falla y obliga a dividir o a cambiar el número de forma explícita. Con los siete C++/tests ya en
HEAD y sin diff, las siete entradas miden lo mismo en HEAD y en el árbol, así que un checkout limpio las
reproduce; `McxEngineRegistry.cpp` era la que no cuadraba —tope 377 con el árbol en 381— y su tope ya es
381, el mismo número que hoy dan HEAD y el árbol. Medido con `npm run lint:lines` (2026-12-01):
`por encima: 22 | excepciones: 3 | deuda anotada: 4 | allowlist: 15 | errores: 1`. El único error es
**ajeno a esta auditoría**: `WebUI/src/styles/mcx-bottom-drawers.css` mide **177** líneas en el árbol
frente a las 229 de HEAD —otra sesión lo ha dividido sin commitear—, así que su entrada del allowlist
(tope 229) quedó obsoleta, el gate pide borrarla y por eso `allowlist` cuenta 15 y no 16; la fila de la
tabla de arriba conserva a propósito la medición de 229. Las 22 no incluyen los 33 ficheros de
`WebUI/abdbank/`, excluido por vendorizado en §1. Al anotar o dividir los siete C++/tests
hay que borrar sus entradas del allowlist (§6). Las dos suites —`McxPhase8MultiEngineTests.cpp`
y `McxPhase10RackChassisTests.cpp`— ya están estables y se dividirán con el patrón `.inc`/`Sections.h` de
§3.2.

### 3.4. Rutas con margen estrecho (conformes)

`vite.config.ts` 188 · `Scripts/registry_generator.js` 191 · `WebUI/index.html` 143 ·
`WebUI/public/wasm/mcx0xWorklet.js` 199 · i18n `en.ts`/`es.ts` 198/199 · `vitest.config.ts` 9.

La antigua hoja del raíl (725) ya está cortada: sus siete ficheros conformes se listan en §8, y los tres
bloques que no eran del raíl viven ahora en `mcx-workspace.css` y `mcx-route-modal.css`.
Las dos suites ya cortadas (§9): `Tests/McxPhase6CoreInfraTests.cpp` 156 +
`McxPhase6CoreInfraTestsSections.inc` 180 · `Tests/McxPhase12SixtyFourPartsTests.cpp` 126 +
`McxPhase12SixtyFourPartsTestsSections.h` 211. La suite de layout ya cortada (§17):
`WebUI/src/ui/McxBankLayout.test.ts` 152 + `McxBankLayoutJson.test.ts` 50 +
`McxInstrumentRouteModalView.test.ts` 44. Y el raíl de bancos (§18):
`WebUI/src/ui/McxBankRail.ts` 172 + `McxBankRailRender.ts` 162 + `McxBankDrag.ts` 65.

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
- **Verificación de un corte C++ (2026-11-29):** se compila el **target real que consume** el header
  cortado, nunca el header suelto (no tiene `main` ni arrastra las dependencias del consumidor):
  `cmake --build build --config Release --target <target>` con la salida a un log fuera del repo, y se
  exige **exit 0** y que el `.obj` del TU afectado se haya regenerado después de la edición
  (`build/<target>.dir/Release/<TU>.obj`). Para este lote: `PluginEditor.cpp` (incluye
  `McxHardwareDetectBridgeHelpers.h`) → target `ABDMCX0X`; `McxEngine.cpp` y `McxEngineAllocation.cpp`
  (serializan el layout) → `ABDMCX0X_Core`. Si el fallo estuviera en una referencia de proyecto ajena,
  `-- /p:BuildProjectReferences=false` compila el TU sin arrastrar la librería rota, pero entonces el
  enlace no se verifica y el corte consta como «compila», no como «enlaza». El build completo se lanza
  aparte (`cmake --build build --config Release`, ALL_BUILD) y sólo cuando se quiere confirmar el árbol
  entero; un corte no se declara por él. (2026-11-29: el build completo ya pasa, ver §15.)

## 5. Orden sugerido

Hecho: `mcx-bank-rail.css` (725, sin requisitos) → §8. Hecho: `Phase6` y `Phase12` → §9.
Hecho: `McxBankLayout.ts` (450 → 181 + códec + mutaciones) → §11. Hecho: `McxBankLayout.h`
(303 → 181 + códec, sin CMake) → §14. Hecho: `McxHardwareDetectBridgeHelpers.h` (320 → 206 + tap
SysEx, sin CMake) → §15. Hecho: `McxBankLayout.test.ts` (227 → 152 + suites de JSON y puertos, sin
requisitos) → §17. Hecho: `McxBankRail.ts` (349 → 172 + render y drag, sin requisitos) → §18. Hecho:
`McxBankInteractions.test.ts` (417 → 164 + 174 + arnés compartido, sin requisitos) → §19. Hecho:
`mcx-soundbank-modal.css` (246 → 93 + 161, sin requisitos) → §20. Hecho: `McxStepStrip.ts` (216 → 144 +
handlers, sin requisitos) → §21.

1. C++ con CMake (`McxEngineControl`, `McxEngineSequencer`, `McxNativeMidiRouter`): coordinar con quien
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
subdividieron. El primer corte fue mecánico (slices contiguos de línea), y una revisión posterior reubicó
reglas por dueño real del DOM: el resultado son **siete** ficheros, todos por debajo de 200, y ningún
selector vive en dos de ellos.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/styles/mcx-bank-rail.css` | 130 | marco del raíl: host, cabecera, barra de modos con sus estados (pressed/hover/focus/forced-colors), lista, item grid y la guarda `pointer-events` de los controles |
| `WebUI/src/styles/mcx-bank-buttons.css` | 123 | botón de banco `.mcx-bank-btn` con active/mute/solo (y parciales), LED con pulso, botón «añadir banco», drop targets, motion/hover/forced-colors |
| `WebUI/src/styles/mcx-bank-item-parts.css` | 134 | contenido de la ranura (letra, meta, flags, nombre, barra de actividad) y su tira: hueco libre, acciones pin/mover/borrar y «añadir parte» |
| `WebUI/src/styles/mcx-bank-header.css` | 66 | controles del banco en la cabecera del mezclador: pill de banco activo, renombrar y «Desfijar banco», con hover/focus/motion |
| `WebUI/src/styles/mcx-rename-bank-dialog.css` | 147 | `<dialog>` de renombrado: caja, cabecera y cuerpo del formulario |
| `WebUI/src/styles/mcx-rename-bank-actions.css` | 84 | pie/acciones del modal con sus estados de foco, motion, hover y forced-colors |
| `WebUI/src/styles/mcx-bank-popovers.css` | 46 | popovers del mezclador: shell, cabecera, rejilla «mover a banco» y pie |

La revisión no solo movió bloques de sitio: corrigió costuras que partían un mismo control. Ahora cada
control completo vive en un fichero —`.mcx-bank-mode-btn` recuperó sus estados junto a su base (antes
estaban en `mcx-bank-buttons.css`) y `.mcx-bank-rename-btn` su `transition` junto a su base y su hover
(antes en `mcx-rename-bank-actions.css`)— y `.mcx-strip-*` se fue con el item al que pertenece, no con los
popovers.

Dos bloques no eran del raíl y salieron del corte para que ningún fichero mienta en su nombre:
`.mcx-panel-head-left` / `.mcx-panel-head-right` (layout genérico de cabecera) pasaron a
`mcx-workspace.css`, junto a `.mcx-panel-head-row`, y las listas de dispositivos MIDI reales
(`.mcx-midi-dev-*`, `.mcx-route-midi-*`, `.mcx-route-refresh-btn`) pasaron a `mcx-route-modal.css`, donde
viven el modal de routing y los ajustes que las usan. Dentro del corte, el botón «Desfijar banco» dejó los
popovers por el nuevo `mcx-bank-header.css`.

La cascada no cambia porque cada selector sigue apareciendo una sola vez: el inventario de selectores de
los siete ficheros más `mcx-workspace.css` y `mcx-route-modal.css` no encuentra **ninguno** repetido entre
ficheros y conserva todas las clases del corte original. `mcx0x.css` importa los siete en un bloque contiguo.
Al bajar del límite, `mcx-bank-rail.css` perdió el banner `DEUDA` y su fila de §3.2.

Verificado: `npm run lint:lines` → `por encima: 29 | excepciones: 3 | deuda anotada: 10 | allowlist: 16 |
errores: 0` (exit 0); `npm run build` (`vite build`) en verde en 23,13 s con el CSS emitido, lo que prueba
que la cadena de `@import` resuelve y que el CSS parsea; LF en los ficheros tocados. §7 es la medición
**anterior** a este corte; las cifras de gate que citaba el primer pase (32/3/13/16) eran las de
entonces.

## 9. Corte ejecutado: suites Phase6 y Phase12 (2026-11-28)

Segundo pago de §3.2 con el patrón de §4: el `.cpp` sigue siendo el único fuente del target, así que
`add_executable`/`add_test`, el nombre del binario y el nombre en CTest no cambian. **CMake intacto.**

| Fichero | Líneas | Papel |
|---|---:|---|
| `Tests/McxPhase6CoreInfraTests.cpp` | 156 | bloques 1–4, `check`, `renderRmsL` y `main()` |
| `Tests/McxPhase6CoreInfraTestsSections.inc` | 180 | bloques 5–8, **splicados dentro de `main()`** con `#include` (sin guardas, a propósito) |
| `Tests/McxPhase12SixtyFourPartsTests.cpp` | 126 | T1–T3, `main()` y la llamada al runner |
| `Tests/McxPhase12SixtyFourPartsTestsSections.h` | 211 | `testT4`–`testT7` como `inline` + `runSixtyFourPartSections()` |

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

**Aviso de build (corregido el 2026-11-29):** el aviso original decía que `cmake --build build` no
compilaba por los C2660 de `ABDShared/Code/SynthEngines/Eos/EmuEosSoundEngine.cpp`, ajenos a este repo.
Ese bloqueo ya no existe: `ABDShared_EosSynth` se reconstruye y `cmake --build build --config Release`
(ALL_BUILD) termina con exit 0, así que los dos targets de test se compilan y enlazan por la cadena
completa, sin `/p:BuildProjectReferences=false`.

Confirmación pedida antes de retirar los banners (repetida el 2026-11-29 con los binarios ya cortados):
`ctest --test-dir build -C Release -R "McxPhase6CoreInfraTests|McxPhase12SixtyFourPartsTests"` →
**2/2 Passed** (tests #7 y #14, 59,93 s y 60,54 s), exit 0, con los mismos nombres de target y de test que
antes del corte. Los banners `DEUDA` ya se habían retirado en el commit del corte, con las filas fuera de
§3.2; esta pasada sólo añade la evidencia de ejecución.

## 10. Re-medición tras fidelidad EOS/EIII (2026-11-28)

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

## 11. Corte ejecutado: `McxBankLayout.ts` (2026-11-28)

Tercer pago de §3.2. Las dos costuras que anunciaba el banner dieron **tres** módulos: sumar «códec +
mutaciones» dejaba un fichero de 215 líneas, por encima del límite, así que el arrastre con cascada se
separó del resto de mutaciones.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/ui/McxBankLayout.ts` | 182 | constantes, tipos, helpers de nombre de banco y mute/solo (getters y setters), constructores y consultas compartidas |
| `WebUI/src/ui/McxBankLayoutJson.ts` | 79 | `serializeBankLayoutJson` / `deserializeBankLayoutJson` (bancos, máscara de pines de 64 bits, mute/solo y nombres) |
| `WebUI/src/ui/McxBankLayoutOps.ts` | 120 | `addBank`, `addPartInFirstFreeSlot`, `deletePart`, pines y compactación de banco vacío |
| `WebUI/src/ui/McxBankLayoutMoves.ts` | 108 | `movePart` / `movePartToBank`: reordenación intrabancos, cascada y banco de desbordamiento |

Re-medición del 2026-11-30 tras la revisión de cabeceras: `Layout` 182 y `Json` 79 (una línea más cada uno
por el texto que ahora nombra a `Moves`), `Ops` 120 y `Moves` 108 sin cambios.

Sin ciclos: `Json` y `Ops` dependen de `Layout`, y `Moves` de los dos. `emptyRow` se exporta desde
`Layout` (lo usan los tres) y `isRowEmpty` / `compactRemovedBankMeta` desde `Ops` (los usan `Ops` y
`Moves`). Los cuerpos de función se movieron literalmente, sin reescribirlos, así que el comportamiento
es el mismo; `McxBankLayout.ts` baja de 450 a 181 y **pierde el banner `DEUDA`**, y su fila sale de §3.2.

Efecto previsto y explícito en el gate: al separar las importaciones, tres ficheros del allowlist cambian
de tamaño y sus topes se ajustaron a mano en el mismo diff — `McxAppState.ts` 558→**552** (los imports
compactados ocupan menos líneas), `main.ts` 242→**243** y `McxSessionHydrator.ts` 203→**204** (una línea
más por el import del códec). El tope exacto sigue sin admitir holgura.

Los tests se actualizaron **sin partirse**: `McxBankLayout.test.ts` (225) y `McxBankInteractions.test.ts`
importan ahora de los tres módulos; su división seguía siendo deuda de §3.2 entonces y se pagó después
(§17 y §19). No se tocó ningún fichero bloqueado ni C++, y no hay commits.

Verificado: `npx tsc --noEmit` exit 0; `vitest run` sobre las seis suites que consumen el módulo
(`McxBankLayout`, `McxBankInteractions`, `McxSongScenes64`, `McxQuantizedMuteController`,
`McxHistoryWiring`, `McxInstrumentRouteModal`) → **6 ficheros / 28 tests passed**, exit 0; `npm run
lint:lines` → `por encima: 29 | excepciones: 3 | deuda anotada: 10 | allowlist: 16 | errores: 0` (exit 0),
LF en los ficheros nuevos y modificados.

## 12. Re-medición tras destinos en tiempo real y matriz de cords (2026-11-28)

Nuevo helper POD y extensiones del motor/loader/emisor; todo sigue por debajo del umbral:

| Fichero | Líneas | Límite |
|---|---:|---:|
| `ABDShared/Code/SynthEngines/Eos/EmuEosRealtimeRouter.h` / `.cpp` | 39 / 41 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosSoundEngine.h` / `.cpp` | 183 / 287 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosSoundEngineParams.cpp` | 131 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosBankLoader.h` / `.cpp` | 50 / 215 | 300 |
| `ABDShared/Code/SynthEngines/Eos/EmuEosCordRouter.h` / `.cpp` | 140 / 92 | 300 |
| `ABDShared/Code/SynthEngines/Tests/EmuEosFidelityTests.cpp` | 219 | 300 |
| `ABDShared/Code/SynthEngines/Tests/EmuEosSoundEngineTests.cpp` | 119 | 300 |
| `ABDShared/Code/SynthEngines/Tests/EmuEosBankLoaderTests.cpp` | 148 | 300 |
| `ABDNeuModMakr/src/core/abdbank/emuEosBank.ts` | 183 | 200 |
| `ABDNeuModMakr/tests/emu_eos_bank_block.test.ts` | 137 | 200 |
| `ABDShared/tests/e3BankParser.test.ts` | 233 | 300 |

`E3BankParser.ts` pasó de 453 a 493 líneas al extraer `resolvePresetChain()` y exponer la cadena,
y con la fusión de links de §7.6 queda en **588**; sigue siendo deuda externa ya anotada en §7,
sin banner nuevo ni fichero bloqueado tocado. La copia vendor de `ABDNeuModMakr` quedó sincronizada
con el mismo hash SHA-256.

Verificado en su momento: tres targets EOS `ctest -C Debug` en verde, `tsx --test tests/emu_eos_bank_block.test.ts` 5/5,
`vitest run tests/e3BankParser.test.ts tests/e3SampleNumberRepair.test.ts` 10/10 y `npm run test:types:all`
limpio. La re-medición del pago posterior está en §13.

## 13. Re-medición tras matriz documentada y fusión de links (2026-11-28)

La ampliación de la matriz y de la fusión de presets enlazados no introduce ficheros nuevos y mantiene
todos los límites declarados en la tabla de §12 con las cifras actualizadas. `emuEosBank.ts` (183/200)
y `emu_eos_bank_block.test.ts` (137/200) deja holgura tras compactar sus aserciones en tablas; cualquier nueva fuente/destino debe
extraerse a un módulo de tablas antes de añadir más líneas. `E3BankParser.ts` (588) sigue siendo deuda
externa anotada; la copia vendor se sincronizó por hash SHA-256 tras el último cambio.

Verificado: `EmuEosFidelityTests` 47 checks, `EmuEosEngineTests` 21 checks, `EmuEosBankLoaderTests`
18/18, `emu_eos_bank_block.test.ts` 5/5, `e3BankParser.test.ts` 8/8 y `npm run test:types:all`
limpio. El guardián global `p2_tests_size_guard.test.ts` vuelve a estar en verde:
`ABDNeuModMakr/tests/` 32664/32664 líneas (exacto), 0 ficheros >= 500 y 0 >= 1000. La suite
`emu_eos_bank_block.test.ts` se comprimió de 176 a 137 líneas consolidando aserciones en tablas,
sin perder los 5 casos; el presupuesto no se subió ni se tocó el guardián. La vitest completa de
`ABDShared` quedó en 1028 passed / 1 skipped con 2 fallos en `Code/Scope/WebUI/tests/theme.test.js`
por cambios concurrentes en `Assets/styles/themes/*.css`, ajenos a este corte. No se han tocado
los 16 ficheros bloqueados ni ejecutado `build.bat full`.

## 14. Corte ejecutado: `McxBankLayout.h` (2026-11-28)

Cuarto pago de §3.2, y el primero sin requisitos de build: el códec JSON salió a un header propio, así que
no hay que tocar `CMakeLists.txt` ni `DspSources.cmake`.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `Source/DSP/Core/McxBankLayout.h` | 179 | estado del banco: tipos, `initDefault`, `sanitizeBankName`, mute/solo, búsqueda de banco, pines y `usedPartsMask` |
| `Source/DSP/Core/McxBankLayoutJson.h` | 151 | `appendJsonEscaped`, `serializeJson` y `deserializeJson` como definiciones `inline` de la struct |

Las firmas se quedan declaradas en la struct y el header nuevo las define fuera de ella (`inline`), de
modo que los cuerpos se movieron literalmente y el consumidor único (`McxEngine.h`) no cambia ni una
línea. `McxBankLayout.h` incluye `McxBankLayoutJson.h` **al final**, después de cerrar el namespace: al
revés habría ciclo, y el header del códec no compila suelto (lo avisa su propia cabecera). Sin CMake, sin
ciclo y sin cambios en las llamadas (`serializeJson`, `deserializeJson` y `appendJsonEscaped` siguen
colgando de `McxBankLayoutState`).

Al bajar de 300, el fichero pierde el banner `DEUDA` y su fila sale de §3.2; el gate pasa de
`29 | 3 | 10 | 16` a `28 | 3 | 9 | 16`. Re-medido el 2026-11-30: **179** líneas al quitar el
`#include "SynthCore/MiniJsonParser.h"`, heredado del códec que ya no vive aquí (su header lo incluye).

Verificado: `cmake --build build --config Release --target ABDMCX0X_Core` (exit 0, sin errores ni
warnings) — ese target compila `McxEngine.cpp` y `McxEngineAllocation.cpp`, que serializan y deserializan
el layout; `npm run lint:lines` → `por encima: 28 | excepciones: 3 | deuda anotada: 9 | allowlist: 16 |
errores: 0`, exit 0. No se tocó ningún fichero bloqueado ni se ha commiteado.

## 15. Corte ejecutado: `McxHardwareDetectBridgeHelpers.h` (2026-11-29)

Quinto pago de §3.2 y el segundo sin requisitos de build. El corte no necesita `.cpp` ni línea en CMake
porque todo el bloque ya eran definiciones `inline` en el header: basta con un header hermano que el
padre incluye.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `Source/Plugin/McxHardwareDetectBridgeHelpers.h` | 206 | contratos y despacho: resolución del directorio de contratos, `loadHardwareContracts`, `contractToVar`, `findMidiInputIndex`, `discoveredToVar`, catálogo y resultado de escaneo, `emitHardwareCatalog` y `handleHardwareDetectJsEvent` |
| `Source/Plugin/McxHardwareDetectSysExTrace.h` | 135 | marco hex (`parseHexFrame`, `toHexFrame`), `emitSysExTrace` con su antirrebote de 120 ms y 96 bytes, `SysExMonitor` (`open`/`close`/`handleIncomingMidiMessage`) y `sysExMonitor()` |

El header nuevo se incluye **antes** de las definiciones del padre y no hay ciclo: no conoce
`McxAudioProcessor` ni el despacho JS. `PluginEditor.cpp`, consumidor único, no cambia ni una línea.
`parseHexFrame` viajó con `toHexFrame` aunque sólo lo usaba el despacho: son el mismo par de conversión
y separarlos habría partido en dos ficheros una sola responsabilidad. `McxHardwareDetectBridgeHelpers.h`
baja de 320 a 206 y **pierde el banner `DEUDA`**; su fila sale de §3.2 y el gate pasa de
`28 | 3 | 9 | 16` a `27 | 3 | 8 | 16`. La cabecera del fichero nuevo es descriptiva, sin cifras ni
banner, como §14. Re-medido el 2026-11-30: **135** líneas al quitar un `#include <string>` que nadie usaba
(el módulo sólo maneja `juce::String`).

Verificado: `cmake --build build --config Release --target ABDMCX0X` (exit 0, sin errores ni warnings)
— ese target compila `PluginEditor.cpp` con el header partido y enlaza `ABDMCX0X_SharedCode.lib`;
`build/ABDMCX0X.dir/Release/PluginEditor.obj` quedó regenerado después del corte (07:11:46 frente a las
07:07 del cambio). La misma pasada reconstruyó `EmuEosSoundEngine.cpp` y `ABDShared_EosSynth.lib` sin
los C2660 que bloqueaban el build el 28-11, así que **el corte se validó con el árbol entero enlazando**,
no con `BuildProjectReferences=false`. El build completo (`cmake --build build --config Release`,
ALL_BUILD: plugin, `ABDMCX0X_Core`, demos y las 30 suites) también terminó con **exit 0** y cero líneas
`error`, así que el árbol ya no está roto por Eos; CTest no se ha ejecutado en esta ronda.
`npm run lint:lines` → `por encima: 27 | excepciones: 3 | deuda anotada: 8 | allowlist: 16 |
errores: 0`, exit 0. No se tocó ningún fichero bloqueado, ni CMake, ni
se ha commiteado.

## 16. Auditoría clean-room final y cierre del retardo S2000 (2026-11-29)

Cierre de los tres frentes del corte: EOS/E5B0 y EIII, filtro H-chip compartido con Emax, y motor
derivado L7A1045 de la S2000 integrado en el rack del host. No se han ejecutado `build.bat full`,
`git add`, `commit` ni `push`; ningún `.part` se ha renombrado y los 16 ficheros del allowlist
conservan su tope exacto.

### 16.1 Procedencia

- El oráculo y los puntos de medida siguen confinados a `...\Temp\opencode\eiii_oracle` y
  `...\Temp\opencode\s3000xl_oracle`. No se ha copiado al repo ningún byte, tabla, curva, preset,
  tap set, coeficiente, registro ni desensamblado de esos materiales.
- Las fuentes públicas (patente del H-chip, entrevista de Dave Rossum, MAME y Rosetta OS) se usaron
  sólo como procedencia/topología. Lo no medido se declara `sin medir` / `std::nullopt`, jamás `0`.
- El retardo declara `derived`, `measured: false` y `tolerance: "sin medir"`. La captura de hardware
  propio quedó excluida por decisión del usuario, así que no hay equivalencia numérica reclamada.
- Búsqueda de patrones prohibidos en los ficheros del corte (`0x`, `Q15`, `coeff`, `register`, `asm`,
  `65536`, `30 taps`, `tap set`): cero coincidencias, salvo la cabecera del motor que declara
  explícitamente que no contiene ese material.

### 16.2 Límites de línea

| Fichero | Líneas | Límite |
|---|---:|---:|
| `ABDShared/Code/DspEffects/DspAkaiS2000DelayEngine.h` | 222 | 300 |
| `ABDShared/Code/DspEffects/DspAkaiS2000DelayTests.cpp` | 174 | 300 |
| `ABDShared/Code/DspEffects/adapters/AkaiDerivedFxAdapters.h` | 222 | 300 |
| `ABDShared/Code/DspCore/DspEmaxHChipFilter.h` | 283 | 300 |
| `ABDShared/Components/MultiBusFxRack/multiBusFxRegistry.js` | 165 | 200 |
| `ABDShared/Components/FxFaceplates/fxCanonicalParams.js` | 27 | 200 |
| `ABDShared/tests/multiBusFxRackModal.test.js` | 199 | 200 |
| `Source/DSP/FX/McxRackSlot.h` | 233 | 300 |
| `Source/DSP/FX/McxRackChassis.h` | 147 | 300 |
| `Source/DSP/FX/McxRackChassis.cpp` | 253 | 300 |
| `Source/DSP/FX/McxRackChassisParams.cpp` | 255 | 300 |
| `Tests/McxAkaiS2000RackTests.cpp` | 128 | 300 |
| `WebUI/src/ui/McxRackColumnViews.ts` | 99 | 200 |

`fxFaceplateRegistry.js` quedó finalmente sin cambios (hash original `3CCCA171…`): los ocho parámetros
viven sólo en `fxCanonicalParams.js`, fuente única del descriptor. `npm run lint:lines` →
`por encima: 26 | excepciones: 3 | deuda anotada: 7 | allowlist: 16 | errores: 0`, exit 0. El
guardián `ABDNeuModMakr/tests/p2_tests_size_guard.test.ts` sigue en `32664/32664`, sin subir.

### 16.3 Sincronización vendor

Copias `ABDShared` → `ABDNeuModMakr/vendor/@abdsynths/shared` verificadas por SHA-256 (mismo hash a
ambos lados):

| Fichero | SHA-256 |
|---|---|
| `Code/SamplerFormats/E3BankParser.ts` | `E53AEB1EE8CE3D1835D472F53ECA22F02B16DF89A8463E0CA6D993F01C15A2A0` |
| `Contracts/akai_s3k_parameter_spec.json` | `5024F46920BE3B2072CC54D5B16182BA4CFC2018D6FA5DA92E6F3F31D6DC14E1` |
| `Components/MultiBusFxRack/multiBusFxRegistry.js` | `840A4681ACB51CEB55BBB29283CFB673821112AE8C877D338A6ABC01C118B757` |
| `Components/FxFaceplates/fxCanonicalParams.js` | `680C2EB861CD078AB47899C41CF7FBB1A035A3BB4857BA6195AF8E157E6DD9A9` |

El contrato incorpora ahora `catalogId: "akai_s2000_delay"`, `hostRackEngineId: 93` y el rango
reservado `90..93`; el picker compartido y el del host resuelven el id de rack propio.

### 16.4 Integración del S2000 en el rack

- `McxRackSlot.h`: `AkaiS2000Delay = 93`, nombre `Akai S2000 L7A1045 Delay`, algo
  `akai_s2000_delay` y `normalizeRackEngineType(93)`. `Count` permanece en `31`.
- `McxRackChassis.h/.cpp`: DSP propio en `SlotDsp`, `prepare`, `reset`, cola de 4 s y rama de
  `processSlot`. El motor recibe `mix = 1.0f` porque el chasis aplica `dryWetMix` al final.
- `McxRackChassisParams.cpp`: `time/scale/feedback/damping/rate/depth/mode/mix` → `p1..p6`, `mode`
  y `dryWetMix`, sin colisiones con `rate` de otros motores; cuatro presets derivados.
- `multiBusFxRegistry.js`: `akai_s2000_delay` con `fxId: 91` y `rackEngine: 93`; el descriptor
  canónico expone ocho mandos y el test de matriz comprueba el mapeo.
- `McxRackColumnViews.ts`: `eng` respeta `a.rackEngine`; `McxRackColumn.ts` ya priorizaba
  `chosen.rackEngine`, así que el id `93` llega al host desde cualquier picker.
- `Tests/McxAkaiS2000RackTests.cpp`: 19 checks de contrato, mapeo, cola a ~100 ms, finitud,
  actividad de cola y persistencia JSON.

### 16.5 Verificación

Ejecutables C++ (Debug, directos; CTest ya registra los targets EOS/Emax y el del S2000):

| Suite | Resultado |
|---|---|
| `ABDShared_EosEngine_Tests` | 21 checks, 0 fallos |
| `ABDShared_EosBankLoader_Tests` | 18 passed, 0 failed |
| `ABDShared_EosFidelity_Tests` | 47 checks, 0 fallos |
| `ABDShared_EmaxEngine_Tests` | 11 passed, 0 failed |
| `ABDShared_AkaiS2000Delay_Tests` | 17 checks, 0 fallos |
| `ABDShared_DspEffects_Tests` | 1824 comprobaciones, 0 fallos |
| `McxAkaiS2000RackTests` | 19 checks, 0 fallos |

Web: `ABDMCX0X npm test` 28 ficheros / 141 tests en verde; `npx tsc --noEmit -p tsconfig.json`
limpio; `ABDShared` `vitest run tests/multiBusFxRackModal.test.js` 9/9. La vitest completa de
`ABDShared` terminó con 1031 passed / 1 skipped y un timeout de 30 s en
`Code/MidiKeyboard/tests/host-strip-height.test.js` bajo carga paralela; ejecutado solo, ese fichero
pasa 20/20, así que no es una regresión del corte. Los dos fallos previos de
`Code/Scope/WebUI/tests/theme.test.js` por CSS concurrente no reaparecieron. `ABDNeuModMakr npm test`
(verify completo: typecheck de tests, security-grep, assets, i18n, suite TS y `check:head`) en verde.

Cobertura del grafo: `check_index_coverage` sobre 19 rutas de evidencia → `no_recorded_issue` en
todas, con `freshness: metadata_changed` (se leyeron las fuentes directamente y se reindexó). Las
4 rutas bajo `ABDNeuModMakr/vendor/` están excluidas del grafo por diseño; su sincronización se
acredita con los hashes de §16.3, no con el grafo. Señal best-effort, no prueba de completitud.

### 16.6 Entrega

Todos los cambios siguen sin commitear. La decisión de `commit`/PR queda en manos del usuario; no se
han ejecutado comandos que publiquen ni modifiquen el historial.

### 16.7 Incidencias de la suite completa revisadas después del cierre

- `ABDShared/Code/Scope/WebUI/tests/theme.test.js`: los dos fallos anteriores fueron una desincronización
  transitoria entre `Assets/styles/themes/*.css` y `Code/Scope/WebUI/src/theme.generated.css` mientras
  se regeneraban los temas. No se tocó ningún CSS canónico: el generado ya está alineado y es
  reproducible — `node Code/Scope/tools/generate_theme_css.mjs` deja el SHA-256 intacto
  (`9E479281207F3B0C541343761E406D90F5EAF494D1246B94A1DC87E3420B48BE`) y la suite pasa 4/4.
  Reforzar el test con reintentos se descartó porque debilitaría la guarda de deriva.
- `ABDShared/Code/MidiKeyboard/tests/host-strip-height.test.js`: el timeout de 30 s del test de
  descubrimiento se debió a contención de E/S en la suite completa, no a una regresión (aislado, el
  caso tarda 3.4 s y pasa). Se elevó el límite a 120 s con un comentario que documenta el motivo; el
  tope sigue siendo finito y el algoritmo y sus topes (60k ficheros, profundidad 8) no cambiaron.
  Verificación final: `npx vitest run` en `ABDShared` → 108 ficheros, 1032 passed / 1 skipped,
  0 fallos (antes: 1031 passed y 1 timeout).

## 17. Corte ejecutado: `McxBankLayout.test.ts` (2026-11-29)

Sexto pago de §3.2 y el primero de una suite web. Dos `describe` sobre las mismas importaciones no
dejaban margen para bajar de 200 sin partir el fichero, y vitest descubre cualquier `*.test.ts`, así que
la costura va por comportamiento: motor/pines por un lado, render de puertos y JSON de banco por otro.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/ui/McxBankLayout.test.ts` | 152 | motor 8x8 y pines: defaults de A/B, pares del top strip, alta de bancos con canales alternos, borrado con pines y compactación, cascada de `movePart` y aborto atómico por `overflow_blocked` |
| `WebUI/src/ui/McxBankLayoutJson.test.ts` | 50 | JSON de metadatos: nombres de banco, mute/solo, compactación al borrar un banco y respaldo de JSON legado |
| `WebUI/src/ui/McxInstrumentRouteModalView.test.ts` | 44 | render del modal de routing con puertos reales (INT/EXT/A+B, sin puertos inventados) |

Los ocho `it` se movieron literalmente: ni una aserción cambió de valor, y la suma sigue siendo 8 casos.
El fichero que baja del límite pierde su banner —el comentario de deuda pasa a ser descriptivo—, su fila
sale de §3.2 y el gate pasa de `27 | 3 | 8 | 16` a `26 | 3 | 7 | 16`. No hay imports nuevos en los
consumidores: las dos suites importan de los mismos módulos ya existentes (`McxBankLayout`, `Json`,
`Ops`, `Moves`), y `addBank` sigue viniendo de `Ops`.

Revisión del 2026-11-30: el segundo fichero se llamaba `McxBankLayoutPortsJson.test.ts` (85) y su nombre
no era el más claro porque mezclaba dos temas —el primer `it` no toca `McxBankLayout`, renderiza puertos
del modal de routing—, así que se partió en los dos ficheros con nombre de módulo de la tabla. Los 8 `it`
y las 79 aserciones son idénticos al fichero de 227 líneas previo al corte (cuerpos y títulos comparados
línea a línea), y la línea de verificación de abajo conserva el nombre antiguo porque es la foto de esa
ejecución.

Verificado: `npx vitest run` sobre las cinco suites afectadas → **5 ficheros / 22 tests passed**, exit 0
(`McxBankLayout` 6, `McxBankLayoutPortsJson` 2, `McxBankInteractions` 9, `McxSongScenes64` 3,
`McxHistoryWiring` 2); `npx tsc --noEmit` exit 0; `npm run lint:lines` → `por encima: 26 |
excepciones: 3 | deuda anotada: 7 | allowlist: 16 | errores: 0`, exit 0. Sin tocar los 16 bloqueados,
sin CMake y sin commit.

## 18. Corte ejecutado: `McxBankRail.ts` (2026-11-29)

Séptimo pago de §3.2 y el que cerraba la lista sin requisitos de build. La clase mezclaba tres cosas que
no se necesitan a la vez: el HTML del raíl, la máquina de estados de modo (edit/mute/solo, incluidas las
pulsaciones dobles que limpian solos y mutes de grupo) y el `drag & drop` de partes sobre bancos.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/ui/McxBankRail.ts` | 172 | clase `McxBankRail`: callbacks, modo y su restauración de foco, `render()` como una línea que delega, `updateActivity()` y el enrutado de click/dblclick/focusin/keydown del host |
| `WebUI/src/ui/McxBankRailRender.ts` | 162 | `renderBankRailHtml()`: cabecera con Q·BAR y contador, barra de modos (con `tabindex` alternativo si no hay `focusgroup` nativo), botones A..H con flags S/M, silenciado por solo y mute encolado, más el botón de añadir banco |
| `WebUI/src/ui/McxBankDrag.ts` | 65 | payload en vuelo de una parte (`setActivePartDrag`, `hasActivePartDrag`, `readPartDragPayload`) y `bindBankRailDrag()` con los listeners dragover/dragleave/drop y el banco destino |

El corte no cambia el DOM emitido ni el orden de los listeners: `render()` guarda `lastLayout`/`lastParts`,
calcula el estado de Q·BAR y de mutes encolados y asigna el `innerHTML` que devuelve la función pura, que
recibe el modo como parámetro en vez de leerlo del `this`. Los helpers de drag se movieron completos, y su
único consumidor externo —`McxMixerConsole.ts`, que los usaba para arrastrar tiras— pasa a importarlos de
`./McxBankDrag`; `McxBankRail.ts` no reexporta nada para que no haya dos puertas al mismo estado. La única
flecha de vuelta es `import type { McxBankRailMode }` desde el módulo de render, que TypeScript borra y no
deja ciclo en tiempo de ejecución.

Ninguna suite cambió: `McxBankInteractions.test.ts` y `McxSongScenes64.test.ts` siguen construyendo la
clase desde `./McxBankRail`, y las aserciones sobre `[data-bank-mode]`, `[data-bank-idx]` y `[data-bank-add]`
miran el mismo marcado, ahora generado en otro fichero. Al bajar de 200, el raíl pierde su banner —el
comentario pasa a describir el fichero— y su fila sale de §3.2; el gate pasa de `26 | 3 | 7 | 16` a
`25 | 3 | 6 | 16`.

Verificado: `npx vitest run` completo → **29 ficheros / 141 tests passed**, exit 0 (incluye
`McxBankInteractions` 9 y `McxSongScenes64` 3); `npx tsc --noEmit` exit 0; `npm run lint:lines` →
`por encima: 25 | excepciones: 3 | deuda anotada: 6 | allowlist: 16 | errores: 0`, exit 0. Sin tocar los
16 bloqueados, sin CMake y sin commit.

## 19. Corte ejecutado: `McxBankInteractions.test.ts` (2026-11-30)

Octavo pago de §3.2 y el mayor que quedaba sin requisitos de build. La suite metía nueve casos de
integración del mezclador en un fichero con el arnés repetido en cada uno: `createBridgeMock()` para el
puente y `mountMixerHarness()` para montar `McxAppState`, el raíl, la tira de pads y los nodos del DOM. El
corte separa el arnés —que vitest no colecciona, porque solo descubre `*.test.ts`— y parte los casos por
sujeto.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/ui/McxBankInteractionsFixtures.ts` | 99 | `createBridgeMock()`, `resetMixerState()` (DOM, `localStorage` y locale, antes repetido en el `beforeEach`) y `mountMixerHarness()` con el estado, el raíl, la tira y los nodos del mezclador |
| `WebUI/src/ui/McxBankInteractions.test.ts` | 164 | raíl, pines y mute en vivo: A→B→A→B, alta de Banco C, mute de grupo y su 2.º clic de limpieza, Fijar/Desfijar y estabilidad de `applyRemoteState` (5 casos) |
| `WebUI/src/ui/McxStepStripSoloAndRename.test.ts` | 174 | tira de pads y solo jerárquico: PART SOLO, matriz de 6 modos, jerarquía DAW de 2 niveles y modal de renombrado (4 casos) |

Los nueve `it` se movieron literalmente: títulos y **134 aserciones** idénticos al fichero de 417 líneas
(conjuntos de aserciones comparados, y los cuerpos con `diff` vacío). El único cambio de orden es el caso
de PART SOLO, que pasa a abrir la segunda suite por sujeto (antes iba quinto). `beforeEach(resetMixerState)`
sustituye las tres líneas que cada suite repetía (`innerHTML`, `localStorage.clear()` y `setLocale('es')`),
con el mismo efecto.

Al bajar de 200, el fichero pierde el banner `DEUDA` y su fila sale de §3.2; el gate pasa de
`25 | 3 | 6 | 16` a `24 | 3 | 5 | 16`, porque los dos ficheros nuevos y el arnés nacen por debajo del
límite y no entran en el recuento. Se ajusta también el total de §3 (25 → 24 ficheros, 15 → 14 web).

Verificado: `npx vitest run` sobre las dos suites → **2 ficheros / 9 tests passed**, exit 0;
`npx tsc --noEmit` exit 0; `npm run lint:lines` → `por encima: 24 | excepciones: 3 | deuda anotada: 5 |
allowlist: 16 | errores: 0`, exit 0. Sin tocar los 16 bloqueados, sin CMake y sin commit.

## 20. Corte ejecutado: `mcx-soundbank-modal.css` (2026-11-30)

Noveno pago de §3.2 y el único de los dos que quedaban sin requisitos de build cuya costura ya estaba
marcada en el propio fichero: la mitad superior era la barra selectora de rompler (`.mcx-rompler-*`) y la
inferior la modal nativa de SoundBank (`dialog.mcx-soundbank-*`). Ninguna usa tokens, clases ni reglas de
la otra, así que el corte no necesitó reordenar nada dentro de cada sección.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/styles/mcx-rompler-bar.css` | 93 | barra selectora: `.mcx-rompler-picker-bar` con sus grupos, etiqueta, botón de banco con texto truncado y `select` de instrumento con hover/focus |
| `WebUI/src/styles/mcx-soundbank-modal.css` | 161 | modal: `dialog.mcx-soundbank-dialog` y su `::backdrop`, shell, cabecera, cuerpo, rejilla de tarjetas con `is-active`/`is-loading`, etiqueta de banco activo y pie |

El movimiento es literal: el cuerpo de las dos secciones, comparado como multiconjunto de líneas no vacías
contra el fichero de 246 líneas, es idéntico; sólo cambian las dos cabeceras. En `mcx0x.css` se añade
`@import './mcx-rompler-bar.css';` **inmediatamente antes** de la importación del modal —que se conserva—
para que la cascada emitida mantenga el orden que tenía el fichero único. La cascada tampoco gana
duplicados: al no repetirse ninguna línea, ningún selector aparece en los dos ficheros.

Verificado: `npm run build` (`vite build`, exit 0 en 14,27 s, 463 módulos) emite
`WebUI/dist/assets/index.css` (518,47 kB, 76,79 kB gzip) con las **25 clases** `.mcx-rompler-*` y
`.mcx-soundbank-*` de las dos fuentes presentes y el mismo número de apariciones por regla
(`mcx-rompler-picker-bar` 1, `mcx-rompler-inst-select` 3, `mcx-soundbank-dialog` 4, `mcx-soundbank-card`
9), lo que prueba que la cadena de `@import` resuelve y que el CSS parsea. Al bajar de 200, el modal pierde
su banner `DEUDA` y su fila sale de §3.2; el gate pasa de `24 | 3 | 5 | 16` a `23 | 3 | 4 | 16` porque
`mcx-rompler-bar.css` nace por debajo del límite y no entra en el recuento. Se ajusta el total de §3
(24 → 23 ficheros, 14 → 13 web). `npm run lint:lines` → `por encima: 23 | excepciones: 3 | deuda anotada: 4 |
allowlist: 16 | errores: 0`, exit 0. Sin tocar los 16 bloqueados y sin commit.

## 21. Corte ejecutado: `McxStepStrip.ts` (2026-11-30)

Décimo pago de §3.2 y el último que quedaba sin requisitos de build. La clase monta la tira de 16 pads y
refresca sus estados, pero además atendía los tres gestos que no son pintar: cambio de modo, click de pad
(selección, mute, solo y grabación TR-REC) y click de etiqueta (siguiente bombo, ciclo de portamento, foco
de parte). Los tres leen estado privado de la clase —`strip`, `bridge`, `cbs`, `partPorta`, nota de bombo y
pitch activos— y vuelven a entrar por `refresh()`, así que el corte les pasa un contexto explícito en vez
de duplicar ese estado.

| Fichero | Líneas | Contenido |
|---|---:|---|
| `WebUI/src/ui/McxStepStrip.ts` | 144 | clase `McxStepStrip`: modos del strip, `refresh()` de los 16 pads, `handlerContext()` y los setters de bombo/pitch/portamento/transporte |
| `WebUI/src/ui/McxStepStripHandlers.ts` | 110 | `McxStepStripHandlerContext` y `handleModeChange()`, `handlePadClick()`, `handlePadLabelClick()` con sus mismos mensajes LCD y llamadas al puente |

El contexto (`handlerContext()`) expone `strip`, `bridge`, `cbs` y `partPorta` tal cual y los dos valores
mutables por funciones (`getSelectedDrumNote`, `getActivePitch`, `setActiveDrumNote`) más `refresh()`; se
construye en cada gesto, así que los cierres de `StepButtonStrip` siguen leyendo el estado vivo. Los tres
cuerpos se movieron literales: comparados los literales de cadena del bloque de HEAD con los del módulo
nuevo, los 32 de comillas simples y 12 de plantilla son idénticos salvo los dos mensajes melódicos de
`handleModeChange`, que leen una sola vez `activePitch` (desde `getActivePitch()`) en lugar de dos veces
`this.activePitch` —mismo valor, sin repintado entre ambas lecturas—. `McxStepStrip.ts` deja de importar
`DRUM_INSTRUMENTS`, `getDrumInstrument`, `midiToNoteName`, `toggleTrRecStep` y `formatSlotLabel`, que sólo
usaban los handlers; `McxStepStripHandlers.ts` importa los tipos de `McxStepStrip` con `import type` para
no crear ciclo en tiempo de ejecución.

Al bajar de 200, la tira pierde su banner `DEUDA` y su fila sale de §3.2; el total de §3 baja de 23 a 22
ficheros (13 → 12 web) y la deuda de 4 a 3, porque `McxStepStripHandlers.ts` nace por debajo del límite y
no entra en el recuento. Verificado: `npx tsc --noEmit` exit 0; `npx vitest run
WebUI/src/ui/McxStepStripSoloAndRename.test.ts` → **4 tests passed**, exit 0 (los mismos casos de la tira
y el solo que usan los tres gestos). `npm run lint:lines` da `por encima: 22 | excepciones: 3 | deuda
anotada: 3 | allowlist: 15 | errores: 1`, exit 1: el único error es ajeno a este corte —
`Source/DSP/Core/McxEngineRegistry.cpp` (bloqueado en §3.3) mide 381 líneas en el árbol frente a las 377
de HEAD y a ese tope exacto del allowlist, así que el gate falla por ese fichero y no por el corte; no se
toca su entrada del allowlist. Sin tocar los 16 bloqueados y sin commit. **Medición de entonces:** su tope
(377) ya es 381 desde `6efb4e4` y el gate está en verde a día de hoy —`23 | 3 | 4 | 16 | 0`, §3.3—; la
cifra se conserva como registro del estado previo, no como estado actual.

## 22. Estado de CTest y del registro de motores (2026-12-01)

Apartado de **medición**, escrito al cerrar la reparación de los T1 de `Tr808SoundEngineTests` y
`TrDrumsSoundEngineTests`. No se ha tocado §16, ni `Source/`, ni `CMakeLists.txt`; no se ha ejecutado
`git add`, `commit` ni `push`. HEAD al medir: `0e6f1d1` (*tools(sp12): exporta las 11 regiones originales
de ROM a WAV y documenta el mapa*).

### 22.1 CTest ejecutado hoy

```bash
ctest --test-dir build_headless_clean -C Release -R "^(McxPhase5Tests|McxPhase6CoreInfraTests|McxPhase7SequencerTests|McxPhase9SongScenesTests|McxPhase12SixtyFourPartsTests|Tr808SoundEngineTests|TrDrumsSoundEngineTests)$" --output-on-failure
```

**7/7 Passed, exit 0, 249,98 s.** Los binarios de `build_headless_clean/Release` estaban regenerados
después del último cambio de fuente (los dos TR, a las 11:45 del mismo día; Phase7, a las 09:55).

| Suite | Test # | Resultado | Tiempo |
|---|---:|---|---:|
| `McxPhase5Tests` | 6 | Passed | 17,55 s |
| `McxPhase6CoreInfraTests` | 7 | Passed | 58,84 s |
| `McxPhase7SequencerTests` | 8 | Passed | 73,98 s |
| `McxPhase9SongScenesTests` | 10 | Passed | 42,54 s |
| `McxPhase12SixtyFourPartsTests` | 14 | Passed | 48,90 s |
| `Tr808SoundEngineTests` | 18 | Passed | 3,53 s |
| `TrDrumsSoundEngineTests` | 20 | Passed | 4,62 s |

El resto de la suite (22 tests sobre esta misma build limpia) ya había pasado el mismo día; este apartado
sólo refresca las cinco fases y los dos TR del encargo, no repite la corrida completa.

### 22.2 Phase7: el 0xC00000FD de T5 es tamaño de marco, medido

El binario del build de plugin (`build/Release/McxPhase7SequencerTests.exe`, compilado el 30-11 a las
15:19, anterior al árbol actual) da `12 passed, 0 failed`, exit 0. Las cinco copias disponibles
—`build_headless_clean` Release y Debug, `build` Release y Debug, `build_headless` Release— dieron 12/12
con exit 0, más cinco ejecuciones consecutivas del Release nuevo, y la suite completa de hoy lo contó como
test #8 en verde.

La causa del `0xC00000FD` está medida y **no es una recursión: es el tamaño de marco**. Sonda CMake
temporal (ya borrada) para `sizeof`, y contadores de pila del depurador sobre el build Debug que recorre la
cadena de T5:

| Medida | Valor |
|---|---:|
| `sizeof(McxEngine)` | **226.584 B** (Debug; 224.824 B en Release) |
| Marco de T5 con el motor en pila | **304.604 B** |
| Pila mínima que necesita T5 con el motor en pila | **388 KiB** |
| Pila mínima que necesita T5 con el motor en heap | **208 KiB** |
| Mayor petición de pila del binario (Release, 2026-12-01) | **3.440 B** |
| Peticiones de pila > 100 KB en el binario | **0** |

Las tres primeras filas explican el desbordamiento sin necesidad de frames de volcado: la cadena de T5 no
repite llamadas, pero su marco —304.604 B, con un `McxEngine` de 226.584 B dentro— más sus llamados pide
**388 KiB** de pila; con el motor movido al heap, el mismo caso baja a **208 KiB**. Las dos últimas filas
miden el binario **después** de mover los ocho motores al heap (2026-12-01): `dumpbin /disasm` sobre el
Release recorre todas las `sub rsp, imm` del ejecutable y la mayor es **3.440 B**, sin ninguna por encima de
100 KB. Antes de ese cambio `main()` reservaba **1,917 MiB** de una vez porque alojaba los siete `McxEngine`
restantes en pila —con los 1 MiB por defecto de Windows no cabía ni su propio marco y el desbordamiento no
requería llegar a T5—, y eso es lo que justificó el `/STACK:4194304` que el target llevaba en
`CMakeLists.txt:174`: retirado el 2026-12-01, el target enlaza con el 1 MiB por defecto.

Queda además descartado por inspección:

- **Recursión:** ningún `.cpp` de `Source/Sequencer/` ni de `Source/DSP/Core/McxEngine*.cpp` es
autorrecursivo ni forma ciclo. La cadena de T5 (`setPartSwing50to75` → `stepSingleTick` →
`releasePartActiveNotes` / `swapDirtyBuffers` / `processBlock`, en
`Source/Sequencer/McxPatternSequencerPlayback.cpp`) y los ganchos de `McxEngineSequencer.cpp`
(`seqOnNoteOn/Off/Motion/BarBoundary`, `applySceneStateNow`, `setSequencerPlaying`) no vuelven a entrar
en sí mismos; `releasePartNoteOff` (`Source/DSP/Core/McxEngineControl.cpp:183`) termina en
`dispatchNoteOffToOutputs`.
- **Array desbocado:** las piezas mayores de la cadena son `McxMidiOutQueue<1024>` (41 088 B) y
`PartPattern` (36 100 B); el peso lo pone el `McxEngine` completo por valor (226.584 B), no un búfer
suelto.

En el árbol de trabajo los **ocho** motores van al heap con `std::make_unique<McxEngine>()` —T5 y los siete
bloques restantes, cada uno seguido de `McxEngine& e = *engineOwner;` para no tocar ninguna aserción—: es la
variante de **208 KiB**, y con ella la suite dio `12 passed, 0 failed`, exit 0 en Debug y en Release. El
margen se comprobó sobre copias del binario con `editbin /STACK`: **1 MiB** en ambos perfiles y **512 KiB** en
Release, 12/12 en las tres. Con la causa medida, el volcado con frames que pedía la versión anterior de este
apartado ya no hace falta para cerrarlo.

### 22.3 Los T1 de TR: capacidad 32 frente a la aserción de 16

El cambio de capacidad tiene fichero, línea y commit:

| Qué | Dónde | Commit |
|---|---|---|
| `kMaxEngineTypes` 12 → 32 | `Source/DSP/Core/McxEngineRegistry.h:82` (línea 71 en el commit) | `c3bb6f1` — *Cablear el motor EOS en el host MCX0X (ficheros de deuda pinneada)*, 2026-11-30 00:23 |

Ese commit subió la capacidad porque el catálogo ya no cabía en 16: registra 19 motores y los tres últimos
van con índice explícito —`kAkaiZ48TypeIndex = 16`, `kEosTypeIndex = 17`, `kRolandS7xxTypeIndex = 18`—,
y `McxEngineRegistry::registerEngineType()` rechaza **sin avisar** cualquier
`requestedIndex >= kMaxEngineTypes` (`Source/DSP/Core/McxEngineRegistry.cpp:256`). Con 16, las tres
llamadas de `McxEngineRegistry.cpp:158-160` devuelven `-1`: el Z48, el EOS y el S7xx desaparecen del
registro, `getTypeDescriptor(17/18)` devuelve `{}` y las ramas de `Source/Core/McxMultiBankManager.cpp:182`
y `:215` quedan muertas. **Revertir la capacidad a 16 es la opción incorrecta**, aunque deje los tests en
verde.

La aserción tampoco era la causa de un rojo, y conviene dejarlo escrito porque el diagnóstico contrario
circula: en HEAD los dos T1 afirman `kMaxEngineTypes >= 16` (`Tests/Tr808SoundEngineTests.cpp:75` y
`Tests/TrDrumsSoundEngineTests.cpp:78`) y 32 lo cumple, así que **los T1 no fallaban por 32 frente a 16**.
Lo que había era una aserción desfasada desde `f8e4880` (8 → 12) y `c3bb6f1` (12 → 32), e incapaz de
detectar el fallo peligroso: con capacidad 16 habría seguido en verde mientras el registro perdía tres
motores en silencio.

Corrección aplicada en el árbol de trabajo, **sin commitear**: la aserción se deriva del catálogo en vez
de un literal, `constexpr int kDeclaredEngineTypes = R::kRolandS7xxTypeIndex + 1`, y añade la prueba de que
el último slot declarado existe de verdad (`getTypeDescriptor(R::kRolandS7xxTypeIndex).typeId != nullptr`),
que es justo lo que habría cazado el escenario de capacidad 16.

| Fichero | Líneas | Qué afirma ahora | Resultado |
|---|---:|---|---|
| `Tests/Tr808SoundEngineTests.cpp` | 210 | la capacidad cubre el catálogo, el slot 18 está registrado, TR-808 en 9 con 64 instancias | 8/8, exit 0 |
| `Tests/TrDrumsSoundEngineTests.cpp` | 255 | ídem y 808/909/digital en 9/10/11 | 10/10, exit 0 |

`ctest -R "^(Tr808SoundEngineTests|TrDrumsSoundEngineTests)$" -C Release` → **2/2 Passed**, exit 0
(3,53 s y 4,62 s en la corrida de §22.1). Los dos ficheros siguen por debajo de 300 y ninguno está en el
allowlist, así que el gate no cambia por este apartado.

El mismo patrón se aplicó el 2026-12-01 a los dos T1 restantes que tocaban la capacidad:
`Tests/MinMgSoundEngineTests.cpp` conservaba el literal `kMaxEngineTypes >= 16` (pasa con 32, pero ya no
afirmaba nada) y `Tests/AbyssMindSoundEngineTests.cpp` **no comprobaba la capacidad en absoluto**. Los dos
derivan ahora `kDeclaredEngineTypes = R::kRolandS7xxTypeIndex + 1`, exigen `kMaxEngineTypes` y
`getTypeCount()` ≥ ese valor y que el descriptor del slot 18 exista, así que bajar la capacidad a 16 vuelve
a fallar en los cuatro T1. Resultado: `MinMgSoundEngineTests` **9/9** y `AbyssMindSoundEngineTests` **8/8**,
exit 0; siguen por debajo de 300 (210 y 297) y sin entrada en el allowlist.

### 22.4 Deuda que queda anotada

- Gate de límites, re-medido al cerrar este apartado (2026-12-01): `por encima: 23 | excepciones: 3 |
  deuda anotada: 4 | allowlist: 16 | errores: 0`, exit 0. Los 35 errores de la medición anterior tenían
  tres causas, ninguna de este apartado: `WebUI/abdbank/` es una copia vendorizada que el gate ya excluye
  (§1), `Source/Core/McxLibraryService.cpp` lleva banner `DEUDA` con fila en §3.2, y `WebUI/src/main.ts`
  tiene su tope de allowlist fijado en 251 (§3.3).

### 22.5 Archivos modificados y estado

`git status`: `M Tests/Tr808SoundEngineTests.cpp`, `M Tests/TrDrumsSoundEngineTests.cpp` (`+18/−6` entre
los dos) y `?? build_headless_clean/`. Sin `git add`, sin `commit` y sin `push`; §16 y el resto del
documento quedan intactos.
