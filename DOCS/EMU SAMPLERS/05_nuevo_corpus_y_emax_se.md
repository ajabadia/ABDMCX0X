# Nuevo corpus añadido a `_RESOURCES\E-MU` y manual Emax SE

Fecha: 2026-11-27. Estado: **revisión de corpus**. Nada de este material se ha copiado al repo; las extracciones y los scripts de inspección viven solo en `C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle`.

## 1. `EmaxSEBiosUpgrade.zip`

Contenido del ZIP (6 entradas): `Emax_SE-Bios_Upgrade.pdf`, `EmaxSEBiosUpgrade_files.xml`, `EmaxSEBiosUpgrade_meta.xml`, `EmaxSEBiosUpgrade_meta.sqlite`, `EmaxSEBiosUpgrade_archive.torrent` y `__ia_thumb.jpg`.

**No contiene ROM, disquete ni BIOS.bin**: es un paquete de Internet Archive con el manual, no el software de actualización. El PDF es `Emax SE Update Manual`, Part # FI349 Rev. A, © E-mu 1988, realzado por The Emulator Archive en 2000; 36 páginas (texto extraído al oráculo).

Lo relevante del manual para nuestro trabajo:

| Apartado | Parámetros / hechos documentados |
|---|---|
| Spectrum Synthesis | Sintetizador aditivo: hasta **24 Spectrums** (paleta de 100), **24 Time Slices**, tuning de parciales, amplitude contour, pitch contour, interpolate (crossfade o stepped) entre slices |
| Transform Multiplication | Multiplicación sample-a-sample de los espectros de dos samples |
| Change Sample Rate | Conversión de sample rate dentro del sampler |
| Change Pitch | Conversión digital del pitch original del sample |
| Stack Preset | Hasta **4 presets apilados por tecla** |
| Global MIDI Channel | Canal MIDI global, sin editar preset por preset |
| Load HD Bank through MIDI | Program change para cargar un banco HD entero |
| Realtime /delay | Taper digital lineal (antes exponencial), finer velocity→pitch, **delay 8 ms…8 s**, VCA envelope con respuesta mejorada, MIDI preset change receive, overflow MIDI y trims de canal en EEPROM |
| Otros | CD-ROM (~500 bancos por disco), rack arpeggiator sobre MIDI |

Digital Effects del menú (funciones 1–6): `Gain/Atten`, `Reverse Sound`, `Change SmpRate`, `Change Pitch`, `Transform Mult`, `Spectrum Synth`.

Para el motor: el modo **Stack Preset** es el análogo Emax de las capas Primary/Secondary y de los voices múltiples de EOS; Spectrum Synthesis es un generador propio, no un filtro ni un FX de rack. Ningún coeficiente, curva ni tabla del PDF se traslada al repo; los nombres y rangos son solo descripción de interfaz.

## 2. Otros manuales / firmware añadidos

| Fichero | Contenido comprobado |
|---|---|
| `EMAX-SCSI-Retrofit-Instructions.zip` | PDF de instrucciones de retrofit SCSI para Emax |
| `manualzz-id-1212318.zip` | `1212318.pdf`, 14 páginas: *Sound Authoring Guide* (E-MU PN FI10993 Rev. B). Describe el flujo EOS Ultra → Flash SIMM → Proteus y qué parámetros EOS se conservan: nombre, key/velocity windows, fine tuning, volume, pan y amplifier envelope. Límites: EOS ≥ 4.10, banco ≤ 15,9 MB, ≤ 999 samples y ≤ 1000 presets |
| `manualzz-id-1290538.zip` | `1290538.pdf`, 4 páginas: folleto de XL-7 / MP-7 Command Stations (contexto Proteus, no sampler) |
| `e-mu-eos-files.zip` | Contiene `E-mu EOS Files.zip` con `EOS 4.10.img`, `EOS 4.62.img`, `EOS 4.70.img`, `EOS-FlashPrep.img` (1,44 MB) y sus versiones `.HFE` |
| `eos-3.0b-hfe-exe.zip` | `EOS 300b.HFE`, `EOS300.rar` y `dskfac32.exe` |
| `e-mu-esi-os-v302-firmware.zip` | `EMU - ESI-4000_3.02.zip`, fotos de EPROM y material del programador T48 |
| `e-mu-0202-0404-software-drivers.zip` | ISOs de software manual, production tools, Ableton Live Lite 4 y drivers (`ER\x02` no es ISO9660 estándar) |
| `setup-emulator-x-3-x-64-v-3.0.0.zip` | Instaladores x86/x64 de Emulator X3 3.0.0, drivers PatchMix, `EMULATORX2.ISO` y launcher de activación manual |

Estos archivos son **firmware / software / documentación**: útiles para entender el vocabulario y el arranque, pero no sustituyen a la medición del DSP.

## 3. Cambio importante: ya hay corpus EIII clásico

La afirmación anterior de que no había bancos EIII clásicos queda **corregida**. Muchos `.iso` recién añadidos no son imágenes ISO9660: empiezan con la magia `EMU3`, es decir, usan el sistema de archivos propietario de E-mu documentado en `E4B_FORMAT.md` de ConvertWithMoss. Un lector mínimo de ese filesystem (script solo en el oráculo) lista los ficheros sin extraerlos.

