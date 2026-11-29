# 13. Variante S900/S950 — port cerrado en `ABDShared`

Continuación elegida de la revisión de familias de
[`12_familias_akai_adicionales.md`](12_familias_akai_adicionales.md). La familia
S3000XL queda documentada para una fase posterior; aquí no se crea ningún motor
nuevo para nombres cosméticos ni se copia código, tablas, curvas, presets o
samples de los ZIP/ROM usados como oráculos offline.

## Identidad y registro

| Dato | Valor |
| --- | --- |
| `typeId` | `akai_s950_synth` |
| Nombre visible | `Akai S900/S950 Sampler` |
| Clase | `abd::synth::akai_s950::AkaiS950SoundEngine` |
| Slot en `McxEngineRegistry` | `kAkaiS950TypeIndex = 14` (el slot 8 sigue reservado) |
| Instancias | 64, una por part del host |
| Polifonía | 8 voces por instancia |
| Keygroups | 64, con dos zonas de velocidad (`soft`/`loud`) |
| `supportsBankArchives` | `true` |
| WebUI dedicada | No, según el alcance v1 |

`maxRecommendedInstances` del descriptor es **64 parts**, no 8 voces: la
polifonía es una propiedad de cada instancia y ya se comprueba por separado en
los tests del motor.

## Contrato y curvas

La fuente autoritativa es `ABDShared/Code/SynthCore/S950PatchFields.h`
(38 campos de keygroup, 18 trims de Perform, byte 18 con cuatro bits conocidos y
máscara reservada `0xE2`). El contrato serializado vive en
`ABDShared/Contracts/s950_patch_fields.json`.

`SynthCore/S950Calibration.h` y `Contracts/s950_calibration.json` declaran seis
curvas con `measured: false`, `points: []` y tolerancia explícita. `nullopt`
significa **no lo sabemos**, nunca cero. La dirección declarada es la de la
máquina: en `envelopeTime` un byte alto es una etapa **lenta**, no un ataque
instantáneo. `AkaiS950Curves.h/.cpp` implementa nueve lecturas (las seis curvas
más el contador de ataque del VCA, el fundido del LFO y la profundidad de
velocity) con `kMeasuredHardware = false` y `kDerivedTolerance = 0.12f`.

La regla del port se aplica aquí literalmente: **fórmula primero, LUT solo como
oráculo de verificación**. Los puntos medidos se consultaron en un arnés temporal
fuera del repositorio; ni los puntos ni las tablas entraron aquí, y los
coeficientes de las fórmulas son ajustes propios calculados contra ese oráculo,
no constantes copiadas de su código. Las fórmulas propias quedan dentro del
±12 % declarado: corte 10.6 %,
envolvente 7.1 %, ataque del VCA 3.0 %, WARP 4.5 %, LFO y sustain 0 %. El coste
es 18–93 ns por llamada frente a 3.8 ns de una LUT de 100 entradas, pero estas
leyes se resuelven al empezar la nota o al actualizar el bloque, nunca por
muestra; por eso no compensa cambiarlas por tablas. Las curvas `sustainDb` y
`filterEnvOctaves` usan unidades de atenuación y octavas respectivamente.

## Motor

`ABDShared/Code/SynthEngines/AkaiS950/`:

- `AkaiS950Core.*`: parámetros, zonas, voces y primitivas RT sin asignación.
- `AkaiS950Filter.h`: paso bajo Butterworth de 6 polos como tres biquads con Q
  exactas; no es una LUT. La resonancia es una extensión del host y los
  coeficientes se retunan cada 8 samples, no en cada muestra.
- `AkaiS950SoundEngine.*` + `SoundEngineParams.cpp` + `SoundEngineRt.cpp` +
  `SoundEngineVoice.cpp` + `RtHelpers.h`: `ISoundEngine`, presets propios,
  control inputs, JSON de estado y audio. El bucle por voz vive en su propia
  unidad para que ningún archivo C++ supere las 300 líneas.
- `AkaiS950ProgramLoader.*`: imagen `S950Disk`, programa `'P'`, 38 campos por
  código, flags por bits y nombres de sample resueltos en el `RomplerWavePool`.
  La decodificación 12-bit queda fuera: los samples llegan ya convertidos.
- `AkaiS950BankLoader.*`: bloque data-only `akaiS950` de un `.abdbank`, con
  `schemaVersion = 1`, `stateJson` opcional y olas adquiridas bajo demanda.

