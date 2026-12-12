# PLAN DE DESARROLLO E INTEGRACIÓN: MOTORES PROCEDURALES TR-808 Y TR-909 EN ABDMCX0X

> **Documento de Especificación y Guía Normativa de Implementación**  
> **Fecha:** Noviembre 2026  
> **Estado:** Aprobado para desarrollo clean-room por rebanadas verticales  
> **Normativa de Referencia:** `Docs/GUIA_INTEGRACION_MULTIMOTOR.md` y `ABDShared/Docs/integration/SYNTH_ENGINE_INTEGRATION_GUIDE.md`

---

## 1. Resumen Ejecutivo y Veredicto de Viabilidad

El análisis de viabilidad realizado sobre el repositorio de archivo de ReBirth concluye:

| Ámbito | Veredicto | Decisión de Ingeniería |
| :--- | :--- | :--- |
| **Síntesis Procedural** | **Apto (Clean-room)** | Se implementa un núcleo procedural C++20 desde cero basado en las leyes acústicas y electrónicas clásicas de los circuitos analógicos. |
| **Integración `ISoundEngine`** | **Apto** | Encaja perfectamente como motores rítmicos (`supportsDrumMode() == true`) registrados en `McxEngineRegistry`. |
| **Archivos `.rbm` y código ReBirth** | **Descartado (No portar)** | ReBirth RB-338 y sus assets son © Reason Studios (Propellerhead). El código C++ original se descarta por completo para evitar riesgos de propiedad intelectual. Muestras PCM no se usarán. |
| **WASM y VST3** | **Apto** | Mismo pipeline y patrón de compilación que `tb303_synth` y `mcs48_synth`. |
| **Índices en el Catálogo** | **Apto** | Se asignan `tr808_synth` (índice 9) y `tr909_synth` (índice 10) dentro de `kMaxEngineTypes = 12`, preservando la compatibilidad con proyectos existentes. **Cifra histórica:** hoy `kMaxEngineTypes = 32` (`Source/DSP/Core/McxEngineRegistry.h`) y los índices 9 y 10 no han cambiado. |

---

## 2. Arquitectura DSP y Cumplimiento de Tiempo Real (RT-Safety)

Siguiendo el estándar de la suite ABDSynths (`Docs/GUIA_INTEGRACION_MULTIMOTOR.md`), el núcleo de síntesis debe honrar las siguientes reglas obligatorias de audio en tiempo real:

### 2.1 Cero Asignaciones Dinámicas y Cero Mutex
- En `noteOn()`, `noteOff()` y `renderBlock()` está **terminantemente prohibido** llamar a `new`, `malloc`, `std::make_unique` o redimensionar vectores (`push_back`).
- Todos los buffers de trabajo (*scratch buffers*) y estados de voz se dimensionan y asignan en `prepare(sampleRate, maxBlockSize)`.

### 2.2 Eficiencia DSP y Supresión de Funciones Lentas
Para evitar saturar la CPU con 11 canales activos en múltiples partes:
1. **Bombos y Toms (Oscilador en T Doble / Puente T)**:
   - **Prohibido** usar `std::sin()` o `std::exp()` muestra a muestra.
   - Se emplea un **resonador digital de 2º orden en auto-oscilación** (filtro biquad o State-Variable Filter resonante). La señal senoidal amortiguada se genera con **una sola multiplicación y una suma por muestra**, proporcionando una caída exponencial natural idéntica al circuito físico analógico con un coste de CPU prácticamente nulo.
2. **Generador de Ruido (Cajas, Platillos y Maracas)**:
   - Se utiliza un generador pseudoaleatorio de enteros **Xorshift32** determinista por instancia (3 operaciones XOR/shift de 1 ciclo de reloj), garantizando bounces y exports idénticos bit a bit.
3. **Platillos y Hi-Hats TR-808**:
   - Banco de 6 osciladores de onda cuadrada desfasados y no armónicos (frecuencias clásicas de la 808: ~240, ~320, ~420, ~540, ~700 y ~840 Hz) procesados por un filtro paso banda y paso alto con envolvente VCA.

### 2.3 Auto-Sleep Estricto (0% CPU en Reposo)
- Cada canal de instrumento rastrea si su envolvente ha alcanzado el umbral de silencio (< -96 dB).
- Si todos los 11 canales están en reposo, `renderBlock(outL, outR, numSamples)` **retorna inmediatamente `false`**, permitiendo que el mixer de 64 partes de `ABDMCX0X` salte la pista por completo sin consumir ciclos de CPU.

---

## 3. Especificación de Canales y Mapeo de Pads MPC (11 Voces)

Ambos motores (`tr808_synth` y `tr909_synth`) implementan `supportsDrumMode() == true` y exponen una asignación canónica a la matriz de 16 pads MPC de `ABDMCX0X`:

