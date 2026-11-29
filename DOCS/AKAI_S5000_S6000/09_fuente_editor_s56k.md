# 9. Fuente adicional: S56K Editor (paquete de release)

Estado: **revisado**. No se ha tocado código, WebUI ni git.

## Origen y alcance

Fichero revisado:

```text
D:\desarrollos\ABDSynths\_RESOURCES\akai\S56K-Editor-main.zip
```

Es un repositorio de **release files**: 57 archivos, versión 0.12.9 (22 de
noviembre de 2026). Incluye `README.md`, guías Markdown/HTML/PDF, licencias,
capturas y dos ejecutables (`S56K-Editor.exe` e `internal/S56K-AutoSample.exe`).
El `README.md:122` declara explícitamente: *"The Editor's application source
code is private and will not be published here."* No se han analizado los
ejecutables: no aportarían código fuente y no son necesarios para esta decisión.

Es software comunitario independiente, no oficial de Akai. No instala firmware;
la opción `S56K Expanded Edition` (con Auto Sample / Auto Loop) y su
actualizador son productos separados que no están en el ZIP.

## Lo que sí aporta

### Especificación de formatos y transferencia (`docs/FORMATS.md`)

- WAV de PC: mono/estéreo PCM8, PCM16, PCM24, PCM32 o float32, incluidos
  encabezados extensibles equivalentes; comprimidos y multicanal envolvente
  quedan fuera.
- Preparación a RAM: PCM16 a la tasa original, de 1 a 65.535 Hz, **sin
  remuestreo**.
- Bucle genérico de WAV: nota raíz entera, un bucle forward y audio suficiente
  después del final; no admite ajustes fraccionales ni repeticiones por esa vía.
- Metadatos nativos Akai v1/v2: sí reconoce afinación, límites/modo de
  reproducción, cero o un bucle y ajustes fraccionales. Diseños no reconocidos
  se rechazan, no se descartan en silencio.
- Copia editada de WAV: conserva afinación, modo, límites y bucle en exportación
  completa o normalizada. Un recorte rebase límites y bucles; un bucle retenido
  exige **15 muestras después de su fin inclusivo**.
- AKP y AKM no contienen audio: las referencias y los WAV deben viajar juntos.

### Límites de Auto Sample (`docs/FORMATS.md`, `docs/AUTO_SAMPLER_GUIDE.md`)

- Exportación nativa: **AKP + WAV PCM16** a 44,1 o 48 kHz; mono o estéreo.
- Hasta **99 keygroups**, **1–4 capas por velocidad**, rango **A0 (MIDI 21) a
  G9 (MIDI 127)**.
- Un bucle sostenido forward por grabación, compartido por los dos canales
  estéreo; crossfade opcional con curvas lineal y de potencia igual; recorte
  después del bucle con margen de interpolación.
- Procesamiento previo: detección de disparo/silencio, recorte, eliminación de
  DC, normalización y búsqueda de bucle. La ventana de búsqueda se expresa como
  porcentaje de la nota sostenida, no de la cola de release.
- El AKP contiene keygroups, zonas de velocidad y referencias; el WAV contiene
  el sonido. El editor avisa de que la envolvente del keygroup aún requiere
  comprobación de playback en el sampler (`AUTO_SAMPLER_GUIDE.md:376`).

### Conversión de imágenes antiguas (`docs/FORMATS.md`)

Reconoce registros S1000/S3000 en volúmenes Akai, incluidos CD3000, y prepara
programas y samples a AKP/WAV. No importa como instrumentos reproducibles los
Multis legacy, registros de efectos, ajustes de batería, cue/take lists,
grabaciones direct-to-disk ni ficheros OS legacy. Tampoco representa dwell de
bucle finito activo ni múltiples bucles. Esto confirma que la ingesta debe
reportar pérdidas en vez de inventar valores.

### Comportamiento y validación (`README.md`, `docs/USER_GUIDE.md`)

- El editor controla el sampler por la tarjeta USB `IB-S56USB` con WinUSB;
  funciona con OS 2.14 stock y con S56K Expanded Edition. **No es un emulador**.
- La escucha en PC reproduce el audio fuente: **no aplica** afinación Akai,
  límites de reproducción, modos ni ediciones pendientes.
- La comprobación recomendada es pitch, imagen estéreo, release y bucles. El
  propio editor insiste en escuchar el resultado antes de darlo por bueno.

## Lo que NO aporta

- Código fuente del editor ni del firmware.
- Ningún bucle sample-a-sample, filtro, envolvente, LFO ni algoritmo de FX.
- Curvas, coeficientes ni tablas de ningún tipo.
- Esquema binario de AKP/AKM ni definición detallada de comandos SysEx: solo
  describe consecuencias de uso, no el formato bytes.
- Firmware del DSP, BIN de Expanded Edition ni actualizador.
- Nombres de FX nuevos: el catálogo de variantes sigue siendo el de la ROM,
  recogido en `08_fx_rom_vs_rack.md`.
- Nada que cambie el slot 13, `EmaxSoundEngine` como plantilla ni la política
  fórmula → validación → tolerancia.

## Encaje con el plan

| Fase | Aporte del editor | Cambio en el plan |
| --- | --- | --- |
| Fase 0 | Afinación fraccional, modo de reproducción, nota raíz entera, margen de 15 muestras | Añadir estos campos al contrato; marcar `sin medir` lo que no tenga curva numérica |
| Fase 1 / 2 | Ninguno | Sin cambios: mismo motor, mismo slot 13 |
| Fase 3 | Ninguno | Sin cambios: los perfiles FX se derivan como ya está decidido en `08_fx_rom_vs_rack.md` |
| Fase 4 | Límites concretos de AKP/WAV, conversión legacy y reglas de rebase de loops | Usar como restricciones del convertidor offline; rechazar lo no reconocido |
| Fase 5 | El editor tampoco emula afinación/límites/modos en PC; pide escuchar en sampler | Reforzar la verificación auditiva: pitch, estéreo, release, bucles y transiciones entre zonas |

## Decisión

**Sí sirve, pero como especificación de comportamiento e ingesta, no como
fuente de DSP.** Añade detalle útil a las fases 0, 4 y 5; no sustituye al
manual, no aporta curvas y no reduce el trabajo de equivalencia funcional.
No se incorpora código, tablas ni ejecutables del paquete. La línea de
clean-room de `07_plan_sampler.md` sigue intacta.

## Trazabilidad

- ZIP extraído en
  `C:\Users\ajaba\AppData\Local\Temp\opencode\s56k_editor\S56K-Editor-main`,
  fuera del repo.
- Fuente citada: `docs/FORMATS.md`, `docs/AUTO_SAMPLER_GUIDE.md`,
  `docs/USER_GUIDE.md`, `README.md`, `CHANGELOG.md` y `DISCLAIMER.md`.
- No se ha copiado ningún contenido de los ejecutables al repositorio.