Contenedores confirmados con magia `EMU3`:

- `eiiix-e-mu-systems-volume-1-emulator-standards.zip` → 46 entradas; bancos como `Full Arco String`, `Brass Bank`, `StereoGrandPiano`. **Identificador leído dentro del primer banco: `EMULATOR THREE `**, es decir EIII clásico (`.e3b`), no EIIIX.
- `eiiix-e-mu-systems-volume-3-orchestral.zip` → 49 entradas; `Solo Violin 2`, `Marcato Strgs 4M`, etc. También `EMULATOR THREE `.
- `eiiix-e-mu-systems-volume-5-world-instruments.zip` → 38 entradas.
- `e-mu-sound-library-sampler-cd-rom-eiiix.zip` → 20 entradas (`E3 Main Code`, `E3X Main Code`, `Vol.01 ExamplesX`…).
- `vol.-3-orchestral.zip` → 18 imágenes EMU3 (Vols. 1–17, incluidos ESI-32 y Elements of Sound).
- `recent-places.zip` → 5 imágenes de *Formula 4000*; la examinada contiene bancos `EMU SI-32 v3  ` (ESI).
- `eiii-factory-sounds-vol.-2.7z.zip` → `EIII Factory Sounds Vol. 1.7z` y `Vol. 2.7z`, cada uno con un `.iso` EIII.
- `D:\desarrollos\ABDSynths\_RESOURCES\samplers\E-MU LIBRARY\Vol. 17 - Heavy Guitars.iso` también aparece en este inventario.

Consecuencia: **ya es posible validar el perfil EIII clásico con corpus real** sin esperar a convertir nada. El perfil EOS/E5B0 sigue siendo el target inicial porque es el que ya tenía parser, pero EIII deja de estar bloqueado por falta de muestras.

## 4. Resto del directorio (clasificación rápida)

El directorio tiene **57 ZIP completos (26,17 GB)**, **10 `.part` completos por tamaño pero sin renombrar (49,10 GB)** y 10 `.mdm.json` de seguimiento; total **75,26 GB** y seguía creciendo mientras se inspeccionaba.

| Grupo | Ficheros representativos | Interés |
|---|---|---|
| Documentación / firmware | `EmaxSEBiosUpgrade.zip`, `EMAX-SCSI-Retrofit-Instructions.zip`, `manualzz-id-12*.zip`, `e-mu-eos-files.zip`, `eos-3.0b-hfe-exe.zip`, `e-mu-esi-os-v302-firmware.zip` | Alto: parámetros y arranque |
| EIII / EIIIX / ESI clásico | `eiii-factory-sounds-vol.-2.7z.zip`, `eiiix-e-mu-systems-volume-{1,3,5}*.zip`, `e-mu-sound-library-sampler-cd-rom-eiiix.zip`, `vol.-3-orchestral.zip`, `vol.-1…vol.-16*.zip`, `recent-places.zip`, `e-mu-esi-floppy-collection-v-1.-7z.zip` | Alto: corpus real de bancos |
| Emax | `emax-sweetwater-bundle-kontakt.-7z.zip`, `90ssamplecds-large-collection.-7z.zip` | Medio: derivados Kontakt / SFZ |
| Proteus / EIV / EOS | `proteus-vx.zip`, `proteus-*-preset-library*.zip`, `Proteus_X2_CD_xxx.zip`, `e-mu-proteus-family-preset-libraries.zip`, `e-mu-eiv-series-factory-library.zip.mdm.part` | Medio: vocabulario descendiente |
| Ensoniq (fuera de alcance actual) | `ensoniq-eps.zip`, `ensoniq-eps-16.zip`, `ensoniq-ssd-100-101.zip`, `ensoniq-ts-12.zip.mdm.part` | Bajo ahora; dominio separado |
| No relacionado / ruido | `error` (HTML de error de MaGeSY), `ExiledBot 2 Beta v0.11.0b.zip`, `244_20231211.zip` (BIOS de PS2), `alf-soge.zip` (solo `.nfo`) | Ninguno |

Los `.part` están completos por tamaño según su `.mdm.json`, pero el gestor de descargas todavía no los ha renombrado a `.zip`; conviene no abrirlos hasta que el proceso termine. El mayor es `e-mu-sound-central-esc-library-emulator-x-or-proteus-x_202103.zip.mdm.part` (27,57 GB).

## 5. Reglas aplicadas

- Los PDFs se extrajeron y se leyeron solo en el oráculo temporal; ningún PDF, ROM, tabla ni coeficiente entró en el repo.
- Los scripts `inspect_iso.py`, `list_emu3_fs.py` y `batch_emu3.py` están solo en el oráculo; no se versionan.
- La información de esta ficha es solo nombre de archivo, formato, identificador de banco y semántica de parámetros; no hay bytes de banco ni código de terceros copiado.
- No se modificó ningún banco, no se ejecutó `build.bat full` y no hubo `git add`/`commit`/`push`.