| Pad | Nota GM | Instrumento TR-808 | Instrumento TR-909 | Parámetros Específicos del Canal |
| :---: | :---: | :--- | :--- | :--- |
| **0** | 36 (C1) | Bass Drum (BD) | Bass Drum (BD) | Tune, Decay, Tone/Snap, Level |
| **1** | 38 (D1) | Snare Drum (SD) | Snare Drum (SD) | Tune, Snappy (Noise), Tone, Level |
| **2** | 37 (C#1)| Rimshot (RS) | Rimshot (RS) | Tuning, Level |
| **3** | 39 (D#1)| Hand Clap (CP) | Hand Clap (CP) | Reverb/Decay, Tone, Spread (Taps) |
| **4** | 42 (F#1)| Closed Hi-Hat (CH) | Closed Hi-Hat (CH) | Decay, Tone, Choke Group 1 |
| **5** | 46 (A#1)| Open Hi-Hat (OH) | Open Hi-Hat (OH) | Decay, Tone, Choke Group 1 |
| **6** | 41 (F1) | Low Tom (LT) | Low Tom (LT) | Tune, Decay, Level |
| **7** | 45 (A1) | Mid Tom (MT) | Mid Tom (MT) | Tune, Decay, Level |
| **8** | 48 (C2) | High Tom (HT) | High Tom (HT) | Tune, Decay, Level |
| **9** | 49 (C#2)| Crash Cymbal (CY) | Crash Cymbal (CY) | Tune, Decay, Level |
| **10**| 51 (D#2)| Ride Cymbal (RD) | Ride Cymbal (RD) | Tune, Decay, Level |
| **11..15** | 52..56 | *Libres / Acentos* | *Libres / Acentos* | Reservados para variaciones o flam |

> **Regla de Choke (Exclusión Mutua):** Los pads 4 (Closed Hat) y 5 (Open Hat) pertenecen al mismo grupo de corte (`chokeGroup = 1`). Disparar el Closed Hat corta instantáneamente la cola del Open Hat.

---

## 4. Adaptador `ISoundEngine` y Contrato de Control

### 4.1 Identidad y Registro en C++
- **Directorio de implementación:** `ABDShared/Code/SynthEngines/TrDrums/`
- **Archivos:**
  - `TrDrumsCore.h` / `TrDrumsCore.cpp`: Núcleo DSP de instrumentos matemáticos y resonadores (< 300 líneas c/u).
  - `Tr808SoundEngine.h` / `.cpp`: Adaptador `ISoundEngine` para TR-808 (< 300 líneas c/u).
  - `Tr909SoundEngine.h` / `.cpp`: Adaptador `ISoundEngine` para TR-909 (< 300 líneas c/u).
- **Registro en `McxEngineRegistry.h/.cpp`**:
  - `kTr808TypeIndex = 9;`
  - `kTr909TypeIndex = 10;`

### 4.2 Mapeo Semántico (`SemanticRoleHash`) y Alias Físicos
- Implementar `getControlInputDescriptors()` enlazando los roles canónicos de `SemanticRoleHash.h`:
  - `kPartVolume`, `kPartPan`
  - `kFilterCutoff` (afecta a los filtros maestros de ruido o tono global)
  - `kFilterResonance`
  - `kAmpEnvDecay` (macro de decaimiento rítmico global)
- Implementar en `setParamByKey()` / `getParamByKey()` alias de dominio físico como `bd.tune`, `bd.decay`, `sd.snappy`, `accent`, etc.

### 4.3 Persistencia JSON Distribuida
- `serializeStateJson()`: Retorna un JSON compacto con `"version": 1`, `"typeId": "tr808_synth"`, niveles y afinaciones de los 11 instrumentos.
- `deserializeStateJson()`: Carga robusta con valores por defecto ante campos ausentes.

---

## 5. Integración WebUI y Capa Aséptica

Cumpliendo con la sección 7 de la Guía Multimotor:

1. **Param Specs como SSOT**:
   - `ABDShared/Components/SynthEngines/TrDrums/trDrumsParamSpecs.js` contendrá la definición formal de todos los parámetros (rangos, normalización, curvas y roles semánticos).
2. **Registro de Metadatos (`enginePanelRegistry.js`)**:
   - Registrar `tr808_synth` con badge `808` y categoría `drum_machine`.
   - Registrar `tr909_synth` con badge `909` y categoría `drum_machine`.
3. **Cromado Compartido**:
   - Utilizar `EngineHeaderBar` y `EnginePresetBrowser` estándar de `ABDShared/Components/SynthEngines/Common/`.
   - Declarar `supportsBankArchives: false` (estos motores no cargan archivos `.abdbank`).
4. **Desacoplo Absoluto del Teclado**:
   - El panel embebido **no** renderizará teclado ni keybed virtual. El usuario dispara los sonidos mediante los pads MPC de la groovebox, el secuenciador por pasos o controladores MIDI externos.

---

## 6. Plan de Ejecución por Rebanadas Verticales

Para mantener el código siempre compilando y verificado, el desarrollo se divide en 3 fases:

### Fase 1: Rebanada Vertical de Validación (Kick + Snare) [COMPLETADA Y VERIFICADA]
- [x] Documento de especificación (`PLAN_DESARROLLO_MOTORES_TR808_TR909.md`).
- [x] Implementar `TrDrumsCore` en C++20 con solo 2 instrumentos procedurales: **Bass Drum** (resonador en T doble) y **Snare Drum** (resonador senoidal + ruido Xorshift filtrado).
- [x] Implementar `Tr808SoundEngine` implementando `ISoundEngine` con soporte para pads 0 (BD) y 1 (SD).
- [x] Registrar en `McxEngineRegistry` (índice 9) y declarar el tipo en `McxEngineCatalogDefaults.ts`.
- [x] Crear suite de pruebas unitarias `Tests/Tr808SoundEngineTests.cpp` verificando:
  - Generación de audio con disparos de BD y SD.
  - Retorno `false` de `renderBlock` al terminar las colas (0% CPU).
  - Cero asignaciones dinámicas en render (contador global de `new`).
  - Serialización y deserialización de JSON.
- [x] Verificar compilación headless y CTest (100% passed, 17/17 tests).

### Fase 2: Expansión de Voces TR-808 (11 Instrumentos)
- [ ] Incorporar banco de 6 osciladores cuadrados para Hi-Hats (CH y OH con corte mutuo / choke).
- [ ] Incorporar Hand Clap con ráfagas escalonadas (3 impulsos rápidos + cola difusa).
- [ ] Incorporar Rimshot y Toms (Low, Mid, High) con afinaciones escalonadas.
- [ ] Incorporar Platillos Crash y Ride.
- [ ] Crear presets de fábrica de la 808 y verificar en headless, VST3 y WASM.

### Fase 3: Motor TR-909 (Modelo Más Agresivo y Punchy)
- [ ] Implementar `Tr909SoundEngine` (índice 10) compartiendo el núcleo `TrDrumsCore`.
- [ ] Modelado de la pegada del bombo 909: transitorio inicial de click (onda de pulso de ataque rápido) seguido de barrido de tono agresivo.
- [ ] Caja 909 con afinación doble de resonador + generador de ruido con mayor cuerpo.
- [ ] Registro en `McxEngineRegistry` y WebUI.

---

## 7. Prompt de Trabajo para el LLM Desarrollador (Fase 1)

El siguiente bloque está listo para ser entregado directamente al modelo encargado del desarrollo en C++:

```markdown
Eres un desarrollador experto en C++20, JUCE 8 y arquitectura DSP para instrumentos virtuales en la suite ABDSynths.

OBJETIVO:
Implementar la FASE 1 (Rebanada Vertical de Validación) del motor procedural TR-808 (`tr808_synth`, índice 9 en McxEngineRegistry), con síntesis analógica limpia (clean-room) de Bass Drum y Snare Drum, sin librerías externas ni muestras PCM.

REQUISITOS TÉCNICOS:
1. Seguir estrictamente las directrices de Docs/GUIA_INTEGRACION_MULTIMOTOR.md y Docs/PLAN_DESARROLLO_MOTORES_TR808_TR909.md.
2. Archivos a crear:
   - ABDShared/Code/SynthEngines/TrDrums/TrDrumsCore.h
   - ABDShared/Code/SynthEngines/TrDrums/TrDrumsCore.cpp
   - ABDShared/Code/SynthEngines/TrDrums/Tr808SoundEngine.h
   - ABDShared/Code/SynthEngines/TrDrums/Tr808SoundEngine.cpp
   - Tests/Tr808SoundEngineTests.cpp
3. Requisitos DSP (Tiempo Real Estricto):
   - Cero asignaciones dinámicas (cero `new`/`malloc`) en noteOn, noteOff y renderBlock. Memoria pre-reservada en prepare().
   - Bass Drum: modelado con resonador digital de segundo orden en auto-oscilación (puente T doble) para generar seno amortiguado sin llamadas a std::sin() ni std::exp() por muestra.
   - Snare Drum: suma de resonador tonal + generador de ruido determinista Xorshift32 procesado por filtro paso banda.
   - Auto-sleep: renderBlock retorna false cuando todas las voces caen por debajo de -96 dB.
   - Soportar notas MIDI GM estándar: 36 (Bass Drum, Pad 0) y 38 (Snare Drum, Pad 1).
4. Integración en ABDMCX0X:
   - Registrar Tr808SoundEngine en Source/DSP/Core/McxEngineRegistry.h/.cpp en el índice 9 (kTr808TypeIndex = 9, respetando kMaxEngineTypes; el valor de entonces era 12, hoy es 32).
   - Añadir fuentes a DspSources.cmake y nuevo target de test CTest en CMakeLists.txt.
5. Verificación:
   - Compilar en Release: cmake --build build_headless --config Release -- /m
   - Ejecutar suite de pruebas: ctest --test-dir build_headless -C Release --output-on-failure
   - Verificar con contador de asignaciones que renderBlock realiza 0 llamadas a new.
6. Restricciones:
   - No copiar código de ReBirth ni usar archivos de muestras .rbm.
   - Todos los archivos creados o modificados deben tener estrictamente menos de 300 líneas.
   - No ejecutar build.bat full ni git commit/push.
```
