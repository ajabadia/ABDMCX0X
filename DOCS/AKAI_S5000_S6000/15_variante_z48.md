# 15. Variante Z48 — motor propio con time stretch

Continuación de [`14_variante_s3000xl.md`](14_variante_s3000xl.md). Aquella dejaba
la serie Z diferida; el usuario la reactivó con el requisito de incluir
`TIME STRETCH`. La decisión es **crear `akai_z48_synth` como motor nuevo**, no
extender S3K y no reetiquetar ningún motor previo.

## 1. Veredicto

| Dato | Valor |
| --- | --- |
| `typeId` | `akai_z48_synth` |
| `engineId` del contrato | `akai_z48` |
| Nombre visible | `Akai Z4/Z8 Sampler` |
| Familia | Z4/Z8/MPC4000 |
| Polifonía funcional | 64 voces; 32 con el reloj del sistema a 96 kHz |
| Keygroups | 128 por programa |
| Zonas de velocidad | 4 por keygroup |
| Loops | 8 por zona |
| Envolventes / LFOs / filtros / mod slots | 3 / 2 / 3 / 8 |
| Resolución de sample | 16/24 bit |
| `TIME STRETCH` | Incluido como algoritmo propio, `sin medir` |
| `supportsBankArchives` | `true` |
| WebUI dedicada | Sí: `AkaiZ48EnginePanel` con los 132 controles del CDD |

El bloque data-only del `.abdbank` se llama `akaiZ48`, con `schemaVersion: 1`.
El host lo detecta en `PluginProcessor`, en el bridge WASM y en
`McxMultiBankManager`, y selecciona el índice 16 del registro de motores.

## 2. Evidencia usada y límite de esa evidencia

El oráculo temporal `C:\Users\ajaba\AppData\Local\Temp\opencode\z48_oracle`
contiene la ROM OS v1.45 (4 MiB) y el análisis offline correspondiente. Vive
fuera de los repositorios y allí se queda. Lo leído de él es **topología,
nombres de menú e incertidumbre**, nunca material para copiar:

- El código de la ROM es ARM little-endian (`ARM:LE:32:v4t`), no m68k. El
  análisis temprano que leyó prólogos `4e56`/`4e55` era ASCII (`NV`, `NU`).
- El análisis estático exportó 5.397 funciones, 17.315 filas de datos, 500
  descompilaciones y 500 listados; es una vista parcial, no una reproducción
  de la respuesta sample a sample.
- Cadenas confirmadas: `TIME STRETCH`, `STRETCH (NO PITCH CHANGE)`, `BPM
  Stretch`, `Stretch Quality`, `RESAMPLE`, `KEYGROUP`, `X-fade` y `ZONE 1..4
  FILTER`.
- No hay **ninguna** curva con dos observaciones independientes. No se
  capturaron señales físicas. En consecuencia, `readStored()` devuelve
  `std::nullopt` y ninguna ley se declara medida.

Llegaron descargas nuevas a `_RESOURCES\akai\z8` y se consultaron también en
solo lectura: `z48man_e.pdf` (106 páginas), `Z48sx150.pdf` (SysEx v1.50,
52 páginas), `aksys20e.pdf`, `z48adv*.pdf`, `24bitsample.pdf` y
`AKAI-Z8-MPC4000-gearspace tips.txt`. El texto se extrajo **solo** a la
carpeta temporal del oráculo. Confirman 4 zonas por keygroup, 128 keygroups,
3 filtros de dos polos, 2 LFOs, 3 envolventes y 64 voces (32 a 96 kHz). También
documentan `STRETCH (NO PITCH CHANGE)`, `BPM Stretch` y los parámetros
`Preset`/`Adjust` de *Stretch Quality*.

Esa documentación **corrigió** el contrato inicial: se eliminaron los parámetros
`env4*` y `lfo3*`/`lfo4*` (12 en total), el selector de envolvente pasó a 0..2,
las formas de LFO a 0..5, las fuentes/destinos de modulación a 0..36/0..51,
`sampleBits` a 16..24 y `resampleRate` a 96 kHz. La regla anterior de «32 voces
con samples de 8 bit» era infundada y se sustituyó por la del reloj a 96 kHz.
Los enunciados documentales no son medidas propias: todo sigue `sin medir`.

