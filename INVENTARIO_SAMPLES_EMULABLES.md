# Inventario de samples / ROMs emulables — trabajo pendiente

Fecha: 2026-11-27. Generado por inspección solo-lectura de:

- `D:\desarrollos\ABDSynths\_RESOURCES\roms`
- `D:\desarrollos\ABDSynths\_RESOURCES\synthClones`
- `D:\desarrollos\ABDSynths\_RESOURCES\akai`
- `D:\desarrollos\ABDSynths\_RESOURCES\E-MU`
- `D:\desarrollos\ABDSynths\_RESOURCES\roland`
- `D:\desarrollos\ABDSynths\_RESOURCES\samplers`

No se ha copiado ningún byte de ROM, muestra, tabla, curva ni preset al repositorio. No hay cambios staged ni commits nuevos.

> **Nota (2026-11-30):** las secciones 1–9 son el inventario inicial del 2026-11-27. El estado posterior al corte EOS/EIII, H-chip y S2000 está en §10. Lo que aquí decía «no hay motor EOS», «sin commits» o «no hay corpus EIII» quedó superado; los enunciados se conservan como registro histórico, no como estado vigente.

## 1. Reglas de trabajo para cualquier dominio de esta lista

- Clean-room estricto: los volcados, ZIP/ISO y repositorios de clones sirven **solo** como oráculo/observación externa. Nunca se copian bytes, taps, coeficientes, LUTs, curvas, presets ni desensamblado al repo.
- Volcados y puntos de medida únicamente en `C:\Users\ajaba\AppData\Local\Temp\opencode\<dominio>_oracle`. Si no hay medición propia: `std::nullopt` o declaración explícita `sin medir`, jamás `0`, y tolerancia declarada.
- Primero fórmula propia; luego, si hace falta, correlación documentada como `derived` con `measured=false`.
- Reutilizar `ABDShared`, `RomplerVoicePool`, `RomplerWavePool`, `ISoundEngine`, rack FX y perfiles de datos. Nuevos `.cpp/.h` < 300 líneas; cero heap/locks/E/S en `renderBlock`.
- No ejecutar `build.bat full`; no `git add`, `commit` ni `push`.

## 2. Inventario global

| Directorio | Ficheros | Peso | Extensiones dominantes |
|---|---:|---:|---|
| `roms` | 8426 | 2,7 GB | `.bin` 3049, `.zip` 2167, `.mid` 507, `.wav` 382, `.raw` 174 |
| `synthClones` | 85455 | 3,99 GB | `.h` 17396, `.milk` 9795, `.cpp` 8984, `.wav` 1222 |
| `akai` | 169 | 1,82 GB | `.zip` 55, `.py` 28, `.pdf` 15, `.asm` 13 |
| `E-MU` | 1286 | 0,25 GB | `.ebl` 1252, `.zip` 20, `.exb` 3 |
| `roland` | 4976 | 25,79 GB | `.syx` 833, `.wav` 391, `.zip` 355 |
| `samplers` | 3531 | 8,88 GB | `.wav` 2750, `.ebl` 155, `.akp` 104, `.akm` 90, `.xpm` 52 |

## 3. Lo que ya está resuelto en el repo (no rehacer)

