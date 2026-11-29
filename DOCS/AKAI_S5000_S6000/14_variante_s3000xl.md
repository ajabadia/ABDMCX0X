# 14. Variante S3000XL — motor propio, decidido

Continuación de [`12_familias_akai_adicionales.md`](12_familias_akai_adicionales.md)
después de cerrar S950 en [`13_variante_s950.md`](13_variante_s950.md). La decisión
tomada es **crear `akai_s3k_synth` como motor nuevo**, no reetiquetar S56 ni
S950. La serie Z quedó diferida aquí, pero fue reactivada después en
[`15_variante_z48.md`](15_variante_z48.md) con `TIME STRETCH` incluido.

## 1. Veredicto

| Dato | Valor |
| --- | --- |
| `typeId` previsto | `akai_s3k_synth` |
| `engineId` del contrato | `akai_s3k_synth` |
| Nombre visible previsto | `Akai S3000/S3000XL Sampler` |
| Familia | S2000/S2800/S3000/S3000XL/S3200/S3200XL |
| Polifonía funcional | 32 voces por instancia |
| Keygroups | hasta 99 por programa |
| Zonas de velocidad | hasta 4 por keygroup |
| Envolventes | 3 (la tercera no depende de la placa opcional) |
| Filtros | 1 base + segundo opcional `IB304F` |
| `supportsBankArchives` | `true` |
| WebUI dedicada | No, según el alcance v1 |
| `TIME STRETCH` | Fuera de v1 |

No se crea un tipo de rack nuevo por nombre comercial. Las seis denominaciones
de la familia se resuelven al mismo `engineId`; las diferencias de hardware que
no cambian la semántica del motor se dejan como perfil de datos.

## 2. Evidencia usada y límite de esa evidencia

El oráculo temporal `C:\Users\ajaba\AppData\Local\Temp\opencode\s3000xl_oracle`
contiene el estudio de `s3ked-main.zip` y sus notas de resolución. Vive fuera de
los repositorios y allí se queda. Lo que se ha leído de él es **topología y
incertidumbre**, no material para copiar:

- `s3ked` fue verificado contra **una sola S3000XL**. No es una medición
  estadística de toda la familia y no distingue modelo dentro de la línea.
- Documenta 269 campos repartidos en programa, keygroup, sample, multi y
  multipart. Esa cuenta describe el formato editable, no obliga a que el CDD
  exponga 269 controles independientes.
- Documenta 37 leyes físicas con rangos, ajuste y extremos. Varias fueron
  corregidas o retractadas: la ley del filtro se había estimado con centroide
  espectral y salía alta; un destino de LFO tomado como activo resultó muerto;
  el rango de afinación estaba transcrito con un factor erróneo. Por eso
  cualquier coeficiente se trata como **dato con incertidumbre**, no como
  verdad copy-paste.
- Las notas de resolución contradicen en varias ocasiones la tabla publicada y a veces se
  contradicen entre sí. El criterio es conservador: si una ley no está
  confirmada por dos observaciones independientes, queda `sin medir`.
- Los forks VST3 son GPLv3 y derivan de MAME: sirven como mapa de subsistemas,
  nunca como código a portar. Las ROM de S3000XL, S3000/S3200 y CD3000 son
  sistema de control; confirman menús y versión, no la respuesta sample a
  sample del filtro.

En los repositorios **no entran** puntos medidos, tablas, coeficientes del
oráculo, curvas, presets, samples ni desensamblado. El contrato siguiente usa
offsets **propios del bloque `.abdbank` de ABDMCX0X**, no offsets del disco
Akai. Si más adelante se decide ajustar una ley, se hará con fórmula propia y
se validará contra el oráculo con tolerancia declarada, igual que en S950.

La fase de adaptación posterior siguió exactamente esa regla: `AkaiS3KDerivedLaws`
contiene **reformulaciones propias** de la observación externa (base 2,
constantes redondeadas, polos enteros), nunca los números del oráculo. Cada
lectura derivada viaja por `derivedReading()` con `measured=false` y tolerancia
explícita «sin medición propia»; `readStored()` sigue devolviendo `nullopt`.

## 3. Por qué motor nuevo

S56 y S950 no cubren la semántica del S3000XL sin pérdida:

- S56 es un rompler de 99 zonas y 2 capas con una jerarquía plana. Aquí hay
  keygroups anidados, hasta 4 zonas por keygroup y crossfade entre grupos.
- S950 tiene 64 keygroups, 2 zonas, 8 voces y un filtro de 6 polos. Aquí hay
  32 voces, 3 envolventes, segundo filtro opcional, mute groups, buses FX y
  matriz de modulación asignable.
- El formato de disco también es distinto: bloques y cadena FAT propios,
  registros de programa/sample y campos de multi. Reutilizar el loader de S950
  obligaría a mentir en nombres y geometría.

Lo que **sí se reutiliza** es infraestructura, no comportamiento:
`RomplerWavePool`, `RomplerVoicePool`, `RomplerBankIndex`, la interfaz
`ISoundEngine`, el rack de FX y los perfiles de datos existentes. El convertidor
de `.P3`/imágenes de disco será propio y vivirá en `ABDNeuModMakr` (Fase 4).

## 4. Contrato primero

`ABDShared/Contracts/akai_s3k_parameter_spec.json` es la fuente serializada.
Declara:

- `engineId` y alias de familia (`akai_s3000`, `akai_s3000xl`, `akai_s3200`,
  `akai_s3200xl`, `akai_s2800`, `akai_s2000`).
- Geometría: 99 keygroups, 4 zonas, 32 voces, 3 envolventes, 2 filtros y hasta
  4 loops en v1. La discrepancia de 4 frente a 8 loops entre fuentes queda
  registrada como `sin medir`, no resuelta por adivinación.
- `parts` para los ámbitos `group`, `zone`, `loop` y `mod_slot`. Los parámetros
  son **plantillas**; el motor instancia cada plantilla tantas veces como indique
  la geometría.
- Offsets `binaryPacking.byteOffset` del registro de nuestro banco. No son
  offsets del disco ni de la ROM.
- `wireTopology.sysex.source = "sin medir"`; CC/NRPN declarados son del host
  ABDMCX0X.
- `calibrationCurves.measured = false` y `unmeasuredMeans = "std::nullopt"`.
  Toda ley física aún no derivada lleva `tolerance: "sin medir"`.
- `derivedLaws`: quince dominios derivados con procedencia declarada de
  observación externa reformulada, `measured=false` y tolerancia explicita.
- `fxRouting`: cuatro buses de panel (`FX1`, `FX2`, `RV3`, `RV4`) y seis
  selectores de keygroup (`PRG`, `OFF`, `FX1`, `FX2`, `RV3`, `RV4`) plegados a
  los dos sends del host. Los sends internos **complementan**, no sustituyen, a
  `partReverbSend`/`partChorusSend` del host.
- `derivedFx`: tres efectos propios con procedencia `derived`, `measured=false`
  y tolerancia «sin medición propia», integrados en el rack del host.

Los campos de formato que todavía no tienen traducción al motor (nombres de
sample, metadatos de FAT, multi completo, registros misceláneos hallados por
probing) se conservan como bloques opacos en el convertidor. No se inventa un
parámetro para cada byte: se registra que existe y que su semántica está
pendiente.

## 5. Orden de implementación

1. Contrato CDD y catálogo: **hecho**, con tests en `Contracts.test.js`.
2. ~~Motor `ABDShared/Code/SynthEngines/AkaiS3K/`~~ **hecho**: once unidades
   de menos de 300 líneas cada una, `renderBlock` sin heap, sin locks y sin E/S.
3. ~~Curvas propias en un único módulo; `sin medir` devuelve `std::nullopt`.~~
   **hecho**: `AkaiS3KCurves` es la fachada canónica; declara `measured: false`,
   tolerancia `sin medir` y `readStored()` devuelve `std::nullopt`. Las leyes
   activas viven en `AkaiS3KDerivedLaws`, son propias y no guardan puntos del
   oráculo.
4. Convertidor en `ABDNeuModMakr`: `src/core/abdbank/akaiS3KBank.ts` lee un
   disco sintético con FAT o un `.P3` suelto y escribe el bloque `akaiS3K`,
   resolviendo nombres de sample a olas ya convertidas y contando las ausentes;
   `cli/export/akaiS3KDiskSource.ts` lo expone al comando `convert`. **Hecho.** Las posiciones de cabecera/registro son convención de nuestro
   bloque, nunca una transcripción del disco. Cuatro loops en v1; `TIME STRETCH`
   no se implementa.