El convertidor de `ABDNeuModMakr` (`src/core/abdbank/akaiS950Bank.ts` y
`cli/export/akaiS950DiskSource.ts`) lee imágenes `.img/.ima/.bin/.dat` de 800 o
1600 bloques, recorre la cadena FAT y emite el bloque desde los 38 códigos del
contrato. Los WAV hermanos siguen siendo la fuente de audio: el convertidor
solo resuelve `sampleName -> waveId`; si falta un WAV, el bloque lo deja vacío y
el host cuenta el sample ausente. Las envolventes VCF en blanco (`0x20`) se
convierten en sustain plano, no en 32.

Topología funcional: PCM mono con bucle, envolventes escalonadas de 16 niveles,
LFO con retardo, `WARP` como bend en el ataque (no time-stretch) y filtro
Butterworth de tres biquads. Cada keygroup conserva sus propios trims y
sus dos zonas con afinación, corte y ganancia distintos; `velocitySwitch = 128`
significa una sola zona. Las salidas vienen de `outputPorts` (`0=ALL`,
`9=LEFT`, `10=RIGHT`); no se inventa un pan.

`renderBlock` no hace `new`, `malloc`, locks ni E/S. Todo mount/load ocurre fuera
del hilo de audio y las olas se adoptan con `adoptWaveHandles`.

## Host

- `McxEngineRegistry` registra el descriptor en el slot 14, crea 64 motores,
  les da el `RomplerWavePool` compartido y los libera en el destructor.
- `ABDMCX0X` enlaza `ABDShared::AkaiS950Synth` junto a `ABDShared::AkaiS56Synth`.
- `McxMultiBankManager::loadAkaiS950ProgramToPart` aplica el bloque del banco a
  la parte enfocada; `McxAudioProcessor::loadBankFromMemory` detecta el bloque
  `akaiS950` antes que el `akaiS56` y selecciona el tipo de motor sin crear un
  `McxRackEngineType` nuevo.
- `McxAudioProcessor::loadAkaiS950DiskFromMemory` y su equivalente WASM cargan
  una imagen de disco S900/S950 directamente: cuentan los samples ausentes,
  nunca los inventan. La ruta WASM de `.abdbank` también reconoce el bloque. El
  símbolo `_loadAkaiS950DiskFromMemory` está incluido en `EXPORTED_FUNCTIONS`
  del `wasm/CMakeLists.txt` para que el worklet pueda invocarlo.
- El catálogo de la WebUI usa el mismo nombre visible y `maxRecommendedInstances
  = 64`; no hay panel ni controles específicos nuevos.

## Verificación

| Prueba | Resultado |
| --- | --- |
| `ABDShared_AkaiS950Curves_Tests.exe` | 42/0 |
| `ABDShared_AkaiS950SoundEngine_Tests.exe` | 41/0 |
| Arnés temporal contra la LUT medida (fuera del repo) | 9/9 curvas dentro del ±12 % |
| `ABDShared_AkaiS950BankLoader_Tests.exe` | 11/0 |
| `ABDMCX0X_Core` (Release, MSVC) | Compila y enlaza |
| `ABDMCX0X_Standalone` (Release, MSVC) | `PluginProcessor.cpp` compila y enlaza |
| `WasmBridge.cpp` | Chequeo sintáctico C++20 con MSVC y stub de `emscripten.h` (el toolchain Emscripten local no está instalado; no se ejecutó el enlace WASM) |
| `tests/akai_s56_abdbank.test.ts` | 6/6 (sin regresiones) |
| `tests/akai_s950_abdbank.test.ts` | 3/3 (disco sintético, 38 campos y round-trip) |
| `npm run test:types:all` / `lint:security` | Limpios |

Los fixtures son sintéticos: no hay samples reales de S5000/S6000 ni imagen de
disco S950 en el repositorio. La equivalencia es funcional con tolerancia
declarada, no bit-exacta.

## Límites y trabajo posterior

- Curvas sin medir: cualquier sustitución por puntos medidos debe llegar con
  oráculo, incertidumbre y test; mientras tanto `measured=false` manda.
- Si el perfilado del host muestra que estas fórmulas son carbón en el hilo RT,
  la salida es una LUT **propia generada desde ellas en `prepare()`**, nunca la
  tabla del oráculo. Hoy se resuelven por voz y bloque, no por muestra.
- `TIME STRETCH` queda fuera de v1.
- La decodificación 12-bit del S950 no está en el cargador; haría falta un
  convertidor de samples con su propia validación.
- La familia S3000XL sigue en
  [`12_familias_akai_adicionales.md`](12_familias_akai_adicionales.md) como
  siguiente variante: motor y convertidor nuevos, con los oráculos de medición
  de `s3ked` como referencia, no como código.