En los repositorios **no entran** bytes de ROM, tablas, curvas, presets,
samples ni desensamblado. Los números del contrato son dominios de panel
declarados; las leyes activas son fórmulas genéricas propias.

## 3. Por qué motor nuevo

S3K no cubre la semántica Z48 sin pérdida: 99 keygroups frente a 128, 4 loops
frente a 8, un segundo filtro opcional frente a 3 filtros, 2 LFOs frente a 2
con otra semántica de rates R1/R4, y sobre todo ausencia de time stretch. La
discrepancia de 4 frente a 8 loops en las fuentes documentales de
Ohsaki se deja registrada como `sin medir`; el contrato Z48 declara 8 porque es
la geometría funcional del bloque.

Lo que **sí se reutiliza** es infraestructura, no comportamiento:
`RomplerWavePool`, `RomplerVoicePool`, `RomplerBankIndex`, `ISoundEngine`, el
rack de FX y los perfiles de datos del host.

## 4. Contrato primero

`ABDShared/Contracts/akai_z48_parameter_spec.json` declara 132 parámetros,
todos con `measured: false` y `tolerance: "sin medir"`:

- `engineId: akai_z48_synth`, alias de familia (`akai_z4`, `akai_z8`,
  `akai_mpc4000`) registrados en ambos catálogos de contratos.
- `topology: hierarchical_sampler` y
  `topologyDetail: hierarchical_sampler_with_time_stretch` (el esquema CDD
  solo admite la primera enumeración).
- Geometría: 128 keygroups, 4 zonas, 8 loops, 64 voces (32 a 96 kHz), 3
  envolventes, 2 LFOs, 3 filtros, 8 mod slots y `timeStretch: true`.
- Los 58 parámetros globales del CDD coinciden uno a uno con
  `kGlobalParamInfo` en identificador, mínimo, máximo y valor por defecto.
  Los 74 restantes son plantillas indexadas (`kgN.*`, `kgN.zM.*`, `modN.*`).
- `wireTopology.sysex` cita la documentación pública **solo para dominios**
  (polifonía 1..64, LFO 0..1, forma 0..5, fuente 0..36, destino 0..51, tempo
  ×10, nivel ×10 dB). No hay bytes ni mensajes capturados. Los CC/NRPN
  declarados son del host ABDMCX0X.
- `calibrationCurves.measured = false` y
  `unmeasuredMeans = "std::nullopt"`.

Contratos auxiliares nuevos, sincronizados también en la copia vendor de
`ABDNeuModMakr`:

- `akai_z48_control_contract.json`: capa aséptica
  `Wire (CC/NRPN del host o SysEx documentado) -> Normalizado 0..1 ->
  Dominio DSP -> clave del motor`. Declara 11 controles y los 132 dominios DSP
  del CDD; CC mapeados `[7, 10, 91, 93]`, NRPN vacío, SysEx solo dominios
  documentados, sin captura. Todo `measured: false` y `sin medir`.
- `akai_z48_effects_contract.json`: 4 procesadores multi-efecto, 6 familias y
  52 tipos declarados por documentación pública offline. `fxId` 84..89 son
  identificadores de la matriz compartida, **no** bytes SysEx; se asignan a
  motores DSP ya existentes (`1/4/3/8/7/16`). Sin coeficientes, curvas ni
  presets del oráculo.
- `multiBusFxRegistry.js` incorpora las seis familias Z48 y `FxPickerModal.js`
  las resuelve a los mismos motores. `McxRackSlot.h` mapea 84..89 en
  `normalizeRackEngineType()`. `Contracts/fx-effects.json` queda congelado en
  61 filas por compatibilidad con ABDEep: las extensiones viven en la matriz,
  no en ese catálogo.

