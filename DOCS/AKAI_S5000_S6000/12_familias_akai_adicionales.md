# 12. Otras familias Akai: inventario y valor para ABDMCX0X

Revisión de los 35 ZIP de `_RESOURCES\akai\` y de los ROM de `_RESOURCES\roms\`
que pertenecen a otras familias Akai. Pregunta que responde: ¿merece la pena crear más
modelos o variaciones de `akai_s56_synth`?

Reglas aplicadas, las mismas que en el resto del port:

- Los ZIP y los ROM son **oráculos offline**. No se copia código, tablas, curvas,
  presets, samples ni desensamblado al repo.
- Una licencia GPL/AGPL de un proyecto ajeno no se resuelve leyendo su código:
  se lee la **especificación pública** y se reescribe con nombres y contratos propios.
- La ROM de un sampler Akai de esta época es sistema de control. Ninguna de las
  ROM revisadas contiene el bucle sample-a-sample. Sirve para identificar versión,
  funciones y vocabulario; **no** para sacar curvas DSP.
- `sin medir` sigue siendo `nullopt`, nunca cero (`S950Calibration.h`), y todo
  mapeo nuevo vive en un módulo de curvas con tolerancia declarada.

## 1. Lo que ya tenemos (familia S5000/S6000)

| Recurso | Aporte | Consecuencia |
| --- | --- | --- |
| `XS56K-dev.zip` | Spec SysEx OS 2.10 (560 items, 13 secciones) + manual de 292 páginas convertido a texto | Es la fuente de nombres y límites. Cubre APM y Voweliser, que nuestro contrato de 46 parámetros aún no expone |
| `s5000-tools-main.zip` (MIT) | Editor de programa y multi, formatos `.akp`/`.akm`, catálogo de parámetros generado | Contraste de formato; código no incorporado |
| `S56K-Editor-main.zip`, `S56K-Expanded-Edition-main.zip` | Auto Sample / Auto Loop, firma V1.2 sobre OS 2.14 | Afecta a la **ingesta**, no al DSP del motor |
| `akp-maker-master.zip` (MIT) | Construcción de `.AKP` | Referencia para el convertidor ya cerrado en Fase 4 |
| `Akai - S5000_S6000_OSv214.bin` (1 MiB) | SHA-256 `05E466A7…9402` | Es exactamente la ROM ya analizada. No hay una versión nueva que revisar |

Dato funcional del manual que sí puede ser un **perfil**, no un motor nuevo: la
polifonía es 128 voces mono en S6000 (64 con samples estéreo) y 64 mono / 32
estéreo en un S5000 sin expandir. Nuestro `kMaxVoices = 64` corresponde al caso
S5000 mono o S6000 estéreo. Un perfil de datos podría expresar esa diferencia
sin tocar el tipo de rack ni la semántica de los 46 parámetros.

El `EB20` es una tarjeta opcional y en el S5000 de las pruebas de XS56K no está
instalada: los FX del motor ya son perfiles data-only (`AkaiS56FxProfile.h`) y
no necesitan otro motor.

## 2. Familia S3000XL / S1000: la más rica en oráculos

Proyectos: `s3ked-main.zip`, `sampler-editor-librarian-main.zip`, tres forks
`*S3000XL-VST*`, `akai2sf2`, `akai-disk-tools`, `akai-scd`, `samplerdisc`,
`a_file_explorer`, `vintage-samplerCD-extractor`.

- `s3ked` está verificado **contra un S3000XL real**: 269 parámetros de cabecera,
  35 leyes físicas medidas (Hz, s, dB, cents) y 103 secciones de notas de medición.
  Es el oráculo más valioso, y no es la ROM: es medición en hardware con la
  incertidumbre declarada. Su propia documentación avisa de leyes publicadas y
  después retractadas, así que cualquier número se trata como dato con `measured`
  y tolerancia, no como verdad copy-paste.
- La familia cubre S2000/S2800/S3000/S3000XL/S3200/S3200XL; S1000 comparte
  formato de disco. Un eventual motor `akai_s3k_synth` podría reutilizar
  `RomplerWavePool`, `RomplerVoicePool`, `RomplerBankIndex` y el rack de FX,
  pero **sería un motor nuevo**, con convertidor de `.P3`/imágenes de disco propio.
- ROMs disponibles: S3000XL v1.06 y v1.50 (512 KiB), v2.0 (`S30XLV2N.BIN`,
  512 KiB), S3000/S3200 v2.0 (HIGH/LOW de 128 KiB), CD3000 v2.0 (4×64 KiB).
  Son control; confirman versión y menús, no la respuesta del filtro.
- Los ports VST3 basados en MAME son útiles como **mapa de subsistemas**, no como
  código:GPLv3, panel artwork y patches de MAME quedan fuera.

Veredicto: **modelo nuevo viable y bien documentado**, pero es el proyecto más
grande de los tres candidatos. No compete con el motor actual: lo complementa.

## 3. Familia S900/S950: la que más infraestructura nuestra tiene ya

Proyectos: `Mz950-main.zip`, `madlabz-os-s900-s950-main.zip`, `rj-950-main.zip`,
`nine50-main.zip`, `Z950-main.zip`. ROMs: S900 v1.2a (OS L/M de 16 KiB),
S950 1.0a / 1.2a / 1.2b (LSB/MSB de 32 KiB).

En `ABDShared` ya están, escritos limpios desde el estudio Mz950 (AGPL):

- `SynthCore/S950PatchFields.h`: 38 campos de keygroup + 18 trims de Perform.
- `SynthCore/S950Disk.h`: lectura/escritura de imagen, keygroups y samples.
- `SynthCore/S950Calibration.h` + `S950CalibrationHarness.h`: forma de seis
  curvas y arnés de medición, **sin ningún número inventado**.
- `SynthCore/S950EnvelopeBench.h`: banco de envolventes.
- `DspCore/DspResonantFilter.h`: etapa resonante TPT con AGC; la cascada de
  3 etapas del S950 es decisión de host, no del sustrato compartido.
- `Contracts/s950_patch_fields.json`, `s950_calibration.json` y sus schemas.

El **motor de voz ya está implementado**: `akai_s950_synth` reutiliza todo ese
contrato y el pool de ondas, con una firma sonora distinta (12 bits, filtro de
6º orden, envolventes saltadas). Las curvas de calibración siguen deliberadamente
vacías: se declaran `unmeasured` con tolerancia explícita hasta que el arnés
propio permita medirlas. `nine50` y `Z950` son effects, no samplers: sirven como
contraste de idea (bitcrush/downsample y filtro), nunca como código a portar.

Veredicto: **variante cerrada**; el detalle de motor, convertidor e integración
está en [`13_variante_s950.md`](13_variante_s950.md).

## 4. Descartado por ahora

| Familia | Por qué no |
| --- | --- |
| Z4/Z8 (OS 1.45, 4 MiB), MPC4000 (v1.51, 4 MiB) | Misma línea S5000/S6000 con más funciones; sus diferencias relevantes (time stretch) quedan fuera de v1. Sería un perfil, no un modelo nuevo |
| MPC60/2000/3000 | Arquitectura de pads y motor de batería; no aporta una variante del sampler melódico |
| Extractores de CD/ISO (`akai-scd`, `samplerdisc`, `akai-disk-tools`, …) | Utilidades de ingesta de S1000/S3000; útiles como referencia de formato si se hace el convertidor de la familia S3000, no como motor |
| Shims USB/Win11 (`Aksys-*`) | Problema de driver en Windows, sin contenido DSP |

## 5. Recomendación ordenada

1. **Perfil S5000 vs S6000 dentro del motor actual** — coste mínimo, sin nuevo
   `McxRackEngineType`. Expresa la diferencia de polifonía y deja APM/Voweliser
   fuera de v1 con `measured = false`.
2. **Variante S950** — hecha como `ISoundEngine` data-driven apoyado en los
   contratos que ya existen en `ABDShared`; todas las curvas siguen sin medir y
   con tolerancia declarada.
3. **Familia S3000XL** — mayor catálogo y oráculos de medición más fuertes, pero
   motor y convertidor nuevos. Es la siguiente variante, ahora que la S950 está
   cerrada.

En ningún caso se crea un tipo de rack nuevo por un nombre comercial ni se
incorpora una tabla, curva o preset de los ZIP/ROM. Toda compensación nueva se
deriva con fórmula propia y se valida contra el oráculo con tolerancia declarada.

## Estado

- ZIP revisados: 35. Familias con interés real: S5000/S6000, S3000XL, S900/S950.
- Código, tablas o datos de esos paquetes copiados al repo: **ninguno**.
- ROM reanalizada: la misma OS 2.14 de siempre; sin versiones nuevas que impliquen
  cambiar el contrato actual.
- Variante S950: **implementada** en `ABDShared`/`ABDMCX0X`; detalle y límites en
  [`13_variante_s950.md`](13_variante_s950.md).
- Familia S3000XL: **pendiente**, conservada como siguiente variante planificada.