| Capacidad | Referencia en código | Cubre |
|---|---|---|
| Samplers Akai | `ABDShared/Code/SynthEngines/AkaiS56/`, `AkaiS950/`, `AkaiS3K/`, `AkaiZ48/` | S5000/S6000, S950, S3000XL, Z4/Z8 |
| Rompler estructurado | `ABDShared/Code/SynthEngines/StructuredRompler/` | `RomplerVoicePool`, `RomplerWavePool`, bank loader/packer |
| Emax | `ABDShared/Code/SynthEngines/Emax/EmaxSoundEngine.*`, `EmaxWaveSincReader.h` | E-mu Emax II / clásicos |
| LA de Roland | `ABDShared/Code/SynthEngines/LinearArithmetic/La50Types.h` | D-50, D-550, MT-32/CM-32L (NEW/OLD/CM32LN/RA-50), D-110, D-10/D-20, GR-50 |
| Baterías Roland | `ABDShared/Code/SynthEngines/TrDrums/TrDigitalPcmBanks.h` | TR-707, TR-727, TR-505, TR-626 (PCM propio generado) |
| Otros motores | `MinMg/`, `Tb303/`, `Mcs48/` | Minimoog, TB-303, máquinas 8048 |
| Parsers de banco | `ABDShared/Code/SamplerFormats/` | Akai (.akp/.akm/disk/CD/HFE/MDX/NRG), MPC (.xpm), E-mu (`EmuDiskFormat.ts`: EIII/ESI/E4B/E5B/EXB), Ensoniq, Yamaha, Kurzweil, Roland (`RolandS5xxFormat.ts`, `RolandDiskFormat.ts`), SF2, SFZ, DecentSampler, EXS24, HALion, Kontakt, etc. |
| FX derivados | `ABDShared/Code/DspEffects/DspAkaiDerived*.h`, `FxDefaultCatalogue.h`, rack de 4 buses | Reverb/chorus/delay EB16 derivados (`measured=false`) |

Corpus de verificación ya disponible (no requiere motor nuevo):