5. Registro en `McxEngineRegistry` y rutas de carga del host sin WebUI
   dedicada. **Hecho**: carga desde `McxMultiBankManager`, desde el bridge WASM
   y desde `PluginProcessor`; entrada 15 del catálogo genérico del host.
6. Validación: `Contracts.test.js` (15/15), tests C++ del motor y del loader
   (41/41 y 10/10), tests del convertidor (4/4), `tsc` del host,
   `test:types:all` y `lint:security`, todos limpios. No se ejecuta
   `build.bat full`.

 7. Adaptación funcional de leyes, envolventes, LFO, modulaciones y FX:
   **hecho**; detalle en la sección siguiente.

## 6. Adaptación de leyes, envolventes y FX

El segundo pase del motor cableó las leyes derivadas en la ruta de audio sin
convertirlas en medición propia:

| Dominio | Ley activa | Procedencia |
| --- | --- | --- |
| Corte de filtro 1 | base 2, 8 Hz en 0 y 12000 Hz en 99, con key-follow | derivada, `measured=false` |
| Resonancia y pico | realimentación acotada; pico cerca del corte | derivada, `measured=false` |
| Filtro 2 | dos secciones de un polo, inserto post-pool, sin Q compartida | propia |
| Envolventes 1/2/3 | tres leyes derivadas; sustain propio para amplitud | derivada, `measured=false` |
| LFO 1/2 | velocidad, retardo y profundidad en cents | derivada, `measured=false` |
| Matriz de modulación | rueda, aftertouch, velocidad y tecla en cents | derivada, `measured=false` |
| Buses FX | `PFXCHAN`/`KFXCHAN` plegados a reverb/chorus del host | estructura observada; los FX derivados los aplica el rack |

`AkaiS3KCurves` mantiene la API histórica y delega en `AkaiS3KDerivedLaws`;
`derivedReading()` etiqueta cada valor con `measured=false` y tolerancia
«sin medición propia». El inserto del filtro 2 se aplica en `renderBlock()` con
el modo derivado del keygroup, sin buffers auxiliares ni asignación. Los campos
`filterEnvDepth`, `lfoToPitch`, `lfoToFilter`, `kg*.fxBus` y `kg*.fxSend`
atraviesan parámetros, estado JSON y tests de ida y vuelta.

El rack de efectos sigue siendo el del host: el S3000XL publica el enrutado y
los sends, y el host aplica los FX. No hay coeficientes ni tap sets de la EB16
adaptados porque el oráculo no expone ninguno; afirmar lo contrario sería
inventar calibración.

Consulta externa de 2026-11-27 (solo referencia, fuera del repo): el manual de
servicio S2000/S3000XL/S3200XL/EB16 confirma la interfaz de la tarjeta (bus del
V53, audio serie y DSP L7A1414 dedicado a 2 multiefectos + 4 reverbs) y la
superficie de control: FX1/FX2/RV3/RV4, encadenamiento FX1->RV3 y FX2->RV4,
decay/tiempo, damping HF/LF, pre-delay, difusion y tipos hall/room/gated/reverse.
El proyecto abierto Rosetta OS (MIT) publica modelos propios del motor de retardo
L7A1045 de la S2000 (room/hall/plate, chorus/flanger) y mediciones de su bus; no
son los algoritmos del DSP L7A1414 de la EB16. Tuth/S3000XL-VST (GPLv3) y MAME
emulan CPU y chip de voz, pero no la tarjeta. No se han copiado tablas,
coeficientes ni codigo: el contrato solo anade la superficie de control
observada, declarada con `measured=false`.

## 6b. Dominio adicional: motor de retardo L7A1045 (S2000)

A peticion del usuario se anade la S2000 como quinto dominio de estudio, junto
a S56, S950, S3000XL y Z4/Z8. El material abierto (Rosetta OS, MIT, clonado solo
en `s3000xl_oracle/external`) describe el bloque de retardo interno del chip de
voz L7A1045: una linea circular de 65536 muestras a 44,1 kHz, 30 retardos con
ganancia Q15 y enrutamiento L/R/realimentacion, pares modulados para retardo
fraccional y colas inversas por bloques. La estabilidad se maneja limitando la
suma de ganancias de realimentacion por debajo de la unidad.

