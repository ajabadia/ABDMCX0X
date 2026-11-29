# 11. Recursos públicos de Akai: procedencia, licencias y uso permitido

Este documento cierra el inventario de los ZIP de
`D:\desarrollos\ABDSynths\_RESOURCES\akai\`. Los archivos se descomprimieron
**solo** en `C:\Users\ajaba\AppData\Local\Temp\opencode\akai_resources`, fuera
del repo. No se ha copiado al repo ningún `.cpp`, `.h`, módulo JUCE, tabla,
preset ni muestra procedente de esos paquetes.

## Paquetes revisados en esta pasada

| ZIP | Licencia declarada | Aporte real | Uso en el port |
| --- | --- | --- | --- |
| `XS56K-dev.zip` | **AGPL-3.0** (`LICENSE`) | `akai_s5000_s6000_sysex_spec_2.10.pdf.md`, `akai_s5000_s6000_user_manual.1.21.pdf.md`, cobertura SysEx amplia | **Especificación de comportamiento e ingesta**. No se vendorea ni se enlaza: AGPL sería incompatible con el modelo de distribución de ABDMCX0X |
| `s5000-tools-main.zip` | **MIT** (`LICENSE`, 2026 s5000-tools contributors) | Utilidades y notas de formato de disco/SysEx | Contraste de formato y nombres. Código no incorporado |
| `Akai-S5000-S6000-Editor-main.zip` | **GPL-3.0** (`LICENSE`) | Editor de muestra: rampas de velocidad, keygroups, bucle y límites de usuario | Semántica de edición y validación. Código no incorporado |
| `akp-maker-master.zip` | **MIT** (`LICENSE`, 2019 Neil Kempin) | Construcción de ficheros `.AKP` | Referencia futura de ingesta offline. Código no incorporado |

El directorio contiene **35 ZIP** en total. Los 31 restantes cubren S3000XL,
S900/S950, extractores de disco/ISO, shims de Windows 11 y ports VST. No se
descomprimieron ni se usaron en esta fase: pertenecen a otras familias o a
problemas de montaje de discos, no al núcleo DSP del S5000/S6000.

## Qué se considera especificación y qué no

**Sí se puede usar como especificación:**

- Nombres y semántica de parámetros (`Cutoff Freq`, `Resonance`, `FILTER TYPE`,
  `AMP/FILT/AUX ENVELOPE`, `LFO 1/2`, FX y envíos).
- Límites de formato: hasta 99 keygroups, 1–4 capas por velocidad, rango
  A0–G9, exportación a 44,1/48 kHz, un bucle *forward* con rebase de límites y
  **15 muestras de guarda** tras el final del bucle.
- Estructura SysEx y reglas de rechazo de diseños no reconocidos: un valor
  ausente se declara, no se inventa.

**No se puede incorporar:**

- Código fuente, módulos JUCE, scripts de build ni cabeceras de esos paquetes.
- Tablas, curvas, presets, samples, imágenes ni cadenas literales de interfaz
  copiadas de los editor/VST.
- Ejecutar su código para generar artefactos que acaben versionados sin una
  revisión explícita de licencia. La ROM y estos ZIP son oráculos offline.

## Consecuencia para `akai_s56_synth`

El motor en `ABDShared/Code/SynthEngines/AkaiS56/` está escrito desde cero.
Toda conversión parámetro → dominio físico vive en `AkaiS56Curves.h/.cpp` y se
validó con un oráculo matemático propio antes de mirar implementaciones ajenas.
El filtro usa el primitivo TPT genérico de `ABDShared`, no el H-Chip de Emax ni
ningún módulo de los ZIP anteriores. Los FX se mapearán a perfiles del rack ya
existentes, sin portar algoritmos de estos repositorios.

Si más adelante se decide reutilizar literalmente una porción MIT, hará falta
una decisión explícita: añadir el aviso de copyright correspondiente y
documentar qué fichero y qué función se incorporan. La decisión por defecto es no
hacerlo: la ingesta de `.AKP` se implementará con código propio apoyada en la
especificación pública.

## Estado

- ZIPs: inventariados; cuatro relevantes inspeccionados.
- Código copiado al repo: **ninguno**.
- Licencias GPL/AGPL: **sin impacto**, porque no se enlaza ni se vendorea su
  código.
- Siguiente uso previsto: Fase 4 (convertidor `.AKP`/WAV → `.abdbank`) y
  validación de límites de bucle, siempre como implementación propia.
