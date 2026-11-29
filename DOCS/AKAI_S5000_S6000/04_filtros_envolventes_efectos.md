# 4. Filtros, envolventes y efectos: evidencia en la imagen

Las cadenas siguientes son **nombres de UI/parámetro del propio OS**. Prueban
que la interfaz y el modelo de datos del sampler incluyen estas funciones; no
prueban que el algoritmo DSP correspondiente esté en este binario.

## Filtro y envolventes

| Cadena | Desplazamiento | Uso probable |
| --- | --- | --- |
| `HFILTER` | `0x9FBFE`, `0x9FF86`, `0xA1DE1` | Cabecera de sección de filtro |
| `AMP ENVELOPE` | `0x9FC15`, `0x9FF9D`, `0xA1DF8` | Envolvente de amplitud |
| `FILT ENVELOPE` | `0x9FC33`, `0x9FFBB`, `0xA1E16`, `0xA42C2` | Envolvente de filtro |
| `AUX ENVELOPE` | `0x9FC51`, `0x9FFD9`, `0xA1E34` | Envolvente auxiliar |
| `Cutoff Freq` | `0xA41A1` | Frecuencia de corte |
| `Resonance` | `0xA41BD` | Resonancia |
| `FILTER TYPE` | `0xD00E5`, `0xD07AA` | Selección de tipo de filtro |
| `LFO 1`, `LFO 2`, `LFO Sync`, `LFO Re-trigger` | `0xA13BD`–`0xA185F` | LFOs y sincronización |
| `Delay`, `Delay Mod`, `Rate Mod`, `Depth Mod`, `Modwheel` | `0xA1377`–`0xA1465` | Modulación de LFO |

Las tres repeticiones de `HFILTER`/`AMP ENVELOPE`/`FILT ENVELOPE` encajan con
distintos niveles de edición (programa, multi, etc.).

## Efectos

| Cadena | Desplazamiento | Uso probable |
| --- | --- | --- |
| `REVERB 1` … `REVERB 4` | `0xB8915`–`0xBBBBF` | Cuatro reverbs |
| `Copy Reverb N to multi ?` | `0xB90C1`–`0xB947E` | Copia a multi |
| `Reverb Type`, `Pre-Delay`, `Reverb Decay`, `Reverb Time`, `Reverb Level`, `Reverb Pan` | `0xBBC6F`–`0xBC276` | Parámetros de reverb |
| `DELAY FX` | `0xB9A5A` | Sección de delay |
| `The DELAY FX section is not available` | `0xB9B8A` | Restricción por modelo/opción |
| `Delay Type`, `Delay Time`, `L Delay Time`, `R Delay Time` | `0xBD400`–`0xBDFE7` | Delay estéreo |
| `DELAY/ECHO` | `0xBD51B`, `0xBD76A`, `0xBD885`, `0xBDBEF`, `0xBDFE7` | Títulos de pantalla |
| `CHORUS 1`, `FAST CHORUS`, `SUBTLE CHORUS`, `BUBBLE CHORUS`, `CHORUS WHIRL`, `PHASEY CHORUS` | `0xDC32E`–`0xDC39E` | Preset algorithms de chorus |
| `CHORUS`, `FX1 REVERB`, `FX2 REVERB` | `0xDC972`, `0xDCB2E`, `0xDCB74` | Enrutado FX |
| `TIME STRETCH` | `0xC9146` | Time stretch / pitch shift |

## Tareas y recursos del RTOS

Cadenas en la zona `0xF2200–0xF2400`:

- `TCB_FILTER`
- `TCB_FXSERVICE`
- `TCB_WAVESCRUNGE`
- `TCB_WAVECOMPACT`
- `TCB_MIDIMONITOR`, `TCB_SYSEX`, `TCB_SMFPLAY`, `TCB_SMF SERVICE`
- `RCB_FXDSP`
- `TCB_STARTUP`, `TCB_EDIT`, `TCB_CONTROL`, `TCB_PCOMMAND`, `TCB_USB`, `TCB_SCSI_BACKUP`

`TCB_FILTER` y `TCB_FXSERVICE` muestran que el filtro y los efectos tienen
tareas propias en el sistema operativo. `RCB_FXDSP` nombra un recurso/callback
explícitamente asociado al DSP de FX. `TCB_WAVESCRUNGE` y `TCB_WAVECOMPACT`
apuntan a operaciones sobre datos de samples (compresión / reubicación).

## Qué significa para el port

- La **lista de parámetros** es fiable y útil: se puede usar como checklist de
  funcionalidad a implementar.
- Los **nombres de algoritmos** (`FAST CHORUS`, `BUBBLE CHORUS`, etc.) son una
  especificación de comportamiento aproximada; conviene contrastarlos con el
  manual de usuario y cualquier documentación SysEx pública.
- La **forma de onda exacta**, curvas de reverb y respuesta del filtro no se
  pueden derivar de estas cadenas. Deben diseñarse con métodos propios.