## 5. Time stretch propio

`AkaiZ48TimeStretch` vive fuera del hilo de audio: genera su propia ventana
Hann en `prepare()`, aplica overlap-add y expone `ratioForTempo()` y
`effectiveRatio()`. Modos: 0 desactivado, 1 time stretch de panel, 2 `BPM
Stretch` (`STRETCH (NO PITCH CHANGE)`), 3 resample propio sin contrapartida
documentada. Calidad 2/4/8/16 granos y ratio 0.25..4. Los conocidos
`Preset`/`Adjust` del manual para *Stretch Quality* no tienen equivalencia
numérica medida y no se copiaron: la calidad aquí es propia. Todo declarado
`sin medir`; `renderBlock` **no** lo invoca.

## 6. Orden de implementación

1. Contrato CDD y catálogos: **hecho**, con 14 tests en `Contracts.test.js`.
2. Motor `ABDShared/Code/SynthEngines/AkaiZ48/`: **hecho**, unidades de menos
   de 300 líneas; `renderBlock` solo rellena buffers y llama al voice pool.
   Sin heap, locks ni E/S en tiempo real.
3. Curvas propias en un único módulo: **hecho**, `measured: false`, tolerancia
   `sin medir` y `readStored()` siempre `std::nullopt`.
4. Loader de banco, estado JSON y time stretch: **hecho**.
5. Convertidor en `ABDNeuModMakr`: `src/core/abdbank/akaiZ48Bank.ts` lee un
   descriptor `.z48.json` propio —nunca una ROM— y escribe el bloque
   `akaiZ48`; `cli/export/akaiZ48DiskSource.ts` lo expone al comando
   `convert`. **Hecho.**
6. Registro en `McxEngineRegistry` y rutas de carga del host: **hecho**.
7. WebUI dedicada: **hecho**. `ABDShared/Components/SynthEngines/AkaiZ48/`
   deriva los 132 specs del CDD, mapea los IDs planos a las claves indexadas
   del motor (`kg0.*`, `kg0.z0.*`, `modN.*`) y convierte wire ↔ DSP con leyes
   propias. Para que quepa en la modal sigue el criterio de ABD Linear LA-50 /
   CM-32L: pestañas de dominio (Presets, Program, Voice, Keygroup, Sample,
   Mod Matrix) y subpestañas coherentes; ninguna vista muestra más de 24
   controles y la matriz de modulación se presenta como 8 filas de 3 sliders
   horizontales nativos (`input[type="range"]`), en lugar de knobs, para
   reducir la altura y no depender del skin del host.
8. Validación: motor 43/43, loader 12/12, `McxPhase8MultiEngineTests` 12/12,
   convertidor TS 5/5, `Contracts.test.js` y
   `multiBusFxRackModal.test.js` 24/24, `McxPhase10RackChassisTests` 17/17,
   `synthEnginePanel.test.js` 7/7 y `akaiZ48EnginePanel.test.js` 6/6 (suite
   completa de ABDShared: 839 passed, 1 skipped). No se ejecuta
   `build.bat full`.

## 7. Estado

- Decisión: **motor nuevo `akai_z48_synth`**, confirmada por el usuario.
- La serie Z ya no está diferida; `TIME STRETCH` entra en v1 como algoritmo
  propio declarado.
- Oráculo: ROM y descargas nuevas leídas solo en la carpeta temporal; nada
  copy-pasteado al repositorio.
- Contrato CDD, contrato aséptico de controles/DSP, contrato de efectos,
  matriz de efectos, motor, curvas, loader, convertidor, rutas del host y
  panel WebUI dedicado con los 132 controles: **hecho**, con la geometría
  corregida según la documentación pública.
- Sin medidas físicas propias: todas las leyes siguen `sin medir`. La suite
  general `tests/run_all.ts` tiene fallos ajenos por un import `.css` desde
  `node_modules/.pnpm/@abdsynths+shared`; no proceden del trabajo Z48.
- Cambios: sin `git add`, `commit` ni `push`.
