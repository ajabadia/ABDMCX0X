# 1. Inventario del ROM

## Ficheros

| Fichero | Tamaño | Papel |
| --- | ---: | --- |
| `Akai - S5000_S6000_OSv214.bin` | 1.048.576 B (1 MiB) | Imagen de OS analizada |
| `Akai - S5000_S6000_OSv214.pdf` | 3.380 B | Notas de la versión 2.14 |
| `Akai - S5000_S6000 - OSv2.14.zip` | 410.485 B | Paquete distribuido; el `.bin` ocupa 406.752 B comprimidos |

Ruta real del binario (tiene un nivel más de directorio que la ruta inicial):

```text
D:\desarrollos\ABDSynths\_RESOURCES\roms\Akai - S5000_S6000 - OSv2\
  Akai - S5000_S6000 - OSv2\Akai - S5000_S6000_OSv2.14\Akai - S5000_S6000_OSv214.bin
```

SHA-256 del `.bin`:

```text
05E466A7A19E5ABDE1E53660E0069BF2FB34BB33F705841185883A78B5369402
```

## Notas de versión 2.14 (PDF)

El PDF es un flate stream de una página. Texto extraído: *"Version 2.14 for the
S5/6000 is a maintenance release that fixes the problem where the sampler would
crash when MIDI CONTINUE is received from a sequencer and there are no MIDI Song
Files in the sampler's memory."*

Consecuencia: 2.14 es un **release de mantenimiento**, no un cambio de motor de
audio. La semántica de filtros/envolventes/FX corresponde a la familia S5000/S6000.

## Cadenas ASCII

- 3.816 cadenas de longitud ≥ 6 caracteres en el binario (conteo inicial).
- Volcado local de trabajo: 6.657 líneas de cadenas ≥ 4 caracteres, con
  desplazamiento (`C:\Users\ajaba\AppData\Local\Temp\opencode\akai_s56v214_strings.txt`).
- Primer mensaje en `0x10`: `Self-loading MSDOS-compatible AKAI S4000/S6000 recovery disk.`
- Cadenas de arranque en `0xFC000` y `0xFE000` (`*Protected-Mode*`, `Jump to m...`).

## Entropía por bloque de 64 KiB

| Bloque | Entropía (bits/B) | Ceros | Lectura |
| --- | ---: | ---: | --- |
| `000000–00FFFF` | 5,434 | 35,5 % | Código + datos |
| `010000–08FFFF` | 6,3–6,7 | 8–19 % | Código denso |
| `090000–09FFFF` | 5,084 | 41,6 % | Mezcla |
| `0A0000–0DFFFF` | 4,8–5,5 | 33–45 % | Tablas / cadenas de UI |
| `0E0000–0EFFFF` | 4,109 | 45,5 % | Zona de tablas de 32 bits |
| `0F0000–0FFFFF` | 1,828 | 83,4 % | Boot, messages, tablas pequeñas |

El perfil encaja con una imagen de flash: código ejecutable abajo, datos y
tablas arriba, y un sector de arranque al final. No es un volcado de RAM de
samples.

## Lo que NO contiene

- Samples ni banks de fábrica: viven en RAM/disco del sampler.
- Un volcado legible del firmware del DSP de audio (ver
  [`03_evidencia_dsp_y_coeficientes.md`](03_evidencia_dsp_y_coeficientes.md)).