- `samplers\AKAI - Z8\Z8 factory sounds Keyboard Sounds\` y `... Instruments drums 2\` — 1479 ficheros, 1394,1 MB; `akai\z8\` (1516,1 MB) con `aksys*`, `akz48usb`, `z48v145`, etc.
- `samplers\akai mpc\` — 1767 ficheros, 3415,9 MB (Flex Beat, drum-kit-vault, rusty-drums, vintage-organs, vintage-synth-odyssey, the-reaper, dirty-drummer, electric-bass-3).
- `samplers\AKAI Sxxx\AKAI CD3000 SOUND LIBRARY DPS-280.zip` — 199,3 MB.
- `samplers\Soundfonts\` — 11 `.sf2` más modelos Neuron `.nmsession`/`.scape`/`.sphere`; 398,5 MB.
- `samplers\decent sampler\Decent-Sampler-Samples-main.zip` — 436,2 MB.
- `samplers\multiformato\Best Service ProSamples vol.46 - Flamenco...iso` — 764,5 MB (AIFF/EXS24/HALION/WAV).
- `samplers\kontakt\git\kontakt2mpce-main\` — conversor Kontakt → MPC como referencia de formato.

## 4. Candidatos ordenados por retorno / esfuerzo

### P1 — E-mu EOS E5B0/EXB (recomendado; EIII clásico queda como variante)

| Ítem | Detalle |
|---|---|
| Recursos | `E-MU\EMULATOR III\Vintage Keys\` (727 `.ebl` + 1 `.exb`), `E-MU\EMULATOR III\SP-1200\` (334 `.ebl` + 1 `.exb`), `E-MU\EMULATOR III\PROcussion\`, `E-MU\EMULATOR III\EIIIOS242.zip`, `EIIIXOS210.zip`, `EIII_UST.zip`; `samplers\E-MU (EXB)\Platinum 88 LE\` (155 `.ebl` + 1 `.exb`); `samplers\E-MU LIBRARY\Vol. 17 - Heavy Guitars.iso` (500,3 MB) y su `.zip` (364,2 MB) |
| Comprobación de formato | Los 1411 ficheros `.ebl/.exb` locales tienen cabecera `FORM....E5B0TOC2` y bloques `E5P1`/`E5S1` (EOS E4/E5). **No hay** ningún banco con identificador `EMULATOR THREE`, `EMULATOR 3X` ni `EMU SI-32 v3` en estos directorios: el EIII clásico necesitaría corpus nuevo o conversión previa |
| Documentación local | `_RESOURCES\convertidores\ConvertWithMoss-main\documentation\design\EIII_FORMAT.md`, `EIII_SAMPLE_INDEX_INVESTIGATION.md` y `EMULATORX_FORMAT.md` (solo lectura como referencia de formato; no copiar código ni tablas) |
| Soporte actual | `ABDShared/Code/SamplerFormats/EmuDiskFormat.ts` ya detecta E4B/E5B, E5P1 y EXB (además de EIII/ESI cuando aparezcan); `ABDNeuModMakr/tests/emu_exb_samplepool.test.ts` y `tests/phase32_formats_vintage_disks.test.ts` validan la ruta de importación |
| Hueco | No hay motor EOS/E-mu nuevo en `ABDShared/Code/SynthEngines/`. Falta mapear zonas/capas `E5P1`, filtro H-chip y envolventes al `StructuredRompler` (o extender `EmaxSoundEngine` sin inventar coeficientes) |
| Riesgo | Los `.ebl` son datos de banco, no algoritmo; el DSP queda como `sin medir` hasta tener captura propia. No mezclar E5B0 con EIII: el parser ya los separa |

### P2 — E-mu Proteus / Vintage Keys / SP-1200 (familia contigua)

| Ítem | Detalle |
|---|---|
| Recursos | `roms\Proteus 1 XR w Protologic - v2` (4,12 MB en 10 chips), `roms\E-mu Proteus 1 XR v2`, `roms\E-MU Proteus 1 XR v2`, `roms\E-MU Vintage Keys Plus 2` (2×128 KB), `roms\E-MU Vintage Keys (v1.03)`, `roms\E-mu SP12 Factory Sound ROMs` (6×32 KB), `roms\E-mu SP1200 OS Firmware ROM`, `roms\Emu Drumulator OS/Sound EPROM Collection` |
| Soporte actual | Parsers E-mu y `EmaxSoundEngine`; conversiones `ABDNeuModMakr/tests/akai_*_abdbank.test.ts` como patrón de puente `.abdbank` → motor |
| Hueco | Motor de rompler con capas ROM (LSB/MSB) y leyes de ganancia propias; SP-1200 necesita además la ruta de 12-bit/downsampling derivada, no copiada |
| Riesgo | ROM de sonido ≠ documento de diseño: solo se puede usar como oráculo de escucha fuera del repo |

### P3 — Roland JV-880 / JV-1080 y JD-800 / D-70

| Ítem | Detalle |
|---|---|
| Recursos | `roms\roland_jv1080` (9 MB, 10 chips), `roms\Roland JV880` (4,53 MB, 5 chips), `roms\roland_jd-800_waveroms` (3,25 MB, 4 chips), `roms\roland_d70` (3,25 MB, 9 chips), `roms\Roland_D-70_v1`, `roms\Roland_JD990-ROM_V1*`, `roland\jv\` (408 ficheros, 186 MB, mayoría `.syx`), `roland\mc jv xv\` (226 ficheros, 76,7 MB), `roland\jv880\` |
| Soporte actual | `La50Types.h` cubre LA clásico (D-50/D-110/D-10/GR-50/MT-32); `RolandS5xxFormat.ts`, `RolandDiskFormat.ts` para bancos de sampler |
| Hueco | JV/JD no son perfil LA: requieren motor de PCM + TVF/TVP + FX propio. JD-800/D-70 podrían empezar como extensión de perfil LA con `measured=false` |
| Riesgo | Alto número de parches `.syx`; conviene empezar por un banco pequeño y declarar el resto `sin medir` |

### P4 — Baterías de ROM pequeñas (mejor "victoria rápida" si se quiere empezar por DSP corto)

| Ítem | Detalle |
|---|---|
| Recursos | `roms\Oberheim DMX Stock DX Sounds EPROM dump` (chips de 2–8 KB + `.wav` de referencia), `roms\Oberheim DMX DMX and DX Other Sounds EPROM dump`, `roms\Roland TR-626_Sound_Rom` (256 KB, variante `UnScrambled`), `roms\Roland TR-707 sound ROMs` (4×32 KB + notas), `roms\E-mu SP12 Factory Sound ROMs`, `roms\Casio RZ-1 Stock PCM ROMs` (32 KB + `.wav`), `roms\DigiDrums - Sound ROMS` (8–16 KB + `.wav`), `roms\Bohm Digital Drums EPROM Set...` (8/32 KB), `roms\Alesis HR16 and HR16 OS and Sound EPROM Firmware (various)` (2,06 MB), `roms\Simmons - Sound ROMS`, `roms\LinnDrum Factory ROMs` |
| Soporte actual | `TrDigitalPcmBanks.h` ya genera PCM propio para 707/727/505/626; `Tr808SoundEngine.*`, `Tr909SoundEngine.*` |
| Hueco | Extender el banco digital con modelos DMX/DX, RZ-1, DigiDrums y SP-12 mediante leyes de reconstrucción propias; TR-626 solo como oráculo de escucha, nunca importar su tabla |
| Riesgo | Bajo en tamaño, alto en rigor: cualquier correspondencia byte→muestra debe quedar documentada como observación externa, no como tabla en el repo |

### P5 — Korg M1 / Wavestation / Triton EXB

| Ítem | Detalle |
|---|---|
| Recursos | `roms\Korg_M1_Plus1` (8,34 MB, 18 chips), `roms\Korg Wavestation EX Sample ROM (WS to EX)` (4×512 KB: `WS3P7`…`WS4P0`), `roms\Korg Wavestation EX ROMs`, `roms\Korg_Triton_EXB_PCM01\exbpcm01chip_interleaved.bin` (16 MB), `roms\Korg01RW`, `roms\Korg_DW8000_Waves` |
| Soporte actual | `KorgKmpKsfFormat.ts`, `KorgMultisampleModernFormat.ts` para muestras; ningún motor de ondas/wavetables en `SynthEngines` |
| Hueco | Motor de wavetables con encadenamiento de ondas y crossfade; Triton EXB encaja mejor en el rompler genérico |
| Riesgo | Medio-alto: M1 mezcla AI síntesis con PCM; Wavestation necesita reconciliar wavesequences con `sin medir` |

### P6 — Yamaha SY77/TG77/SY99 y familia PSR/MU

| Ítem | Detalle |
|---|---|
| Recursos | `roms\Yamaha SY77 WaveROM (IC220_8_MSB).BIN` (512 KB), `roms\Yamaha_SY99_ROM_v.1`, `roms\Yamaha_SY99_v.1.57_EPROM-Images`, `roms\Yamaha-TG77+musitronicsPCM_v1`, `roms\Yamaha EX5-EX5R_ROM_FILES_v1.11_1.14` (4 MB), `roms\Yamaha EX7 OS`, `roms\psr2000roms` (25 MB), `roms\yamaha_mu100r` (6 MB), `roms\yamaha_psr350/psr730/psr740` |
| Soporte actual | `YamahaDiskFormat.ts`, `YamahaMotifFormat.ts` para bancos; sin motor AWM/AFM en `SynthEngines` |
| Hueco | AFM (FM) + AWM (PCM) conviviendo; gran superficie de parámetros |
| Riesgo | Alto; recomendable detrás de P1–P4 |

### P7 — Kurzweil K2000/K2500 y Fairlight CMI

| Ítem | Detalle |
|---|---|
| Recursos | `roms\K2000ROMS` (`K2-K2R_AUDIO_V4_0911...bin` 64 KB, `K2000R_KS_CAN_V2.1...bin` 16 KB), `roms\K2500ROMS`, `roms\Kurzv387J`, `roms\Kurzweil K2000 (v3.87J)...`, `roms\Fairlight CMI IIx Roms` (chips pequeños), `roms\Fairlight CMI IIx Disks Image` |
| Soporte actual | `KurzweilFormat.ts`, `FairlightCmiFormat.ts` y tests en `ABDNeuModMakr/tests/phase32_formats_block3.test.ts` ya round-trip |
| Hueco | Voz Kurzweil (SAM + VAST) y capa Fairlight; el volumen de muestras es pequeño, el trabajo está en el modelo de síntesis |
| Riesgo | Medio; buen candidato posterior si se quiere reutilizar el rompler |

## 5. Referencias de clones (arquitectura/validación, **nunca código a copiar**)

| Ruta | Qué aporta |
|---|---|
| `_RESOURCES\synthClones\ca-72-main` | Modelo de circuito Minimoog 1972-73; `plan.md`, `sources.md`, `history.md` como metodología de oráculo |
| `_RESOURCES\synthClones\RE201models-main` | Modelado Roland RE-201: tone stack WDF/VA, saturación de cinta, wow/flutter, spring reverb |
| `_RESOURCES\synthClones\space-echo-fx-experimental-feedback-drive` | RE-201 como FX: retardo Hermite, LFO 0,5/2,1 Hz, feedback coloreado, Age macro |
| `_RESOURCES\synthClones\kr106` | Transcripción MIDI de presets Juno-106 para A/B contra grabaciones |
| `_RESOURCES\synthClones\NeuralDX7-master`, `Dexed` | Referencias FM/DX7 (`Dexed` está vacío en este árbol) |
| `_RESOURCES\synthClones\OB-Xf`, `Odin2`, `surge`, `krate-audio-main` | Arquitectura de motores y DSP en tiempo real; licencias a revisar antes de leer |
| `_RESOURCES\synthClones\rebirth_website-main` | `.rbs` de ReBirth RB-338 como corpus de secuenciación, no de samples |
| `_RESOURCES\synthClones\DEViLBOX-main` | Gran colección `*-wasm`: `ami-sampler-wasm`, `fluidsynth-wasm`, `mda-dx10-wasm`, `re-tape-echo-wasm`, `furnace-pcm-wasm`, etc. Solo índice de ideas |

## 6. Descartado / bajo retorno por ahora

- La mayoría de `roms\` son **solo firmware del OS** (sin PCM útil): útiles para fecha/versión del oráculo, no para emulación de muestras.
- `roland\u110\Roland U-110 (SL-01 Pipe Organ and Harpsicord).7z` (6526,7 MB) y `Roland U-220 ...7z` (9046,1 MB): corpus enorme, sin documentación local de formato y con licencia dudosa; no empezar por aquí.
- `synthClones\DEViLBOX-main` (47440 ficheros, 1796,6 MB) y `surge` (15731 ficheros): peso desproporcionado respecto al beneficio; usar como índice puntual, no como fuente.
- Rehacer TR-707/727/505/626 o LA/D-50: ya están en `TrDrums` y `LinearArithmetic`.

## 7. Checklist de validación al abrir cualquier dominio

1. Carbonizar el oráculo en `C:\Users\ajaba\AppData\Local\Temp\opencode\<dominio>_oracle`; nunca dentro del repo.
2. C++: compilar el target concreto con la caché cmake ya usada, por ejemplo
   `cmake --build 'C:\Users\ajaba\AppData\Local\Temp\opencode\mcx0x_s3k_check' --config Release --target McxPhase10RackChassisTests`
   y ejecutar el `.exe` correspondiente. Para DSP compartido, usar la caché con `ABDSHARED_BUILD_DSPEFFECTS_TESTS=ON` (`ABDShared_DspEffects_Tests.exe`, 1823 comprobaciones de referencia).
3. Motores Akai: `akai_s3k_synth` 41/41 y bank loader 10/10; rack chassis 17/17.
4. Web: `npx vitest run` en `ABDShared` (referencia 855 passed + 1 skipped) y en `ABDMCX0X` (141 passed); `npx tsc --noEmit`.
5. ABDNeuModMakr: suites puntuales `phase32_formats_vintage_disks.test.ts`, `phase32_formats_akai_disk.test.ts`, `emu_exb_samplepool.test.ts`. El `npm test` completo arrastra dos fallos ajenos ya documentados: error TS de `ArrayBufferLike` en `tests/emu_exb_samplepool.test.ts` y timeout de `phase6_units.test.ts`.
6. Auditoría final: `git diff --check` en los tres repos y búsqueda de `65536|0x28F|Q15|tap|Rosetta|oracle` en los ficheros nuevos; solo deben aparecer notas descriptivas, nunca tablas ni coeficientes.

## 8. Índice rápido de rutas citadas

- Recursos: `_RESOURCES\roms`, `_RESOURCES\synthClones`, `_RESOURCES\akai`, `_RESOURCES\E-MU`, `_RESOURCES\roland`, `_RESOURCES\samplers`, `_RESOURCES\convertidores\ConvertWithMoss-main\documentation\design` (todas bajo `D:\desarrollos\ABDSynths\`).
- Código: `ABDShared\Code\SynthEngines\{AkaiS56,AkaiS950,AkaiS3K,AkaiZ48,Emax,LinearArithmetic,TrDrums,StructuredRompler,MinMg,Tb303,Mcs48}`, `ABDShared\Code\SamplerFormats\`, `ABDShared\Code\DspEffects\`.
- Tests: `ABDShared\tests\`, `ABDMCX0X\Tests\`, `ABDNeuModMakr\tests\phase32_*`.
- Documentación previa: `ABDMCX0X\DOCS\AKAI_S5000_S6000\14_variante_s3000xl.md`, `ABDShared\Contracts\akai_s3k_parameter_spec.json`.

## 9. EIII / EOS: parámetros públicos y decisión de motor

Desglose completo en `DOCS\EMU SAMPLERS\README.md` y ficheros `01`–`05` de esa carpeta. El fichero `05` corrige el estado del corpus: ya hay bancos EIII clásicos/ESI en imágenes `EMU3` añadidas a `_RESOURCES\E-MU`.

Fuentes consultadas en internet (solo lectura; PDFs y texto extraído guardados en `C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle`, nunca en el repo):

- EIII Reference Manual: https://synthmania.com/wp-content/uploads/2020/06/EmulatorIII_User_Guide.pdf
- EIIIXP Operations Manual: http://jbemond.free.fr/Emu/Emulator_IIIXP/E-MU_Emulator-IIIXP_Operations_Manual.pdf
- EOS 4.0 Software Manual: https://www.deepsonic.ch/deep/docs_manuals/e-mu_eos_4.0_manual.pdf
- Emulator X3 Reference Manual (descendiente software, solo como referencia conceptual): https://www.deepsonic.ch/deep/docs_manuals/e-mu_emulator_x3_manual.pdf
- `emu3bm` (GPL; estructura de preset/zona y mapeo SFZ, **no copiar código ni tablas**): https://github.com/dagargo/emu3bm
- ChickenSys Emu format info: http://www.chickensys.com/translator/documentation/formatinfo/emu.html

### 9.1 EIII / EIIIX / ESi (familia clásica, `E3B`/disk images)

Un preset contiene zonas `Primary`/`Secondary` por nota (rango MIDI 21–108), con parámetros propios por zona. Los nombres siguientes son de los manuales y del struct de `emu3bm`; las leyes de conversión byte→Hz/s quedan fuera del repo.

- **Preset**: nombre, rangos de velocity de Primary/Secondary, preset enlazado, mapa nota→zona, pitch bend range, controles realtime (Pitch/Mod/Pressure/Pedal/MIDI A/MIDI B + Footswitch 1/2).
- **Zona / capa**: sample ID, original key, tuning ±100 cents, note-on delay (0–1,53 s), chorus, loop/side disable, env mode gate/trigger, solo, nontranspose, rt-enable flags.
- **VCA**: level, pan, envolvente AHDSR.
- **VCF**: cutoff, Q, tracking bipolar, filter env amount, envolvente AHDSR; tipos documentados: 2/4/6-pole lowpass, highpass 2.º/4.º, bandpass 2.º/4.º, contrary bandpass, swept EQ, phaser, flanger lite, vocal y bottom feeder.
- **LFO**: rate 0,08–18,14 Hz, shape tri/seno/sierra/cuadrada, delay, variation y destinos pitch/cutoff/VCA/pan.
- **Aux envelope**: AHDSR con destino conmutable (pitch, pan, LFO rate o uno de los destinos del LFO) y amount bipolar.
- **Velocity→**: aux env, VCA level, VCA attack, pitch, pan, cutoff, Q, filter attack, sample start.
- **Realtime destinations**: Off, Pitch, VCF Cutoff, VCA Level, LFO→Pitch/Cutoff/VCA, Pan, Attack, Crossfade, VCF NoteOn Q; footswitch: Sustain, Cross-Switch, Preset Inc/Dec.
- **Crossfade/Switch**: Off, Velocity, Positional, Realtime; 14 curvas de velocity en el EIII.
- **Sample/loop**: loop start/end, loop on/off, crossfade loop EqPwr/Linear, truncate, sample-rate conversion y FX digitales del módulo Digital Processing.

### 9.2 EOS / E4 / E5 (lo que realmente tienen los `.ebl/.exb` locales)

- **Voice** = uno o más samples + dyn filter + dyn amp + **3 envolventes rate/level de 6 etapas** (A1/A2/D1/D2/R1/R2; filter y aux pueden ir negativas) + **2 LFO** + **24 Cords**.
- **Sample**: original key, tune, volume, pan, key range/fades, velocity range/fades, loop info.
- **Tuning/setup**: transpose, tuning, nontranspose, chorus, delay, start offset, glide, assign mode, solo.
- **Amp**: volumen −96…+10 dB, pan, amp-env depth −96…−48 dB, submix.
- **Filter**: paramétrico y Z-Plane/morph; cutoff, Q, morph y filter env con niveles firmados.
- **LFO 1/2**: rate, delay 0–20 s, 16 shapes + random/S&H, variation, sync key/free; además 2 lag processors (0–10).
- **Cords**: 24 rutas source→destination con amount ±. Sources: key/velocity/release velocity/gate, ruedas, pressure, pedal, MIDI A–H, footswitches, 3 env, 2 LFO, ruido/random, reloj, DC offset y procesadores (sum, abs, diode, flip-flop, quantizer, gain 4x). Destinations: fine pitch, glide, sample start/loop/retrigger, filter freq/reso, amp vol/pan/crossfade, rates/triggers de envolventes y LFO, lag/sum y el propio amount de otros cords. Dos cords fijos: amp env→amp y key→pitch.
- Emulator X3 amplía el modelo a 3 generadores de 64 etapas y 36 cords, pero es software posterior: sirve para entender intención, no para fijar coeficientes del hardware.

### 9.3 Conclusión arquitectónica

**No conviene adaptar `EmaxSoundEngine` tal cual**, aunque es el vecino más cercano: ya tiene H-chip, VCA/VCF AHDSR, Fc/Q/tracking, LFO rate/delay/variation, velocity routings, pan y chorus, pero le faltan las piezas que definen EIII/EOS: doble capa Primary/Secondary por nota, crossfade/switch, flags de loop/side/gate/solo/nontranspose, aux envelope con destino enrutable, note-on delay, preset linking y —en E5B0— envolventes rate/level de 6 etapas y la matriz de 24 cords.

Recomendación: **motor nuevo inspirado**, no fork:

1. `EmuEosSoundEngine` (o `E3SoundEngine` con perfil `kE3`/`kEos`) compuesto sobre `RomplerVoicePool`/`RomplerWavePool`.
2. Reutilizar `DspEmaxHChipFilter` como punto de partida `derived`/`measured=false` y `RomplerEnvelope5Stage` para EIII; añadir un `RomplerEnvelope6StageRateLevel` pequeño para EOS.
3. Añadir un `EmuCordMatrix` POD de 24 entradas, resoluble una vez por nota/bloque, sin heap ni locks en `renderBlock`.
4. El loader TS existente mapea estructura y nombres; las curvas/tablas de conversión quedan como oráculo externo y se sustituyen por fórmulas propias hasta tener medición.

Prioridad práctica: target EOS (`E5B0`) primero, porque ya tiene parser; EIII clásico queda como segundo perfil, ahora con corpus real disponible en las imágenes `EMU3` (ver `DOCS\EMU SAMPLERS\05_nuevo_corpus_y_emax_se.md`).

## 10. Estado posterior al corte (2026-11-30)

| Punto del inventario inicial | Estado real |
|---|---|
| P1: «no hay motor EOS/E-mu nuevo» | `EmuEosSoundEngine` (`eos_synth`, índice `17`), `EmuEosBankLoader`, `emu_eos_parameter_spec.json`, panel y tres suites C++; cableado al host en T14. Leyes propias, `derived`/`measured=false`. |
| P1: «el parser EIII asigna zonas sintéticas» | `E3BankParser.ts` lee zonas Primary/Secondary reales, nombres de muestra, tablas y cadena de `link preset` (tope 8, corte de ciclos, `unison`); `E3SampleNumberRepair.ts` recupera el byte alto truncado en EIIIX/ESI. Un `.abdbank` EIII real cargó en el host y renderizó audio en T15. |
| Emax como vecino reutilizado | `DspEmaxHChipFilter.h` quedó compartido entre Emax y EOS: dominio logarítmico Q8.8 propio, `b0 = poleDelta * 0.25f`, sin `makeup`. El cambio afecta también a Emax. |
| P4: TR-626 | Motor y carátula integrados; siguen sin versionarse `Scripts/drum_maps/roland_tr626.json` y `WebUI/public/banks/PENDING/Roland_TR626_Drums.abdbank`. Pendiente documentado en `DOCS/INTEGRACION_CARATULAS_Y_BANCOS.md` §8. |
| Regla «no `git add`/`commit`/`push`» | Quedó supercedida por petición explícita: hay **commits locales** en los tres repos; **no hay push ni PR**. Sí se sigue respetando: oráculos sólo en `Temp\opencode\<dominio>_oracle`, `sin medir` → `nullopt`, sin `build.bat full`, sin renombrar `.part`. |

Commits locales del corte:

- `ABDShared` (`main`): `1c00d5f` EOS/EIII, `e301f16` H-chip + S2000, `26d242c` timeout hosts, `edf339e` catálogos/contratos, `f687fc0` documentación de integración.
- `ABDMCX0X` (`main`): `d8996c3` rack S2000, `c3bb6f1` cableado EOS, `6d7b065` puentes WebUI/S56, `569e12f` y `7fecdaf` documentación clean-room, `f4b43be` auditoría y carátulas, `38b1e19` nota TR-626.
- `ABDNeuModMakr` (`master`): `c3010af` vendor + guardián `32664`, `039f8f1` emisor `.abdbank` EOS/EIII.

Sigue pendiente: validación A/B con hardware propio (todo el DSP continúa `measured=false`), promoción del banco TR-626 y los candidatos P2–P7. El índice de `ABDMCX0X` tiene además 11 ficheros staged ajenos a este corte (`McxBankLayout*`, `McxAppState`, etc.); no se tocaron.