Consulta adicional de 2026-11-28: el emulador MAME publica la topologia de voz
del L7A1045 (`src/devices/sound/l7a1045_l6028_dsp_a.cpp`) y deja el efecto de
retardo como `TODO`, sin coeficientes ni taps; Rosetta OS publica el modelo
comunitario y sus controles. Solo se toma esa superficie: ni un registro, tabla,
coeficiente Q15, asm ni medicion entró al repositorio.

Es una arquitectura distinta del DSP L7A1414 de la EB16 y del motor S3K: se
registra como estructura observada con `measured=false` en el CDD
(`s2000DelayEngine`). La implementacion propia vive en
`ABDShared/Code/DspEffects/DspAkaiS2000DelayEngine.h` y se publica en el catalogo
como `akaiS2000Delay`. Sus leyes son propias y declaradas, sin medir:

- capacidad `pow2(ceil(0.90*2.00*1.50*sr)+12)`, sin literal de longitud del chip;
- cuatro retardos `d_k = d0*(1+0.125*k)`, pesos gaussianos normalizados;
- realimentacion `g = 0.92*x^2*(3-2*x)`, amortiguamiento `a = 0.03+0.55*d`;
- interpolacion de Lagrange cubica calculada y limitador racional `x/(1+|x|)`;
- LFO de fase acumulada, modulacion comun con peso decreciente por tap y
  suavizado de mandos en el borde de bloque.

El adaptador `DerivedS2000DelayFx` y la fila del catalogo reutilizan el rack de
ABDShared; no se ha tocado el mapeo de ids del host ni se presenta como
calibracion del hardware. Procedencia `derived`, `measured=false`, tolerancia
«sin medir».

## 6c. Efectos derivados propios en el rack del host

Para cubrir la superficie documentada de la EB16 sin copiar su DSP se añadieron
tres efectos en `ABDShared/Code/DspEffects/` e `adapters/AkaiDerivedFxAdapters.h`:

| Motor | id de catálogo | id de rack | Parámetros propios |
| --- | --- | --- | --- |
| `DspAkaiDerivedReverb` | `akai_eb16_reverb` | 90 | `decaySeconds`, `damping`, `preDelayMs`, `diffusion`, `mix` |
| `DspAkaiDerivedChorus` | `akai_eb16_mod` | 91 | `rateHz`, `depthMs`, `spread`, `mix` |
| `DspAkaiDerivedDelay` | `akai_eb16_delay` | 92 | `timeSeconds`, `feedback`, `damping`, `mode`, `mix` |

Los ids 90/91/92 están fuera del rango histórico `0..30` del chassis, de modo
que ningún preset guardado cambia de motor. `DspMultiBusFxRack` los integra en
las cuatro topologías y `normalizeRackEngineType()` los resuelve
explícitamente; `McxRackSlot::Count` sigue siendo 31. El selector WebUI declara
`rackEngine` y `FxPickerModal.resolveRackEngineId()` lo respeta antes que el
`fxId` de la matriz, para no montar un segundo efecto.

Procedencia: `derived`, `measured=false`, tolerancia «sin medición propia».
Ningún punto, LUT, tap set, coeficiente, curva ni preset del oráculo entró al
repositorio. S56 conserva su `AkaiS56FxProfile`; S950 no tiene FX; Z4/Z8 quedó
cerrado y sus FX intactos; S3000XL usa estos tres efectos derivados en su rack.

## 7. Estado

- Decisión: **motor nuevo `akai_s3k_synth`**, confirmada por el usuario.
- Serie Z: reactivada en [`15_variante_z48.md`](15_variante_z48.md).
- Oráculo: extraído y leído solo en la carpeta temporal; nada copy-pasteado.
- Código del motor, loader de banco, convertidor y rutas del host: **hecho**.
- Leyes derivadas, envolventes, LFO, modulaciones, filtro 2 y enrutado FX:
  **hecho**, sin medición propia y con procedencia declarada.
- FX derivados en `ABDShared`, integrados en el rack del host y en el selector
  WebUI: **hecho**, con `measured=false` y sin coeficientes de oráculo.
- Series Z: motor `akai_z48_synth` con `TIME STRETCH` propio en el doc 15.
- Cambios: sin `git add`, `commit` ni `push`.
