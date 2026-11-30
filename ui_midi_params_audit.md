# Auditoría UI ↔ MIDI ↔ DSP de parámetros editables (ABDSynths / ABDMCX0X)

**Fecha:** 2026-11-24
**Modo:** solo lectura. No se editó ni borró código, bancos ni scripts; no hay commits ni pushes.
**Único archivo creado:** `D:\desarrollos\ABDSynths\ABDMCX0X\ui_midi_params_audit.md`.
**Estado base verificado:** `git status --short` sin cambios nuevos respecto al árbol preexistente; solo se añade este informe.

## 0. Convenciones y alcance

Rutas absolutas usadas en las citas:

| Alias | Directorio |
|---|---|
| `SH` | `D:\desarrollos\ABDSynths\ABDShared` |
| `MX` | `D:\desarrollos\ABDSynths\ABDMCX0X` |
| `LA` | `SH\Code\SynthEngines\LinearArithmetic` |
| `ROM` | `SH\Code\SynthEngines\StructuredRompler` |
| `M48` | `SH\Code\SynthEngines\Mcs48` |
| `UI` | `SH\Components\SynthEngines` |
| `HW` | `MX\Source\Hardware` |
| `SC` | `SH\Code\SynthCore` |
| `MOD` | `SH\Code\BankManager\Contracts\Models` |
| `CON` | `SH\Contracts` |
| `WEB` | `MX\WebUI\src` |

Fuentes obligatorias leídas íntegramente o con cobertura verificada: `ISoundEngine.h`; LA50 (`La50Types.h`, `La50ParamCodec.cpp`, `La50SysexCodec.cpp`, `La50SoundEngine.cpp` y módulos DSP); Rompler (`RomplerTypes.h`, `RomplerParamCodec.cpp`, `StructuredRomplerEngine.cpp`, `RomplerPresetSerializer.cpp`); `Mcs48SoundEngine.cpp`; `McxHardwareBridge.{h,cpp}`, `McxHardwareInbound.cpp`, `McxHardwareProfiles.cpp`; `enginePanelRegistry.js`, `genericEnginePanel.js` y todos los specs/views bajo `LinearArithmetic\`, `StructuredRompler\` y `Mcs48\`; `MOD\index.ts` y los 19 modelos TS del directorio; contratos JSON y `hardware_profile.schema.json`.

---

## 1. Tabla resumen por motor / perfil

「Claves」 cuenta **familias de clave** (prefijos genéricos) y, entre paréntesis, claves concretas al expandir prefijos e instancias. CC/NRPN/SysEx se refieren al **cableado real del bridge de hardware**, no a la existencia teórica de un codec.

| Motor / perfil | ParamCodec (familias → concretas) | UI (families → instancias montadas) | CC (bridge) | NRPN (bridge) | SysEx inbound | SysEx outbound | ControlInputs |
|---|---|---|---|---|---|---|---|
| `la50_synth` perfil D-50 (`modelProfile=0`) | 120 → **346** (18 patch + 40 tone + 62 partial; `LA\La50ParamCodec.cpp:22-154`) | 34 specs (`UI\LinearArithmetic\la50ParamSpecs.js:57-97`), ≈66 controles montados por pestaña, **157 claves distintas alcanzables** | **0** en motor; solo GM genérico | **0** en motor | DT1 D-50 `F0 41 00 14 12`, 448 B (`LA\La50SysexCodec.cpp:258-265`) | DT1 D-50 448 B (`:152-170`) | 9 (`LA\La50SoundEngine.h:19-33`, descriptores `LA\La50ParamCodec.cpp:237-245`) |
| `la50_synth` perfil MT-32/CM-32/D-110 (`1..8`) | mismas 120 → 346 + campos MT-32 | **ídem** (UI no distingue perfiles más allá de 2, `la50ParamSpecs.js:7`) | 0 | 0 | MT-32 timbre 246 B (`La50SysexCodec.cpp:286-292`), decode only | **ninguno** (no hay encoder MT-32; `:277-283` solo raw) | 9 |
| `cm32_synth` (mismo C++, `configureAsCm32`) | ídem | mismas specs UI | 0 | 0 | modelo `0x16` | raw 246/256 sin encode | 9 |
| `structured_rompler` (cromático + drum) | 79 plantillas → **1.733** (`ROM\RomplerParamCodec.cpp:75-190`): 12 globales + 7 `filter2` + 14 LFO + 164 `p1..p4` + 1.536 `drum.<0..127>` | 48 familias (47 escritas + 1 leída) → **62** controles montados; 28 specs, 27 con control (`UI\StructuredRompler\romplerParamSpecs.js:70-99`) | **0** directos en motor | **0** directos en motor | **0** (no hay DT1/param-change inbound) | **0** (serializa JSON, no SysEx) | 18 (`ROM\RomplerTypes.h:54-75`, `StructuredRomplerEngine.cpp:14-33`) |
| `mcs48_synth` | 3 → 3 (`M48\Mcs48SoundEngine.cpp:147-160`) | 12 specs, **11 montadas** (8 knobs + 3 botones); `dacQuantize` sin control (`UI\Mcs48\mcs48ParamSpecs.js:128-139`) | 4 declarados en specs UI (7, 72, 73, 5) → **0 aplicados por motor** | 0 | 0 | 0 | 4 (+`None`; `Mcs48SoundEngine.cpp:183-186`) |
| `external_midi`, `abyssmind_synth`, `juno601_synth`, `ms2000_synth` | n/a (caen a `createGenericEnginePanel`) | **4** fijas (`cutoffHz`, `resonance`, `level`, `pan`) (`UI\genericEnginePanel.js:13-18`, fallback en `enginePanelRegistry.js:129`) | via perfil GM | via perfil GM | solo Identity Reply | CC/NRPN | n/a |
| Bridge de hardware / perfiles JSON | `ParameterRegistry.gen.h`: **26** descriptores (`MX\Source\State\ParameterRegistry.gen.h:15,93-120`) | `parameters.gen.ts` espejo de los 26 | CC 7, 10, 70, 91, 93 (`:94,98-103,107-108`) | NRPN 1/32, 1/33, 1/99, 1/100, 1/102 (`:101-106`) | CC 99/98/6 + CC64 (`HW\McxHardwareInbound.cpp:27-53`); SysEx **solo autodetección** (`:110-130`) | CC + NRPN, **sin SysEx** (`HW\McxHardwareBridge.cpp:37-61`) | n/a |

**Totales de perfiles:** C++ carga **35 perfiles / 205 controles** (`SC\HardwareProfileHydrator.cpp:255-279`, inventario verificado en `CON\*.json`); el hydrator TS importa solo **5 perfiles / 34 controles** (`MOD\jsonContractHydrator.ts:9-13,202-204`). Diferencia: **30 perfiles y 171 controles** sin contrato hidratado en el Bank Manager.

### 1.1 Inventario por perfil hardware (35 perfiles hidratables)

`Declarados` cuenta los controles presentes en el JSON; `+GM` son los bindings que el hydrator C++ añade cuando falta su rol canónico (`SC\HardwareProfileHydrator.cpp:23-35,70-91`); `Final` es el total de bindings en C++ tras el fallback. Las columnas CC/NRPN/SysEx cuentan **solo los controles declarados**, no los GM.

| Perfil | Archivo | Declarados | CC | NRPN7 | NRPN14 | SysEx | Manual/None | +GM | Final | Cable real (bridge) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `abd_mcx0x` | `CON\abd_mcx0x.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `abd_sm002` | `CON\abd_sm002.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `behringer_deepmind12` | `CON\behringer_deepmind12.json` | 8 | 8 | 0 | 0 | 0 | 0 | 19 | 27 | CC salida/entrada |
| `behringer_deepmind12d` | `CON\behringer_deepmind12d.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `behringer_deepmind6` | `CON\behringer_deepmind6.json` | 8 | 8 | 0 | 0 | 0 | 0 | 21 | 29 | CC salida/entrada |
| `behringer_jt4000` | `CON\behringer_jt4000.json` | 2 | 2 | 0 | 0 | 0 | 0 | 21 | 23 | CC salida/entrada |
| `behringer_modular_140` | `CON\behringer_modular_140.json` | 12 | 0 | 0 | 0 | 0 | 12 | 21 | 33 | Manual/None sin cable; solo +GM CC |
| `behringer_provs_mini` | `CON\behringer_provs_mini.json` | 4 | 4 | 0 | 0 | 0 | 0 | 21 | 25 | CC salida/entrada |
| `boss_dr5` | `CON\boss_dr5.json` | 7 | 3 | 4 | 0 | 0 | 0 | 18 | 25 | NRPN7 salida/entrada (CC99-98-6; sin CC38) |
| `casio_cz1` | `CON\casio_cz1.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `casio_cz1000` | `CON\casio_cz1000.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `casio_cz101` | `CON\casio_cz101.json` | 6 | 6 | 0 | 0 | 0 | 0 | 21 | 27 | CC salida/entrada |
| `casio_cz5000` | `CON\casio_cz5000.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `generic_midi_synth` | `CON\generic_midi_synth.json` | 4 | 4 | 0 | 0 | 0 | 0 | 21 | 25 | CC salida/entrada |
| `korg_microkorg` | `CON\korg_microkorg.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `korg_ms2000` | `CON\korg_ms2000.json` | 4 | 4 | 0 | 0 | 0 | 0 | 19 | 23 | CC salida/entrada |
| `korg_prophecy` | `CON\korg_prophecy.json` | 4 | 4 | 0 | 0 | 0 | 0 | 21 | 25 | CC salida/entrada |
| `manual_eurorack_vcf` | `CON\manual_eurorack_vcf.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `mock_va_synth` | `CON\mock_va_synth.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `roland_aira_bitrazer` | `CON\roland_aira_bitrazer.json` | 6 | 0 | 0 | 0 | 6 | 0 | 21 | 27 | SysEx declarado; salida/entrada no implementadas |
| `roland_aira_demora` | `CON\roland_aira_demora.json` | 6 | 0 | 0 | 0 | 6 | 0 | 21 | 27 | SysEx declarado; salida/entrada no implementadas |
| `roland_aira_patch_spec` | `CON\roland_aira_patch_spec.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `roland_aira_scooper` | `CON\roland_aira_scooper.json` | 6 | 0 | 0 | 0 | 6 | 0 | 21 | 27 | SysEx declarado; salida/entrada no implementadas |
| `roland_aira_submodules` | `CON\roland_aira_submodules.json` | 71 | 0 | 0 | 0 | 0 | 71 | 21 | 92 | Manual/None sin cable; solo +GM CC |
| `roland_aira_torcido` | `CON\roland_aira_torcido.json` | 6 | 0 | 0 | 0 | 6 | 0 | 21 | 27 | SysEx declarado; salida/entrada no implementadas |
| `roland_d2` | `CON\roland_d2.json` | 5 | 5 | 0 | 0 | 0 | 0 | 16 | 21 | CC salida/entrada |
| `roland_d50` | `CON\roland_d50.json` | 8 | 0 | 0 | 0 | 8 | 0 | 14 | 22 | SysEx declarado; DT1 emitido por `dispatchBinding` (`HW\McxHardwareBridge.cpp:60-69`); inbound solo autodetección |
| `roland_hs60` | `CON\roland_hs60.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `roland_juno106` | `CON\roland_juno106.json` | 8 | 0 | 0 | 0 | 8 | 0 | 21 | 29 | SysEx declarado; salida/entrada no implementadas |
| `roland_juno6` | `CON\roland_juno6.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `roland_juno60` | `CON\roland_juno60.json` | 0 | 0 | 0 | 0 | 0 | 0 | 21 | 21 | solo +GM CC |
| `roland_mc303` | `CON\roland_mc303.json` | 17 | 4 | 13 | 0 | 0 | 0 | 9 | 26 | NRPN7 salida/entrada (CC99-98-6; sin CC38) |
| `roland_mt32` | `CON\roland_mt32.json` | 4 | 0 | 0 | 0 | 4 | 0 | 17 | 21 | SysEx declarado; salida/entrada no implementadas |
| `roland_sc55` | `CON\roland_sc55.json` | 5 | 0 | 5 | 0 | 0 | 0 | 16 | 21 | NRPN7 salida/entrada (CC99-98-6; sin CC38) |
| `yamaha_dx7ii` | `CON\yamaha_dx7ii.json` | 4 | 0 | 0 | 0 | 4 | 0 | 21 | 25 | SysEx declarado; salida/entrada no implementadas |

**Totales de la tabla:** 35 perfiles, **205 declarados**, CC 52, NRPN7 22, NRPN14 0, SysEx 48, Manual/None 83, **+GM 695**, final C++ **900**. Los 48 SysEx pertenecen a 8 perfiles; ya se hidratan y `dispatchBinding()` emite DT1 (`HW\McxHardwareBridge.cpp:60-69`); el inbound solo los usa para autodetección (`HW\McxHardwareInbound.cpp:110-130`). **(Errata 2026-11-24 corregida:** antes 697/902, por la fila `roland_d50` con 16 GM/24 finales; los aliases canónicos de `SemanticRoleHash.h:39-40` hacen colisionar `ReverbSend`/`ChorusMix` con `PartReverbSend`/`PartChorusSend`, dejando 14 GM/22 finales.)

### 1.2 Bindings declarados, uno por uno (205)

Cada fila cita la línea exacta donde aparece `name` dentro del control. `semanticRole` se reporta tal cual; el hydrator C++ puede normalizar aliases (`SC\SemanticRoleHash.h:28-40`).

| Archivo:línea | Perfil | Función | name | semanticRole | Método | Dirección |
|---|---|---|---|---|---|---|
| `CON\behringer_deepmind12.json:76` | `behringer_deepmind12` | `analog_vcf_filter` | VCF Cutoff Frequency | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\behringer_deepmind12.json:88` | `behringer_deepmind12` | `analog_vcf_filter` | VCF Resonance (Q) | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\behringer_deepmind12.json:100` | `behringer_deepmind12` | `analog_vcf_filter` | VCF Slope (2-Pole / 4-Pole) | `FilterMode` | `MIDI_CC` | CC 80 |
| `CON\behringer_deepmind12.json:116` | `behringer_deepmind12` | `analog_vcf_filter` | VCF Bass Boost | `FilterDrive` | `MIDI_CC` | CC 81 |
| `CON\behringer_deepmind12.json:211` | `behringer_deepmind12` | `vcf_adsr_envelope` | Attack Time (A) | `-` | `MIDI_CC` | CC 26 |
| `CON\behringer_deepmind12.json:222` | `behringer_deepmind12` | `vcf_adsr_envelope` | Decay Time (D) | `-` | `MIDI_CC` | CC 27 |
| `CON\behringer_deepmind12.json:233` | `behringer_deepmind12` | `vcf_adsr_envelope` | Sustain Level (S) | `-` | `MIDI_CC` | CC 28 |
| `CON\behringer_deepmind12.json:244` | `behringer_deepmind12` | `vcf_adsr_envelope` | Release Time (R) | `-` | `MIDI_CC` | CC 29 |
| `CON\behringer_deepmind6.json:72` | `behringer_deepmind6` | `analog_vcf_filter` | VCF Cutoff Frequency | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_deepmind6.json:83` | `behringer_deepmind6` | `analog_vcf_filter` | VCF Resonance (Q) | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_deepmind6.json:94` | `behringer_deepmind6` | `analog_vcf_filter` | VCF Slope (2-Pole / 4-Pole) | `-` | `MIDI_CC` | CC 80 |
| `CON\behringer_deepmind6.json:109` | `behringer_deepmind6` | `analog_vcf_filter` | VCF Bass Boost | `-` | `MIDI_CC` | CC 81 |
| `CON\behringer_deepmind6.json:138` | `behringer_deepmind6` | `vcf_adsr_envelope` | Attack Time (A) | `-` | `MIDI_CC` | CC 26 |
| `CON\behringer_deepmind6.json:149` | `behringer_deepmind6` | `vcf_adsr_envelope` | Decay Time (D) | `-` | `MIDI_CC` | CC 27 |
| `CON\behringer_deepmind6.json:160` | `behringer_deepmind6` | `vcf_adsr_envelope` | Sustain Level (S) | `-` | `MIDI_CC` | CC 28 |
| `CON\behringer_deepmind6.json:171` | `behringer_deepmind6` | `vcf_adsr_envelope` | Release Time (R) | `-` | `MIDI_CC` | CC 29 |
| `CON\behringer_jt4000.json:38` | `behringer_jt4000` | `analog_vcf_filter` | Filter Cutoff | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_jt4000.json:39` | `behringer_jt4000` | `analog_vcf_filter` | Resonance | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_modular_140.json:27` | `behringer_modular_140` | `envelope_1` | Attack Time (A) | `-` | `None` | - |
| `CON\behringer_modular_140.json:28` | `behringer_modular_140` | `envelope_1` | Decay Time (D) | `-` | `None` | - |
| `CON\behringer_modular_140.json:29` | `behringer_modular_140` | `envelope_1` | Sustain Level (S) | `-` | `None` | - |
| `CON\behringer_modular_140.json:30` | `behringer_modular_140` | `envelope_1` | Release Time (R) | `-` | `None` | - |
| `CON\behringer_modular_140.json:44` | `behringer_modular_140` | `envelope_2` | Attack Time (A) | `-` | `None` | - |
| `CON\behringer_modular_140.json:45` | `behringer_modular_140` | `envelope_2` | Decay Time (D) | `-` | `None` | - |
| `CON\behringer_modular_140.json:46` | `behringer_modular_140` | `envelope_2` | Sustain Level (S) | `-` | `None` | - |
| `CON\behringer_modular_140.json:47` | `behringer_modular_140` | `envelope_2` | Release Time (R) | `-` | `None` | - |
| `CON\behringer_modular_140.json:61` | `behringer_modular_140` | `lfo` | Frequency Slider | `-` | `None` | - |
| `CON\behringer_modular_140.json:62` | `behringer_modular_140` | `lfo` | Delay Slider | `-` | `None` | - |
| `CON\behringer_modular_140.json:63` | `behringer_modular_140` | `lfo` | Freq Range Switch | `-` | `None` | - |
| `CON\behringer_modular_140.json:64` | `behringer_modular_140` | `lfo` | Waveform Selector | `-` | `None` | - |
| `CON\behringer_provs_mini.json:39` | `behringer_provs_mini` | `analog_curtis_filter` | Filter Cutoff | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_provs_mini.json:40` | `behringer_provs_mini` | `analog_curtis_filter` | Resonance | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_provs_mini.json:41` | `behringer_provs_mini` | `analog_curtis_filter` | Vector Joy X (Waveform Blend A-C) | `-` | `MIDI_CC` | CC 16 |
| `CON\behringer_provs_mini.json:42` | `behringer_provs_mini` | `analog_curtis_filter` | Vector Joy Y (Waveform Blend B-D) | `-` | `MIDI_CC` | CC 17 |
| `CON\boss_dr5.json:42` | `boss_dr5` | `dr5_voice_channel` | Track Level | `PartVolume` | `MIDI_CC` | CC 7 |
| `CON\boss_dr5.json:43` | `boss_dr5` | `dr5_voice_channel` | Track Pan | `PartPan` | `MIDI_CC` | CC 10 |
| `CON\boss_dr5.json:44` | `boss_dr5` | `dr5_voice_channel` | Reverb Depth | `PartReverbSend` | `MIDI_CC` | CC 91 |
| `CON\boss_dr5.json:58` | `boss_dr5` | `dr5_gs_drum_nrpn` | Drum Pitch Coarse | `DrumKeyPitch` | `NRPN` | NRPN 3072 (24/0) |
| `CON\boss_dr5.json:59` | `boss_dr5` | `dr5_gs_drum_nrpn` | Drum TVA Level | `DrumKeyLevel` | `NRPN` | NRPN 3328 (26/0) |
| `CON\boss_dr5.json:60` | `boss_dr5` | `dr5_gs_drum_nrpn` | Drum Panpot | `DrumKeyPan` | `NRPN` | NRPN 3584 (28/0) |
| `CON\boss_dr5.json:61` | `boss_dr5` | `dr5_gs_drum_nrpn` | Drum Reverb Send | `DrumKeyReverbSend` | `NRPN` | NRPN 3712 (29/0) |
| `CON\casio_cz101.json:42` | `casio_cz101` | `dcw_wave_filter` | DCW Envelope Depth | `-` | `MIDI_CC` | CC 16 |
| `CON\casio_cz101.json:53` | `casio_cz101` | `dcw_wave_filter` | Waveform 1 Select | `-` | `MIDI_CC` | CC 17 |
| `CON\casio_cz101.json:88` | `casio_cz101` | `dca_amp_envelope` | Rate 1 (Attack) | `-` | `MIDI_CC` | CC 20 |
| `CON\casio_cz101.json:99` | `casio_cz101` | `dca_amp_envelope` | Rate 2 (Decay) | `-` | `MIDI_CC` | CC 21 |
| `CON\casio_cz101.json:110` | `casio_cz101` | `dca_amp_envelope` | Level 2 (Sustain) | `-` | `MIDI_CC` | CC 22 |
| `CON\casio_cz101.json:121` | `casio_cz101` | `dca_amp_envelope` | Rate 3 (Release) | `-` | `MIDI_CC` | CC 23 |
| `CON\generic_midi_synth.json:27` | `generic_midi_synth` | `filter_section` | VCF Cutoff | `-` | `MIDI_CC` | CC 74 |
| `CON\generic_midi_synth.json:28` | `generic_midi_synth` | `filter_section` | VCF Resonance | `-` | `MIDI_CC` | CC 71 |
| `CON\generic_midi_synth.json:42` | `generic_midi_synth` | `envelope_section` | VCA Attack Time | `-` | `MIDI_CC` | CC 73 |
| `CON\generic_midi_synth.json:43` | `generic_midi_synth` | `envelope_section` | VCA Release Time | `-` | `MIDI_CC` | CC 72 |
| `CON\korg_ms2000.json:43` | `korg_ms2000` | `dsp_multimode_filter` | Filter Cutoff | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\korg_ms2000.json:55` | `korg_ms2000` | `dsp_multimode_filter` | Filter Resonance | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\korg_ms2000.json:67` | `korg_ms2000` | `dsp_multimode_filter` | Filter Type | `FilterMode` | `MIDI_CC` | CC 83 |
| `CON\korg_ms2000.json:98` | `korg_ms2000` | `osc_waveshaper` | Drive / Shape Depth | `DistortionDrive` | `MIDI_CC` | CC 79 |
| `CON\korg_prophecy.json:39` | `korg_prophecy` | `dual_multimode_filter` | Filter 1 Cutoff | `-` | `MIDI_CC` | CC 74 |
| `CON\korg_prophecy.json:50` | `korg_prophecy` | `dual_multimode_filter` | Filter 1 Resonance | `-` | `MIDI_CC` | CC 71 |
| `CON\korg_prophecy.json:61` | `korg_prophecy` | `dual_multimode_filter` | Filter 2 Cutoff | `-` | `MIDI_CC` | CC 75 |
| `CON\korg_prophecy.json:85` | `korg_prophecy` | `waveshaper_nonlinear` | WaveShape Depth | `-` | `MIDI_CC` | CC 79 |
| `CON\roland_aira_bitrazer.json:58` | `roland_aira_bitrazer` | `bitcrush_main` | Sample Rate (GRF 1) | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_bitrazer.json:70` | `roland_aira_bitrazer` | `bitcrush_main` | Bit Depth (GRF 2) | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_bitrazer.json:82` | `roland_aira_bitrazer` | `bitcrush_main` | Filter Cutoff (GRF 3) | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_bitrazer.json:94` | `roland_aira_bitrazer` | `bitcrush_main` | Resonance (GRF 4) | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_bitrazer.json:106` | `roland_aira_bitrazer` | `bitcrush_main` | Dry/Wet (GRF 5) | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_bitrazer.json:118` | `roland_aira_bitrazer` | `bitcrush_main` | Master Volume (GRF 6) | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_demora.json:58` | `roland_aira_demora` | `delay_main` | Delay Time (GRF 1) | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_demora.json:70` | `roland_aira_demora` | `delay_main` | Feedback (GRF 2) | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_demora.json:82` | `roland_aira_demora` | `delay_main` | Modulation (GRF 3) | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_demora.json:94` | `roland_aira_demora` | `delay_main` | Color Filter (GRF 4) | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_demora.json:106` | `roland_aira_demora` | `delay_main` | Dry/Wet (GRF 5) | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_demora.json:118` | `roland_aira_demora` | `delay_main` | Master Output (GRF 6) | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_scooper.json:58` | `roland_aira_scooper` | `scatter_main` | Scatter Type (GRF 1) | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_scooper.json:70` | `roland_aira_scooper` | `scatter_main` | Scatter Depth (GRF 2) | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_scooper.json:82` | `roland_aira_scooper` | `scatter_main` | Pitch Shift (GRF 3) | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_scooper.json:94` | `roland_aira_scooper` | `scatter_main` | Filter Cutoff (GRF 4) | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_scooper.json:106` | `roland_aira_scooper` | `scatter_main` | Dry/Wet (GRF 5) | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_scooper.json:118` | `roland_aira_scooper` | `scatter_main` | Master Level (GRF 6) | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_submodules.json:31` | `roland_aira_submodules` | `filter_24db` | Cutoff Frequency | `-` | `None` | - |
| `CON\roland_aira_submodules.json:40` | `roland_aira_submodules` | `filter_24db` | Resonance Amount | `-` | `None` | - |
| `CON\roland_aira_submodules.json:77` | `roland_aira_submodules` | `filter_18db` | Cutoff Frequency | `-` | `None` | - |
| `CON\roland_aira_submodules.json:86` | `roland_aira_submodules` | `filter_18db` | Resonance Amount | `-` | `None` | - |
| `CON\roland_aira_submodules.json:108` | `roland_aira_submodules` | `filter_12db_hpf` | Cutoff Frequency | `-` | `None` | - |
| `CON\roland_aira_submodules.json:117` | `roland_aira_submodules` | `filter_12db_hpf` | Resonance Amount | `-` | `None` | - |
| `CON\roland_aira_submodules.json:139` | `roland_aira_submodules` | `filter_bpf` | Center Frequency | `-` | `None` | - |
| `CON\roland_aira_submodules.json:148` | `roland_aira_submodules` | `filter_bpf` | Bandwidth (Q) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:170` | `roland_aira_submodules` | `formant_filter` | Vowel Morph | `-` | `None` | - |
| `CON\roland_aira_submodules.json:179` | `roland_aira_submodules` | `formant_filter` | Formant Shift | `-` | `None` | - |
| `CON\roland_aira_submodules.json:201` | `roland_aira_submodules` | `svf_filter` | Cutoff Frequency | `-` | `None` | - |
| `CON\roland_aira_submodules.json:210` | `roland_aira_submodules` | `svf_filter` | Mode Morph | `-` | `None` | - |
| `CON\roland_aira_submodules.json:219` | `roland_aira_submodules` | `svf_filter` | Resonance (Q) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:241` | `roland_aira_submodules` | `tube_clip` | Drive Gain | `-` | `None` | - |
| `CON\roland_aira_submodules.json:250` | `roland_aira_submodules` | `tube_clip` | Bias / Warmth | `-` | `None` | - |
| `CON\roland_aira_submodules.json:272` | `roland_aira_submodules` | `overdrive` | Drive Level | `-` | `None` | - |
| `CON\roland_aira_submodules.json:281` | `roland_aira_submodules` | `overdrive` | Tone / Tilt | `-` | `None` | - |
| `CON\roland_aira_submodules.json:303` | `roland_aira_submodules` | `distortion_hard` | Gain / Distortion | `-` | `None` | - |
| `CON\roland_aira_submodules.json:312` | `roland_aira_submodules` | `distortion_hard` | Clip Threshold | `-` | `None` | - |
| `CON\roland_aira_submodules.json:334` | `roland_aira_submodules` | `bit_crusher` | Bit Depth | `-` | `None` | - |
| `CON\roland_aira_submodules.json:343` | `roland_aira_submodules` | `bit_crusher` | Sample Rate Decimate | `-` | `None` | - |
| `CON\roland_aira_submodules.json:365` | `roland_aira_submodules` | `fuzz_germanium` | Fuzz Intensity | `-` | `None` | - |
| `CON\roland_aira_submodules.json:374` | `roland_aira_submodules` | `fuzz_germanium` | Bias Voltage | `-` | `None` | - |
| `CON\roland_aira_submodules.json:396` | `roland_aira_submodules` | `adsr_envelope` | Attack Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:405` | `roland_aira_submodules` | `adsr_envelope` | Decay Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:414` | `roland_aira_submodules` | `adsr_envelope` | Sustain Level | `-` | `None` | - |
| `CON\roland_aira_submodules.json:423` | `roland_aira_submodules` | `adsr_envelope` | Release Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:445` | `roland_aira_submodules` | `ar_envelope` | Attack Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:454` | `roland_aira_submodules` | `ar_envelope` | Release Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:476` | `roland_aira_submodules` | `lfo_modulator` | LFO Rate / Speed | `-` | `None` | - |
| `CON\roland_aira_submodules.json:485` | `roland_aira_submodules` | `lfo_modulator` | Waveform Select | `-` | `None` | - |
| `CON\roland_aira_submodules.json:507` | `roland_aira_submodules` | `dual_lfo` | LFO 1 Rate | `-` | `None` | - |
| `CON\roland_aira_submodules.json:516` | `roland_aira_submodules` | `dual_lfo` | LFO 2 Rate | `-` | `None` | - |
| `CON\roland_aira_submodules.json:525` | `roland_aira_submodules` | `dual_lfo` | Cross Mod Depth | `-` | `None` | - |
| `CON\roland_aira_submodules.json:547` | `roland_aira_submodules` | `short_delay` | Delay Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:556` | `roland_aira_submodules` | `short_delay` | Feedback | `-` | `None` | - |
| `CON\roland_aira_submodules.json:578` | `roland_aira_submodules` | `long_tape_delay` | Tape Speed / Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:587` | `roland_aira_submodules` | `long_tape_delay` | Feedback Repeats | `-` | `None` | - |
| `CON\roland_aira_submodules.json:596` | `roland_aira_submodules` | `long_tape_delay` | Tape Age / Damping | `-` | `None` | - |
| `CON\roland_aira_submodules.json:618` | `roland_aira_submodules` | `chorus_ensemble` | Chorus Rate | `-` | `None` | - |
| `CON\roland_aira_submodules.json:627` | `roland_aira_submodules` | `chorus_ensemble` | Chorus Depth | `-` | `None` | - |
| `CON\roland_aira_submodules.json:636` | `roland_aira_submodules` | `chorus_ensemble` | Dry/Wet Mix | `-` | `None` | - |
| `CON\roland_aira_submodules.json:658` | `roland_aira_submodules` | `flanger_bbd` | Speed | `-` | `None` | - |
| `CON\roland_aira_submodules.json:667` | `roland_aira_submodules` | `flanger_bbd` | Manual Delay | `-` | `None` | - |
| `CON\roland_aira_submodules.json:676` | `roland_aira_submodules` | `flanger_bbd` | Regeneration (Resonance) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:698` | `roland_aira_submodules` | `phaser_4stage` | LFO Speed | `-` | `None` | - |
| `CON\roland_aira_submodules.json:707` | `roland_aira_submodules` | `phaser_4stage` | Sweep Range | `-` | `None` | - |
| `CON\roland_aira_submodules.json:716` | `roland_aira_submodules` | `phaser_4stage` | Feedback | `-` | `None` | - |
| `CON\roland_aira_submodules.json:738` | `roland_aira_submodules` | `ring_modulator` | Internal Carrier Freq | `-` | `None` | - |
| `CON\roland_aira_submodules.json:747` | `roland_aira_submodules` | `ring_modulator` | Modulation Mix | `-` | `None` | - |
| `CON\roland_aira_submodules.json:769` | `roland_aira_submodules` | `compressor` | Threshold | `-` | `None` | - |
| `CON\roland_aira_submodules.json:778` | `roland_aira_submodules` | `compressor` | Ratio | `-` | `None` | - |
| `CON\roland_aira_submodules.json:787` | `roland_aira_submodules` | `compressor` | Attack Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:796` | `roland_aira_submodules` | `compressor` | Release Time | `-` | `None` | - |
| `CON\roland_aira_submodules.json:818` | `roland_aira_submodules` | `noise_generator` | Noise Color Morph | `-` | `None` | - |
| `CON\roland_aira_submodules.json:827` | `roland_aira_submodules` | `noise_generator` | Output Level | `-` | `None` | - |
| `CON\roland_aira_submodules.json:849` | `roland_aira_submodules` | `sample_and_hold` | Clock Rate | `-` | `None` | - |
| `CON\roland_aira_submodules.json:858` | `roland_aira_submodules` | `sample_and_hold` | Glide / Slew | `-` | `None` | - |
| `CON\roland_aira_submodules.json:880` | `roland_aira_submodules` | `slew_limiter` | Rise Time (Slew Up) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:889` | `roland_aira_submodules` | `slew_limiter` | Fall Time (Slew Down) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:911` | `roland_aira_submodules` | `vca_linear_exp` | Gain / Initial Level | `-` | `None` | - |
| `CON\roland_aira_submodules.json:920` | `roland_aira_submodules` | `vca_linear_exp` | Response Curve (Lin/Exp) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:942` | `roland_aira_submodules` | `mixer_4ch` | Channel 1 Gain | `-` | `None` | - |
| `CON\roland_aira_submodules.json:951` | `roland_aira_submodules` | `mixer_4ch` | Master Output Trim | `-` | `None` | - |
| `CON\roland_aira_submodules.json:973` | `roland_aira_submodules` | `stereo_panner` | Pan Position (L-R) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:982` | `roland_aira_submodules` | `stereo_panner` | Auto-Pan LFO Depth | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1004` | `roland_aira_submodules` | `phase_inverter` | Scale / Inversion (-1 to +1) | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1026` | `roland_aira_submodules` | `pitch_transposer` | Interval Transpose | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1035` | `roland_aira_submodules` | `pitch_transposer` | Direct / Shifted Mix | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1057` | `roland_aira_submodules` | `custom_waveshaper` | Polynomial Order / Drive | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1066` | `roland_aira_submodules` | `custom_waveshaper` | Even/Odd Harmonic Balance | `-` | `None` | - |
| `CON\roland_aira_torcido.json:58` | `roland_aira_torcido` | `distortion_main` | Distortion (GRF 1) | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_torcido.json:70` | `roland_aira_torcido` | `distortion_main` | Tone Control (GRF 2) | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_torcido.json:82` | `roland_aira_torcido` | `distortion_main` | Warmth Bass (GRF 3) | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_torcido.json:94` | `roland_aira_torcido` | `distortion_main` | Low-Pass Filter (GRF 4) | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_torcido.json:106` | `roland_aira_torcido` | `distortion_main` | Dry/Wet (GRF 5) | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_torcido.json:118` | `roland_aira_torcido` | `distortion_main` | Master Volume (GRF 6) | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_d2.json:41` | `roland_d2` | `d2_tvf` | TVF Cutoff | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\roland_d2.json:42` | `roland_d2` | `d2_tvf` | TVF Resonance | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\roland_d2.json:51` | `roland_d2` | `d2_env` | Attack Time | `AmpEnvAttack` | `MIDI_CC` | CC 73 |
| `CON\roland_d2.json:52` | `roland_d2` | `d2_env` | Decay Time | `AmpEnvDecay` | `MIDI_CC` | CC 75 |
| `CON\roland_d2.json:53` | `roland_d2` | `d2_env` | Release Time | `AmpEnvRelease` | `MIDI_CC` | CC 72 |
| `CON\roland_d50.json:28` | `roland_d50` | `la50_tvf` | TVF Cutoff | `FilterCutoff` | `SYSEX` | SysEx 00 00 10 |
| `CON\roland_d50.json:29` | `roland_d50` | `la50_tvf` | TVF Resonance | `FilterResonance` | `SYSEX` | SysEx 00 00 11 |
| `CON\roland_d50.json:38` | `roland_d50` | `la50_tva` | TVA T1 Attack | `AmpEnvAttack` | `SYSEX` | SysEx 00 00 20 |
| `CON\roland_d50.json:39` | `roland_d50` | `la50_tva` | TVA T2 Decay | `AmpEnvDecay` | `SYSEX` | SysEx 00 00 21 |
| `CON\roland_d50.json:40` | `roland_d50` | `la50_tva` | TVA L3 Sustain | `AmpEnvSustain` | `SYSEX` | SysEx 00 00 26 |
| `CON\roland_d50.json:41` | `roland_d50` | `la50_tva` | TVA T5 Release | `AmpEnvRelease` | `SYSEX` | SysEx 00 00 24 |
| `CON\roland_d50.json:50` | `roland_d50` | `la50_fx` | Chorus Balance | `ChorusMix` | `SYSEX` | SysEx 00 02 2F |
| `CON\roland_d50.json:51` | `roland_d50` | `la50_fx` | Reverb Balance | `ReverbSend` | `SYSEX` | SysEx 00 06 1D |
| `CON\roland_juno106.json:46` | `roland_juno106` | `ir3109_vcf_filter` | VCF Cutoff Frequency | `-` | `SYSEX` | SysEx 21 |
| `CON\roland_juno106.json:57` | `roland_juno106` | `ir3109_vcf_filter` | VCF Resonance (Q) | `-` | `SYSEX` | SysEx 22 |
| `CON\roland_juno106.json:68` | `roland_juno106` | `ir3109_vcf_filter` | ENV Mod Intensity | `-` | `SYSEX` | SysEx 23 |
| `CON\roland_juno106.json:92` | `roland_juno106` | `analog_bbd_chorus` | Chorus Mode | `-` | `SYSEX` | SysEx 2F |
| `CON\roland_juno106.json:123` | `roland_juno106` | `vca_adsr_envelope` | Attack Time (A) | `-` | `SYSEX` | SysEx 28 |
| `CON\roland_juno106.json:134` | `roland_juno106` | `vca_adsr_envelope` | Decay Time (D) | `-` | `SYSEX` | SysEx 29 |
| `CON\roland_juno106.json:145` | `roland_juno106` | `vca_adsr_envelope` | Sustain Level (S) | `-` | `SYSEX` | SysEx 2A |
| `CON\roland_juno106.json:156` | `roland_juno106` | `vca_adsr_envelope` | Release Time (R) | `-` | `SYSEX` | SysEx 2B |
| `CON\roland_mc303.json:43` | `roland_mc303` | `tvf_filter` | TVF Cutoff Freq | `FilterCutoff` | `NRPN` | NRPN 160 (1/32) |
| `CON\roland_mc303.json:44` | `roland_mc303` | `tvf_filter` | TVF Resonance | `FilterResonance` | `NRPN` | NRPN 161 (1/33) |
| `CON\roland_mc303.json:58` | `roland_mc303` | `tva_tvf_envelope` | Env Attack Time | `AmpEnvAttack` | `NRPN` | NRPN 227 (1/99) |
| `CON\roland_mc303.json:59` | `roland_mc303` | `tva_tvf_envelope` | Env Decay Time | `AmpEnvDecay` | `NRPN` | NRPN 228 (1/100) |
| `CON\roland_mc303.json:60` | `roland_mc303` | `tva_tvf_envelope` | Env Release Time | `AmpEnvRelease` | `NRPN` | NRPN 230 (1/102) |
| `CON\roland_mc303.json:74` | `roland_mc303` | `vibrato_lfo` | Vibrato Rate | `Lfo1Rate` | `NRPN` | NRPN 136 (1/8) |
| `CON\roland_mc303.json:75` | `roland_mc303` | `vibrato_lfo` | Vibrato Depth | `Lfo1Depth` | `NRPN` | NRPN 137 (1/9) |
| `CON\roland_mc303.json:76` | `roland_mc303` | `vibrato_lfo` | Vibrato Delay | `Lfo1Delay` | `NRPN` | NRPN 138 (1/10) |
| `CON\roland_mc303.json:90` | `roland_mc303` | `fx_sends` | Part Volume | `PartVolume` | `MIDI_CC` | CC 7 |
| `CON\roland_mc303.json:91` | `roland_mc303` | `fx_sends` | Part Pan | `PartPan` | `MIDI_CC` | CC 10 |
| `CON\roland_mc303.json:92` | `roland_mc303` | `fx_sends` | Reverb Depth | `PartReverbSend` | `MIDI_CC` | CC 91 |
| `CON\roland_mc303.json:93` | `roland_mc303` | `fx_sends` | Chorus Depth | `PartChorusSend` | `MIDI_CC` | CC 93 |
| `CON\roland_mc303.json:94` | `roland_mc303` | `fx_sends` | Drum Pitch Coarse | `DrumKeyPitch` | `NRPN` | NRPN 3072 (24/0) |
| `CON\roland_mc303.json:95` | `roland_mc303` | `fx_sends` | Drum TVA Level | `DrumKeyLevel` | `NRPN` | NRPN 3328 (26/0) |
| `CON\roland_mc303.json:96` | `roland_mc303` | `fx_sends` | Drum Panpot | `DrumKeyPan` | `NRPN` | NRPN 3584 (28/0) |
| `CON\roland_mc303.json:97` | `roland_mc303` | `fx_sends` | Drum Reverb Send | `DrumKeyReverbSend` | `NRPN` | NRPN 3712 (29/0) |
| `CON\roland_mc303.json:98` | `roland_mc303` | `fx_sends` | Drum Chorus Send | `DrumKeyChorusSend` | `NRPN` | NRPN 3840 (30/0) |
| `CON\roland_mt32.json:28` | `roland_mt32` | `mt32_tvf` | TVF Cutoff | `FilterCutoff` | `SYSEX` | SysEx 04 00 1A |
| `CON\roland_mt32.json:29` | `roland_mt32` | `mt32_tvf` | TVF Resonance | `FilterResonance` | `SYSEX` | SysEx 04 00 1B |
| `CON\roland_mt32.json:38` | `roland_mt32` | `mt32_tva` | TVA T1 Attack | `AmpEnvAttack` | `SYSEX` | SysEx 04 00 2C |
| `CON\roland_mt32.json:39` | `roland_mt32` | `mt32_tva` | TVA T5 Release | `AmpEnvRelease` | `SYSEX` | SysEx 04 00 30 |
| `CON\roland_sc55.json:37` | `roland_sc55` | `sc55_tvf` | TVF Cutoff | `FilterCutoff` | `NRPN` | NRPN 160 (1/32) |
| `CON\roland_sc55.json:38` | `roland_sc55` | `sc55_tvf` | TVF Resonance | `FilterResonance` | `NRPN` | NRPN 161 (1/33) |
| `CON\roland_sc55.json:47` | `roland_sc55` | `sc55_env` | Attack Time | `AmpEnvAttack` | `NRPN` | NRPN 227 (1/99) |
| `CON\roland_sc55.json:48` | `roland_sc55` | `sc55_env` | Decay Time | `AmpEnvDecay` | `NRPN` | NRPN 228 (1/100) |
| `CON\roland_sc55.json:49` | `roland_sc55` | `sc55_env` | Release Time | `AmpEnvRelease` | `NRPN` | NRPN 230 (1/102) |
| `CON\yamaha_dx7ii.json:42` | `yamaha_dx7ii` | `dual_voice_fm_engine` | Performance Mode | `-` | `SYSEX` | SysEx 50 |
| `CON\yamaha_dx7ii.json:58` | `yamaha_dx7ii` | `dual_voice_fm_engine` | Voice A/B Detune | `-` | `SYSEX` | SysEx 51 |
| `CON\yamaha_dx7ii.json:83` | `yamaha_dx7ii` | `fractional_scaling_vced` | Pitch EG Rate 1 | `-` | `SYSEX` | SysEx 30 |
| `CON\yamaha_dx7ii.json:94` | `yamaha_dx7ii` | `fractional_scaling_vced` | Pitch EG Level 1 | `-` | `SYSEX` | SysEx 31 |
---

## 2. `[SOLO DSP/SYSEX, FALTA EN UI]`

### 2.1 LA50 / CM-32

| Clave exacta | Evidencia DSP/SysEx | Evidencia UI (ausencia) |
|---|---|---|
| `modelProfile` valores **2..8** (`kMt32Old`, `kMt32Later`, `kCm32Ln`, `kRa50`, `kD110`, `kD10`, `kGr50`) | `LA\La50Types.h:9-20`; clamp 0..8 en `LA\La50ParamCodec.cpp:128`; matriz de quirks `La50Types.h:43-53` | `LA50_PROFILES` solo 2 entradas (`UI\LinearArithmetic\la50ParamSpecs.js:7`) → inalcanzables |
| `keyModeRaw`, `chaseMode`, `chaseLevel`, `chaseTime`, `holdMode`, `portaMode`, `afterBend`, `outputMode` | `La50ParamCodec.cpp:130-152`; derivación de `solo*` en `:134-135`; `outputMode` consumido en `La50SoundEngine.cpp:268-275` | no hay spec ni control en `la50ParamSpecs.js:57-97` ni en `La50EnginePanel.js` / `La50ToneView.js` |
| `partialMute`, `pmodAftertouch`, `lfo0.wave`, `lfo0.sync`, `lfo1.*`, `lfo2.*`, `pitchEnv.veloMode`, `pitchEnv.timeKf`, `pitchEnv.t0..t3`, `pitchEnv.l0..l4` | `La50ParamCodec.cpp:69,74,96-112`; SysEx tone common `La50SysexCodec.cpp:74-85` | UI declara specs `lfoDelay`/`pmodLever` (`la50ParamSpecs.js:80,82`) pero solo monta `lfo0.rate`/`pmodLfoDepth` (`La50ToneView.js:26-32,150-153`); el resto sin control |
| 35 u8 de partial + 27 adicionales (62 por instancia): `keyfollow`, `wgLfoMode`, `wgPenvMode`, `wgBendMode`, `waveform`, `pwVelocity`, `pwLfoSelect`, `pwLfoDepth`, `pwAftertouch`, `tvfKeyfollow`, `tvfBiasPoint`, `tvfBiasLevel`, `tvfEnvDepthKf`, `tvfLfoSelect`, `tvfLfoDepth`, `tvfAftertouch`, `tvaBiasPoint1/2`, `tvaBiasLevel1/2`, `tvaLfoSelect`, `tvaLfoDepth`, `tvaAftertouch`, `mt32PenvDepth`, `mt32LfoRate`, `mt32LfoDepth`, `mt32LfoModSens`, `tvfEnv.t0..t4/l0..l3/end/timeKf/velKf`, `tvaEnv.t0..t4/l0..l3/end/timeKf/velKf` | `La50ParamCodec.cpp:22-63`; SysEx partial `La50SysexCodec.cpp:24-67,172-196` | UI monta 12 sufijos de partial (`La50ToneView.js:17-25,147-148`) + 9 subclaves por envolvente, 18 en total al conmutar TVF/TVA (`:33-37,155-172`); faltan 32 de 62 por parcial |
| `name` (patch y tone) | `La50SysexCodec.cpp:71-72,98,131-133,214-216`; `La50Types.h:199,224` | no es clave ParamCodec ni spec UI |
| `isPcm`, `solo`, `soloUpper`, `soloLower` | derivados en `La50ParamCodec.cpp:86,134`; consumidos en `La50SoundEngine.cpp:208-213` y `La50Voice.cpp:93,174` | sin clave ni control |

**Nota crítica:** `serializeLa50StateJson()` siempre codifica D-50 448 B (`La50ParamCodec.cpp:163-164`), por lo que todos los campos MT-32 específicos se pierden al guardar; `deserializeLa50StateJson()` reaplica solo 7 claves por ParamCodec (`:208-214`).

### 2.2 Rompler

| Clave exacta | Evidencia | UI |
|---|---|---|
| `filter.model`, `filter.forceModel`, `poly.maxPartials`, global `level`, `pan` | `ROM\RomplerParamCodec.cpp:159-165`; flatten `UI\StructuredRompler\romplerStateFlatten.js:41-46` | no hay control en `romplerPartialsView.js`, `romplerModView.js` ni `romplerDrumView.js` |
| `velLo`, `velHi` por parcial | `RomplerParamCodec.cpp:118-119`; flatten `:59` | ausentes en `ROMPLER_PARAM_SPECS` (`romplerParamSpecs.js:70-99`) y en las vistas |
| `drum.<n>.delaySend` (NRPN MSB 31 en taxonomía GS) | `visitDrumSlot()` **sí lo acepta** (`ROM\RomplerParamCodec.cpp:140`); taxonomía `CON\UNIVERSAL_SEMANTIC_TAXONOMY.md:214` | `DRUM_KNOBS` no lo incluye (`UI\StructuredRompler\romplerDrumView.js:17-23`) |
| Envolventes `l1` de `p{n}.{amp,flt,pit}.l1` | codec `RomplerParamCodec.cpp:82`, spec `romplerParamSpecs.js:85` | `ENV_SUBKEYS` omite `l1` (`romplerPartialsView.js:19,121`) → spec declarada sin control |
| `filter2.drive` | codec `:176`, flatten `:53` | `F2_KNOBS` sí lo monta (`romplerModView.js:138-141`) pero **falta en el estado por defecto** (`romplerStateFlatten.js:89-95`) |
| `p2..p4` completos, `drum.*`, `coarse`, `fine`, `oneShot`, `pingPong`, `pan`, `drive` defaults | flatten solo define `p1` y 7 globales (`:74-100`) | el host devuelve `0` para claves ausentes (`WEB\bridge\McxPartEngineBridge.ts:74-82`) → knobs arrancan en su mínimo |

### 2.3 MCS-48

| Clave exacta | Evidencia | UI |
|---|---|---|
| `preset` | `M48\Mcs48SoundEngine.cpp:151,159,166-178` | toolbar carga presets por acciones, nunca como parámetro (`UI\Mcs48\mcs48ToolbarView.js:78-115`) |
| `dacQuantize` | no existe en motor (`:147-160`) | **sí** en spec (`mcs48ParamSpecs.js:128-139`) pero sin mount (`mcs48VoiceView.js:50-79`) |

### 2.4 Contratos BankManager con spec de parámetros y sin panel de motor

No hay campo `engineId` en `ModelContract`; la identidad es `modelId` (`MOD\..\ModelContract.ts:91`) y los `typeId` de motor viven en `UI\enginePanelRegistry.js:3,11-68`. Solo 4 `typeId` registran panel propio (`structured_rompler`, `mcs48_synth`, `la50_synth`, `cm32_synth`; `UI\StructuredRompler\structuredRomplerPanel.js:130`, `UI\Mcs48\Mcs48EnginePanel.js:128`, `UI\LinearArithmetic\La50EnginePanel.js:196-197`). El resto de contratos con spec no tienen panel de motor equivalente, aunque algunas specs sí se cargan en el lookup del teclado (`ABDShared\Code\MidiKeyboard\src\parameterLookup.js:104-130`):

| Contrato / spec | Parámetros declarados | Wire declarado | Panel de motor |
|---|---|---|---|
| `behringer-deepmind12` (`MOD\behringer-dm12.ts:59`; `CON\behringer_deepmind12_parameter_spec.json`) | 232 | mayoritariamente `SysEx` + NRPN `0/n` + CC parcial | **ninguno** |
| `behringer-pro800` (`MOD\behringer-pro800.ts:140`; `MOD\Pro800ParameterSchema.ts:35-82`) | 82 (34 continuos, 27 stepped, 8 chord, 12 tuning, `patch-name`) | CC MSB 8..38 / LSB 80..110 en 31 continuos; el resto sin CC | **ninguno** |
| `korg-ms2000` / `microkorg` / `abd-sm002` (`MOD\korg-ms2000.ts:294`; `CON\korg_ms2000_parameter_spec.json`) | 342 | 43 CC; sin NRPN/RPN; `pitchBendRange` es parámetro, no binding | **ninguno** (`ms2000_synth` es solo metadata en `UI\enginePanelRegistry.js:61-67`) |
| `casio-cz101` (`CON\casio_cz101_parameter_spec.json:5`) | 116 reales (la cabecera dice 144) | CC 1, 2, 32 | **ninguno** |
| `roland-juno106` (`CON\roland_juno106_parameter_spec.json:5`) | 14 reales (la cabecera dice 37) | CC 1, 2, 4, 20, 25, 32, 64, 65, 66, 91 | **ninguno** (`juno601_synth` solo metadata, `UI\enginePanelRegistry.js:40-46`) |
| `yamaha-dx7` / `dx7ii` (`MOD\yamaha-dx7.ts:449,626`) | 24 globales + 6×21 oscilador = 150 | solo SysEx de patch; sin CC/NRPN | **ninguno** |
| `korg-prophecy` (`MOD\korg-prophecy.ts:116`) | no resolubles | `parameterSchemaKey: "korg_prophet_parameter_spec"` apunta a un archivo **inexistente** | **ninguno** |
| `roland-d50` (`CON\roland_d50_parameter_spec.json:14-33`) | 20 | CC 7, 74, 71, 73, 72, 91, 93; el resto `None` | panel LA50 sí, pero **sin correspondencia 1:1**: `modelProfile`→`profile`, `keyMode`→`keyMode`, `outputMode`→`outputRouting`, `u_structure`→`structure`, `u_chorusType`→`chorusMode`, `u_p1_tvaEnvT1/T5`→`envT`/`envL` (`UI\LinearArithmetic\La50EnginePanel.js:99,106`, `La50EffectsView.js:84,101`, `La50ToneView.js:113,170`) |
| `boss-dr5`, `roland-mc303`, `roland-d2`, `roland-sc55`, `abd-mcx0x` (`MOD\jsonContractHydrator.ts:9-13`) | 7 + 14 + 5 + 5 + 26 bindings | CC/NRPN (ver §5 y §6) | **ninguno** |

Nota: los parámetros con nombre `pitch_bend_up`, `pitch_bend_down`, `amp-aftertouch`, `filter-aftertouch`, `lfo-aftertouch`, `pitchbend-range` o `pitchbend-target` (`CON\behringer_deepmind12_parameter_spec.json:1161,1190,1397,789,998,1485`; `MOD\Pro800ParameterSchema.ts:46-47,64,76`) **no son bindings** de Pitch Bend ni Aftertouch: su cableado declarado es SysEx/NRPN o no existe (ver §4.4).

---

## 3. `[SOLO UI, FALTA EN MIDI/SYSEX]`

### 3.1 MCS-48 — el caso más grave

El motor solo acepta `attack`, `release` y `preset` (`M48\Mcs48SoundEngine.cpp:147-153`). La UI declara 12 claves (`UI\Mcs48\mcs48ParamSpecs.js:17-151`) y monta 11. Por tanto **9 claves UI no tienen destino C++** en la ruta embebida:

`gain` (`:18-27`), `tuningA4` (`:61-71`), `dcBlocker` (`:73-82`), `velocitySens` (`:84-93`), `glide` (`:95-104`), `diagnosticTone` (`:51-59`), `velocityCurve` (`:106-116`), `dacTolerance` (`:118-127`), `freeze` (`:141-151`).

Cadena: `mcs48VoiceView.js:146` → `McxPartEngineBridge.ts:66-72` → `McxHostBridge.ts:151` → `McxEngineMultiEngine.cpp:188` → `Mcs48SoundEngine.cpp:152` devuelve `false`. En standalone sí funcionan por APVTS (`ABDMCS48SE\WebUI\src\contracts\paramStore.js:99-104`), ruta distinta.

Además:
- **Matriz 8 pasos × 8 campos = 64 valores** (`UI\Mcs48\mcs48MatrixView.js:73-92,102-135`) usa `bridge.setMatrixRow?.()` (`:90,117,135`), ausente en `CON\enginePanelBridge.ts:49-90` y en `WEB\bridge\McxPartEngineBridge.ts` → **no-op en ABDMCX0X**. Solo existe ad-hoc en standalone (`ABDMCS48SE\WebUI\src\main.js:149-154`).
- `onRequestFirmwareDrawer` (`mcs48ToolbarView.js:103-105`) y `loadPresetDialog` sin destino en el bridge embebido.
- CC 7/72/73/5 declarados en `mcs48ParamSpecs.js:22,33,44,99` **no se envían ni reciben** en `Mcs48SoundEngine.cpp`.

### 3.2 Rompler — UI sin cable MIDI

Ninguna de las 47 claves escritas por la UI (`UI\StructuredRompler\romplerParamSpecs.js:129-137`; `romplerPartialsView.js:72-95`; `romplerModView.js:100-151`; `romplerDrumView.js:130-137`) tiene CC, NRPN ni SysEx propio. Todas viajan por `setParam(key, value)` → `RomplerParamCodec::setParam` (`ROM\RomplerParamCodec.cpp:194-197`). El mapeo GS de batería vive solo en contratos/taxonomía y en `MOD\jsonContractHydrator.ts:83-88`, con LSB sustituido por nota para MSB 24..30.

Controles sin clave ni destino:
- Selectores P1–P4 (`romplerPartialsView.js:74-77`), pestañas de env (`:108-111`), filtro de pads / note-jump / MIDI-auto / audición (`romplerDrumView.js:77-86,110-123`): estado local.
- Wave pickers: `assignWaveToTarget` (`UI\StructuredRompler\romplerWavePicker.js:122-128`), no escriben `p{n}.wave` ni `drum.<n>.wave` como clave `setParam`.
- Botón `enable-vec` permanentemente oculto que escribe `structure=3` sin `keyMap` (`romplerModView.js:73,113-116`).
- `mode.drum` solo se **lee** (`structuredRomplerPanel.js:101,110`); la UI no lo escribe (lo hacen preset/host).

### 3.3 LA50

Ninguna de las 346 claves tiene CC o NRPN en el motor. El selector `modelProfile` escribe la clave (`LA\La50ParamCodec.cpp:128`) pero **no ejecuta** `setModelProfile()` (`LA\La50SoundEngine.cpp:41-46`), por lo que no actualiza `preferredBankId_` ni el kernel. Los codecs JS (`UI\LinearArithmetic\la50SysexCodec.js:142,167-187`, `cm32SysexCodec.js:143,164-177`) solo empaquetan/desempaquetan bloques DT1 de 448/246 B; **ninguno implementa param-change ni key→byte**.

### 3.4 Panel genérico

`external_midi`, `abyssmind_synth`, `juno601_synth` y `ms2000_synth` caen a `createGenericEnginePanel` (`enginePanelRegistry.js:129`), que ofrece solo 4 knobs fijos (`genericEnginePanel.js:13-18`) con `bridge.setParam(spec.key, ...)` (`:102`). Para motores con cientos de parámetros reales la cobertura UI es del orden del 1–2 %.

---

## 4. `[RANGO / SEMÁNTICA DIVERGENTE]`

### 4.1 LA50

| Clave | Codec C++ | SysEx / struct | UI |
|---|---|---|---|
| `coarse` | 0..96 (`La50ParamCodec.cpp:23`) | 0..72 (`La50SysexCodec.cpp:26`, `La50Types.h:150`) | 0..96 (`la50ParamSpecs.js:84`) |
| `tvfKeyfollow` | 0..16 (`:30`) | 0..14 (`La50SysexCodec.cpp:33`, `La50Types.h:167`) | sin control |
| `structure` | 0..12 para todos los perfiles (`:81-88`) | D-50 ≤6 (`La50SysexCodec.cpp:73`), MT-32 ≤12 (`:217`) | 13 opciones (`la50ParamSpecs.js:16-26`); bajo D-50 el DSP usa la estructura 6 (`La50Voice.cpp:78,154-156`) |
| `pitchEnv.veloMode` | 0..3 (`:108`) | struct 0..2 (`La50Types.h:135`), D-50 ≤2 (`La50SysexCodec.cpp:74`) | sin control |
| `modelProfile` | 0..8 (`:128`), sin efecto secundario | `setModelProfile` sí lo aplica (`La50SoundEngine.cpp:41-46`) | solo 0/1 (`la50ParamSpecs.js:7`) |

### 4.2 Rompler

| Clave | Codec C++ | UI / serialize / router |
|---|---|---|
| `lfo{n}.target` | 0..5 (`RomplerParamCodec.cpp:97`) | deserialize/DSP 0..3 (`RomplerPresetSerializer.cpp`, `romplerParamSpecs.js:15-16` → 4 opciones) |
| `lfo{n}.shape` | 0..7 (`:91`) | 5 opciones (`romplerParamSpecs.js:14`) |
| `lfo{n}.rate` | 0.005..1280 (`:94`) | UI 0.05..40 (`romplerParamSpecs.js:90`) |
| `drum.<n>.decayMs` | 5..10000 (`:142`) | UI 5..5000 (`romplerParamSpecs.js:93`) |
| `porta.timeMs` | 0..5000 (`:168`) | UI 0..5000 (`romplerParamSpecs.js:89`) pero `McxParamRouter.h:202` limita a **1000** en la ruta CC 56 |
| `reverbSend`, `chorusSend` | editables y serializados (`:138-139`) | **sin efecto audible** en el DSP del kit |
| Defaults | flatten `filterEnvOct` 0, `resonance` 0.1, `cutoffHz` 14000, `level` 1, `lfo2.rate` 1.2 (`romplerStateFlatten.js:53,60,64-65,97`) | specs 2, 0.15, 12000, 0.85, 2.4 (`romplerParamSpecs.js:76,80,74,90`) |
| `p1.filterModel` | default state 5 (`romplerStateFlatten.js:85`) | Segmented arranca en 0 (`romplerPartialsView.js:92`) |

### 4.3 MCS-48

- `attack`: UI 1..100 step 0.1 (`mcs48ParamSpecs.js:45`) vs clamp real **0.2..100** (`Mcs48SoundEngine.cpp:149`).
- `release`: UI 10..500 (`:34`) vs clamp real **5..500** (`:150`).
- Descriptores anuncian offsets `[-1,1]` (`ISoundEngine.h:26-28`) pero `updateVoiceTiming()` limita a **[-0.9,2.0]** (`Mcs48SoundEngine.cpp:141-142`).
- `spec.step` se ignora: `toNorm`/`toRaw` lineales sin cuantizar (`mcs48VoiceView.js:12-19`).
- `serializeStateJson()` escribe `preset`, `attack` y `release` (`:166-167`), pero `deserializeStateJson()` **solo lee `preset`** (`:174-179`).
- `setTransportContext()` vacío (`:206`); `setControlInputs()` indexa por posición, no por descriptor id (`:189-195`).

### 4.4 Contratos / wire methods / capa de perfiles

| Concepto | Valores C++ | Valores TS / JSON |
|---|---|---|
| `ControlWireMethod` | `None, MidiCc, Nrpn7Bit, Nrpn14Bit, SysEx, Manual` (`SC\HardwareProfileContract.h:18-26`); parser `cpp:52-60` | schema enum solo `MANUAL, MIDI_CC, NRPN, SYSEX` (`CON\hardware_profile.schema.json:215-223`) → **`NRPN_14BIT` inválido**; `JsonControlSpec.controlMethod?: string` sin validar (`MOD\jsonContractHydrator.ts:16`); builder TS solo reacciona a `'NRPN'` (`:83-89`) |
| Declaraciones `SysEx` | enum y parser los aceptan (`HardwareProfileContract.h:25`, `HardwareProfileHydrator.cpp:58`) | **48 controles en 8 perfiles** declaran `controlMethod: "SYSEX"`: `roland_d50.json:28-51` (8), `roland_mt32.json:28-39` (4), `roland_juno106.json:48,59,70,94,125,136,147,158` (8), `yamaha_dx7ii.json:44,60,85,96` (4) y 6 en cada AIRA (`roland_aira_bitrazer/torcido/demora/scooper.json:60,72,84,96,108,120`) → se hidratan pero **`dispatchBinding` no emite SysEx** y el inbound solo autodetecta |
| `WireType` registry | `None, CC, Nrpn, SysEx` (`ParameterRegistry.gen.h:75`) | sin `Nrpn14Bit` ni `Manual` |
| CC/NRPN 14-bit | `sendNrpn()` emite CC99→CC98→**CC6** (`HW\McxHardwareBridge.cpp:29-35`); entrada solo CC6 (`McxHardwareInbound.cpp:39-46`) → **nunca CC38 (Data Entry LSB)** | `nrpn` entero único (`jsonContractHydrator.ts:17`) vs `nrpnMsb`/`nrpnLsb` separados (`ParameterRegistry.gen.h:89-90`) |
| Normalización [0,1]→[0,127] | solo `MidiCc`/`Nrpn7Bit` (`SC\HardwareProfileHydrator.cpp:164-176`) | TS escala cualquier método (`jsonContractHydrator.ts:79-82`) → divergencia directa en `NRPN_14BIT`/`SYSEX` |
| Nombres de rol | `PartReverbSend`, `Lfo1Rate`, `DistortionDrive`, `VectorJoystickX`, `PartPan` (`SC\SemanticRoleHash.h:101,105,124,127,134`) | `ReverbSend`, `LfoRate`, `SaturationDrive`, `VectorX`, **`MasterPan`** (`WEB\generated\parameters.gen.ts:246,290,276,114`; `CON\semanticRoles.ts:46-48`) → hashes FNV-1a distintos para el mismo concepto |
| Aliases | 9 normalizaciones en `SemanticRoleHash.h:30-39` | sin equivalente en TS |
| Defaults | GM fallback `PartReverbSend → 0.0` (`HardwareProfileHydrator.cpp:33`) | registry `reverbSend default 40` CC91 (`ParameterRegistry.gen.h:107`) |
| `defaultVal` | schema `hardware_profile.schema.json:259-262`, leído en `cpp:166` | **ausente** en `JsonControlSpec` (`jsonContractHydrator.ts:15-19`) |
| `deviceId` Korg | contratos declaran `0x58` / `KORG_FAMILY_MODEL_ID` / `ABD_MODEL_ID` (`MOD\korg-ms2000.ts:291,481,563`, `korg-prophecy.ts:113`) | `MOD\index.ts:125-127` fuerza `0x10` para fabricante `Korg` |
| Cobertura catálogo | 35 perfiles / 205 controles (`HardwareProfileHydrator.cpp:255-279`) | 5 perfiles / 34 controles (`jsonContractHydrator.ts:9-13,202-204`) |
| Filtro de archivos | documentación dice excluir `*_parameter_spec.json` y `*_modulation_matrix.json` (`HardwareProfileHydrator.h:46-49`), pero `cpp:269` solo excluye `*.schema.json` | — |

**RPN, Pitch Bend y Aftertouch:** no existen como `controlMethod` ni como binding en ninguno de los 35 perfiles. Pitch bend aparece solo como rol (`SC\SemanticRoleHash.h:56-57`, `CON\semanticRoles.ts:63,68`, `MOD\Pro800ParameterSchema.ts:47`) y aftertouch solo en el esquema Pro-800 (`Pro800ParameterSchema.ts:46-47,76`, `Pro800FormatProfiles.ts:31`). `applyInternalSemanticParam()` (`McxHardwareBridge.cpp:63-122`) no despacha ningún hash de pitch bend ni aftertouch. CC64 (sustain) sí se rutea (`McxHardwareInbound.cpp:49-53`) pero **no es aftertouch**.

### 4.5 SC-55 frente a JD-800: cobertura documental ≠ cobertura de parámetros

| Modelo | Presencia real en perfiles/contratos | Consecuencia para UI/MIDI |
|---|---|---|
| `roland_sc55` | Sí: `CON\roland_sc55.json` es uno de los 35 perfiles hidratables. Declara **5 NRPN** en `CON\roland_sc55.json:37-49`: `160 (1/32)`, `161 (1/33)`, `227 (1/99)`, `228 (1/100)`, `230 (1/102)` → roles `FilterCutoff`, `FilterResonance`, `AmpEnvAttack`, `AmpEnvDecay`, `AmpEnvRelease`. Además declara **GS Reset SysEx** en `lifecycle.preSessionSetup` (`:23`) y **CC120** All Sound Off en `:24` y `:27`. | Los 5 NRPN sí llegan a `sendNrpn()`/`processInboundCc()` (`HW\McxHardwareBridge.cpp:29-35`, `HW\McxHardwareInbound.cpp:39-46`), pero `minVal=14`/`maxVal=114` (pasos GS) no se normalizan a `[0,1]` en el hydrator C++ (`SC\HardwareProfileHydrator.cpp:164-176`). El SysEx de `lifecycle` **no es un binding** y `dispatchBinding()` no lo envía. No hay panel de motor SC-55: cae al genérico de 4 knobs (`UI\enginePanelRegistry.js:129`). |
| JD-800 | **No aparece** en `CON\*.json` ni en los 35 perfiles, ni en `MOD\jsonContractHydrator.ts:9-13`. Solo está documentado como rompler PCM en `ABDShared\Docs\integration\LINEAR_ARITHMETIC_ENGINE_INTEGRATION.md:15` y `INTEGRATION_GUIDE.md:368`, y presente en bancos/scripts (`MX\WebUI\public\banks\index.json:66-70`, `MX\Scripts\extract_and_build_jd800_bank.py`, `MX\Scripts\drum_maps\roland_jd_800.json`). | No existe ninguna clave `jd800.*` editable, ni CC/NRPN/SysEx declarado, ni panel. La cobertura es **solo de muestras/ROM**, no de parámetros: cualquier mapeo del GS/SC-55 no debe atribuirse al JD-800 sin contrato propio. |

---

## 5. `[DRUM MODE / MULTI-PARTIAL]`

| Elemento | Estado real | Evidencia |
|---|---|---|
| `mode.drum` | clave de codec, **solo lectura en el panel**; la UI no la escribe | `ROM\RomplerParamCodec.cpp:150-154`; `UI\StructuredRompler\structuredRomplerPanel.js:101,110`; preset/host en `:49,55` |
| 128 slots × 12 sufijos = **1.536 claves** `drum.<0..127>.{muteGroup,coarseKey,triggerMode,level,pan,reverbSend,chorusSend,delaySend,cutoffHz,resonance,decayMs,pitchKeyTrack}` | aceptadas por codec; **8 knobs UI por pad** | `ROM\RomplerParamCodec.cpp:53-73,130-145,186-187`; `UI\StructuredRompler\romplerDrumView.js:17-23,130-137` |
| `drum.<n>.delaySend` | presente en codec (`ROM\RomplerParamCodec.cpp:140`) y en taxonomía GS (`CON\UNIVERSAL_SEMANTIC_TAXONOMY.md:214`), **ausente en UI** | `UI\StructuredRompler\romplerDrumView.js:17-23` |
| Roles `kDrumKeyPitch/Level/Pan/ReverbSend/ChorusSend` | aplicados internamente por hash, pero **no publicados** en `kControlDescriptors` (18 descriptores) | `ROM\StructuredRomplerEngine.cpp:14-33` vs `HW\McxHardwareBridge.cpp:136-145` |
| Salida externa de batería | solo **NRPN**, con `drumKey` (nota remapeada) ocupando el LSB; nunca CC ni SysEx | `McxHardwareBridge.cpp:194-225,247-264` |
| Entrada NRPN de batería | `findDrumByNrpnMsb(msb7)` + `inputToSlot[lsb7]` + `applyInternalDrumParam(..., dataVal)`; el byte de nota se inyecta como `rawMidiByte` para pitch/pan | `HW\McxHardwareInbound.cpp:83-94`; `McxHardwareBridge.cpp:136-145` |
| Perfil `boss_dr5.json` | 3 CC (7, 10, 91) + 4 NRPN (3072, 3328, 3584, 3712) en canal 10 | `CON\boss_dr5.json:32,41-45,48,57-62,85`; `MOD\jsonContractHydrator.ts:9-13` |
| 4 parciales `p1..p4` | 41 sufijos × 4 = 164 claves; la UI solo permite seleccionar P1–P4 con estado local, sin writes de selección | `RomplerParamCodec.cpp:181-182`; `romplerPartialsView.js:74-77` |
| Estructura 0..3 / `structure=3` | UI segmented + botón oculto; sin CC/NRPN | `romplerPartialsView.js:72`; `romplerModView.js:73,113-116` |
| `partialMute` LA50 (0..3) e `isPcm` | derivados de `structure`; DSP recalcula `isPcm` desde `kStructureSpecs`, ignorando el campo | `La50ParamCodec.cpp:86`; `La50Voice.cpp:93,174` |
| Matriz MCS-48 | 8 pasos × 8 campos = 64 valores, **sin destino en host embebido** | `mcs48MatrixView.js:73-92,102-135,90,117,135`; `enginePanelBridge.ts:49-90`; `McxPartEngineBridge.ts` |
| Modulación visual | Rompler aplica modulación por clave (`romplerModView.js:176`, `romplerDrumView.js:172`); MCS-48 `setModulation` vacío | `Mcs48EnginePanel.js:91-93` |

---

## 6. Cadena de hidratación y pérdida de información

**TypeScript:** 5 JSON importados estáticamente (`MOD\jsonContractHydrator.ts:9-13`) → cast a `JsonProfileContract[]` (`:202-204`) → `hydrateHardwareProfileContract` (`:96-200`) → `hydratedContractMap` (`:207`) → `getModelContract` con fallback (`MOD\index.ts:57-59`) → `getMidiConfig` (`:117-134`).

**C++:** `HW\McxHardwareProfiles.cpp:19-25` → `HardwareProfileHydrator::loadDirectory` (`SC\HardwareProfileHydrator.cpp:255-279`) → `hydrateFromJsonString` (`:192-237`) → `hydrateControl` (`:127-178`) → GM fallback (`:233` → `:70-91`) → `rebuildLookupTables` (`SC\HardwareProfileContract.h:91-131`).

**Entrada:** `HW\McxHardwareInbound.cpp:105-173` → `processInboundCc` (`:22-70`) / `handleCompleteInboundNrpn` (`:72-103`) → `applyInternalSemanticParam` / `applyInternalDrumParam` (`McxHardwareBridge.cpp:63-146`).

**Salida:** `HW\McxHardwareBridge.cpp:24-35` (CC / NRPN CC99-98-6) → `dispatchBinding` (`:37-61`: rama CC `:56-57`, rama NRPN `:58-60`, **sin rama SysEx**).

**Se pierde de forma demostrable:** `semanticRole` en el Bank Manager TS (`JsonControlSpec` no lo declara); `roleHash` (solo C++); `defaultVal`, `unit`, `options`, `type`, `index`; `lifecycle`, `routingGuide`, `blockType`, `suggestedStimulus`, `measurementRecipe`; `bankManagement` completo en C++; `sysexAddress` en TS; `encoding` y `checksumAlgorithm` distintos de `ROLAND_7BIT` en C++; `dumpCommandHex`/`requestCommandHex` en C++; `isSoftsynth` en C++; y **los 48 controles `SYSEX` declarados en 8 perfiles** (`roland_d50.json:28-51`, `roland_mt32.json:28-39`, `roland_juno106.json:48-158`, `yamaha_dx7ii.json:44-96`, AIRA `:60-120`): se hidratan en C++ pero `dispatchBinding` no los emite y el inbound solo los usa para `autoDetectFromIdentityReply` (`McxHardwareInbound.cpp:127`); en TS `controlMethod` es un `string` sin validar y el builder solo reacciona a `'NRPN'` (`jsonContractHydrator.ts:16,83-89`), por lo que esos 48 controles tampoco se construyen en el Bank Manager.

---

## 7. Priorización accionable

### P0 — Correcciones funcionales con pérdida de audio o de control (hacer primero)

1. **MCS-48: exponer las 9 claves UI huérfanas en `Mcs48SoundEngine::setParamByKey`** y cuadrar rangos (`M48\Mcs48SoundEngine.cpp:147-160`, `UI\Mcs48\mcs48ParamSpecs.js:17-151`). Archivos futuros: `M48\Mcs48SoundEngine.cpp/.h`, `M48\Mcs48VoiceState.h`, tests en `MX\Tests\Mcs48EngineTests.cpp`.
2. **MCS-48: implementar `setMatrixRow` en el bridge embebido** o degradar la matriz a solo-lectura con aviso (`WEB\bridge\McxPartEngineBridge.ts`, `CON\enginePanelBridge.ts:49-90`, `UI\Mcs48\mcs48MatrixView.js:90,117,135`). Archivos futuros: `WEB\bridge\McxPartEngineBridge.ts`, nuevo `M48\Mcs48MatrixState.h`, `MX\Source\Plugin\McxEngineBridgeHelpers.h`.
3. **MCS-48: deserializar `attack`/`release`** y aplicar `TransportContext` (`:174-179`, `:206`). Archivos futuros: `Mcs48SoundEngine.cpp`, `M48\Mcs48SerializerTests.cpp`.
4. **Rompler: añadir `drum.<n>.delaySend`** a `DRUM_KNOBS` (el codec ya lo acepta en `ROM\RomplerParamCodec.cpp:140`) y publicar roles `kDrumKey*` en `kControlDescriptors` (`ROM\StructuredRomplerEngine.cpp:14-33`, `UI\StructuredRompler\romplerDrumView.js:17-23`). Archivos futuros: los tres anteriores + `CON\UNIVERSAL_SEMANTIC_TAXONOMY.md`.
5. **LA50: sincronizar `modelProfile` con `setModelProfile`** y `keyMode` con `keyModeRaw` (`LA\La50ParamCodec.cpp:128-137`, `LA\La50SoundEngine.cpp:41-46`). Archivos futuros: `La50ParamCodec.cpp`, `LA\La50EngineTests.cpp`.
6. **Unificar el vocabulario de wire method** (`NRPN_14BIT`: schema/`jsonContractHydrator.ts:83` ↔ `HardwareProfileContract.h:23`; `SYSEX`: 48 controles en 8 perfiles, hidratados pero no despachados en `McxHardwareBridge.cpp:56-60`; `sysexAddress` ausente en `JsonControlSpec`, `jsonContractHydrator.ts:15-19`). Archivos futuros: `CON\hardware_profile.schema.json`, `MOD\jsonContractHydrator.ts`, `SC\HardwareProfileHydrator.cpp`, `HW\McxHardwareBridge.cpp/.h` (nueva rama `sendSysEx`/`applySysEx`).

### P1 — Divergencias de rango, defaults y semántica (impacto en edición y sonido)

7. Rompler: `lfo.target` 0..5 vs 0..3, `shape` 5 vs 8, `rate` 40 vs 1280, `decayMs` 5000 vs 10000, `porta.timeMs` CC56 1000 vs 5000 (`RomplerParamCodec.cpp:91,94,97,142,168`; `romplerParamSpecs.js:14-16,90,93`; `MX\Source\Core\McxParamRouter.h:202`). Archivos futuros: `romplerParamSpecs.js`, `McxParamRouter.h`.
8. Rompler: defaults divergentes y estados incompletos (`romplerStateFlatten.js:53,60,64-65,85,89-100` vs `romplerParamSpecs.js:74,76,80,90`). Archivo futuro: `romplerStateFlatten.js` + `WEB\bridge\McxRomplerStateFlatten.ts`.
9. Rompler: dar efecto audible a `reverbSend`/`chorusSend` del kit o marcarlos como no funcionales (`RomplerParamCodec.cpp:138-139`). Archivos futuros: `ROM\RomplerVoice.cpp`, `ROM\StructuredRomplerEngine.cpp`.
10. LA50: unificar `coarse` 96↔72 y `tvfKeyfollow` 16↔14 (`La50ParamCodec.cpp:23,30` vs `La50SysexCodec.cpp:26,33`) y el clamp de `structure` por perfil (`:81-88`). Archivos futuros: `La50ParamCodec.cpp`, `LA\La50LutTables.h`.
11. LA50: conservar campos MT-32 en `serializeStateJson()` (actualmente fuerza D-50 448 B, `La50ParamCodec.cpp:163-164`). Archivos futuros: `La50ParamCodec.cpp/.h`, `LA\La50SysexCodec.cpp` (nuevo encoder MT-32) y `UI\LinearArithmetic\la50SysexCodec.js`.
12. Nombres de rol: adoptar un único conjunto canónico y aliases en TS (`SC\SemanticRoleHash.h:30-39,101-134` vs `CON\semanticRoles.ts:46-68` y `WEB\generated\parameters.gen.ts:114,246,276,290`). Archivos futuros: `CON\semanticRoles.ts`, `WEB\generated\parameters.gen.ts` (regenerar desde `ParameterRegistry.gen.h`).
13. `defaultVal` y `sysexAddress` en `JsonControlSpec` (`MOD\jsonContractHydrator.ts:15-19`), y escalado condicional por método (`:79-82`). Archivos futuros: `jsonContractHydrator.ts`, `MOD\index.ts`.
14. `deviceId` Korg forzado a `0x10` (`MOD\index.ts:125-127`). Archivo futuro: `MOD\index.ts`.
15. SC-55: normalizar los rangos GS `14..114` de los 5 NRPN a `[0,1]` o transportar la escala al binding, y excluir el GS Reset de `lifecycle` del cable de parámetros (`CON\roland_sc55.json:23-24,37-49`; `SC\HardwareProfileHydrator.cpp:164-176`). Archivos futuros: `roland_sc55.json`, `HardwareProfileHydrator.cpp`, `HW\McxHardwareBridge.cpp/.h`.

### P2 — Cobertura, descubrabilidad y deuda de contratos

16. Elevar el catálogo TS de 5 a los 35 perfiles / 205 controles que ya carga C++ (`MOD\jsonContractHydrator.ts:9-13,202-204`; `HardwareProfileHydrator.cpp:255-279`). Archivos futuros: `jsonContractHydrator.ts`, nuevo script generador en `MX\Scripts\`.
17. Corregir el filtro de `loadDirectory()` para excluir `*_parameter_spec.json` y `*_modulation_matrix.json` según lo documentado (`HardwareProfileHydrator.h:46-49` vs `cpp:269`). Archivos futuros: `HardwareProfileHydrator.cpp/.h`.
18. Añadir soporte explícito (y declararlo como **no implementado** donde corresponda) para RPN, Pitch Bend y Aftertouch en `ControlWireMethod`, schema, TS y `applyInternalSemanticParam()` (`HardwareProfileContract.h:18-26`; `CON\hardware_profile.schema.json:215-223`; `McxHardwareBridge.cpp:63-122`). Archivos futuros: los cuatro anteriores + `CON\semanticRoles.ts`.
19. Implementar CC38 (Data Entry LSB) para `Nrpn14Bit` en `sendNrpn()` y `processInboundCc()` (`McxHardwareBridge.cpp:29-35`; `McxHardwareInbound.cpp:39-46`). Archivos futuros: ambos + `HW\McxHardwareBridge.h` (`McxInboundNrpnState`).
20. Exponer en UI los 7 perfiles LA50 inalcanzables y los 32 sufijos de partial/Tone sin control (`UI\LinearArithmetic\la50ParamSpecs.js:7,57-97`; `La50ToneView.js:17-37,147-172`; `La50Types.h:9-20`). Archivos futuros: `la50ParamSpecs.js`, `UI\LinearArithmetic\la50ToneView.js`, `la50EnginePanel.js`, `la50EffectsView.js`.
21. Sustituir el panel genérico de 4 knobs por specs derivadas del `ParameterRegistry.gen.h` de 26 descriptores para `external_midi`, `abyssmind_synth`, `juno601_synth` y `ms2000_synth` (`UI\genericEnginePanel.js:13-18`; `enginePanelRegistry.js:129`). Archivos futuros: `genericEnginePanel.js`, generador `WEB\generated\parameters.gen.ts`.
22. Añadir `l1` al editor de envolventes Rompler y defaults para `p2..p4`/drum (`UI\StructuredRompler\romplerPartialsView.js:19,121`; `romplerStateFlatten.js:74-100`). Archivos futuros: ambos.
23. Corregir `setControlInputs()` de MCS-48 para indexar por `id` de descriptor y no por posición (`Mcs48SoundEngine.cpp:189-195`), y sincronizar `diagnosticTone`/`velocityCurve` en `sync()` (`mcs48VoiceView.js:100-106,112,191-205`). Archivos futuros: `Mcs48SoundEngine.cpp`, `mcs48VoiceView.js`, `Mcs48EnginePanel.js:91-93`.
24. Declarar JD-800 como perfil/contrato explícito **o** documentar que solo tiene cobertura de muestras, para impedir que se le atribuyan los NRPN GS de SC-55 (`ABDShared\Docs\integration\LINEAR_ARITHMETIC_ENGINE_INTEGRATION.md:15`, `INTEGRATION_GUIDE.md:368`, `MX\WebUI\public\banks\index.json:66-70`). Archivos futuros: nuevo `CON\roland_jd800.json`, `MOD\jsonContractHydrator.ts`, `UI\enginePanelRegistry.js`.

---

## 8. Conclusión

- **LA50** es el motor con mayor riqueza de parámetros (346 claves) pero su UI cubre ~34 specs y carece de cualquier cable CC/NRPN; la serialización pierde los perfiles MT-32.
- **Rompler** tiene 1.733 claves editables y una UI notablemente completa (48 familias, 62 controles), pero **ninguna** de ellas tiene mapeo MIDI propio; el canal de hardware solo conoce CC/NRPN genéricos y roles semánticos, sin SysEx.
- **MCS-48** presenta la ruptura más severa: 9 de 11 parámetros UI no existen en el motor embebido y la matriz de 64 valores es un no-op.
- **La capa de perfiles** tiene tres vocabularios incompatibles de `wire method`, no soporta RPN/Pitch Bend/Aftertouch ni CC38, y mantiene catálogos TS (5) y C++ (35) divergentes.
- Ninguno de los tres motores implementa **SysEx inbound de parameter change**; el SysEx entrante solo se usa para autodetección por Identity Reply (`HW\McxHardwareInbound.cpp:110-130`).

## 9. Apéndice de inventario exacto de claves

Este apéndice despliega, uno por uno, los prefijos y sufijos que en §1 aparecen agrupados. Todas las claves son literales aceptadas por el `ParamCodec` correspondiente; la expansión indicada es el número de claves concretas que el motor puede direccionar.

### 9.1 LA50 / CM-32 — 120 plantillas → 346 claves concretas

Expansión: **18 claves de patch** + **164 plantillas de tono** × 2 tonos (`u.`/`l.`) = **346**. Prefijos de tono resueltos en `LA\La50ParamCodec.cpp:126-127`; cuerpo de patch en `:128-160`; parciales en `:22-41,57-63`; tono en `:67-112`.

#### 9.1.1 Claves de patch (18)

| Clave exacta | Definición |
|---|---|
| `modelProfile` | `LA\La50ParamCodec.cpp:128-160` |
| `keyMode` | `LA\La50ParamCodec.cpp:128-160` |
| `keyModeRaw` | `LA\La50ParamCodec.cpp:128-160` |
| `splitPoint` | `LA\La50ParamCodec.cpp:128-160` |
| `upperBalance` | `LA\La50ParamCodec.cpp:128-160` |
| `outputMode` | `LA\La50ParamCodec.cpp:128-160` |
| `reverbType` | `LA\La50ParamCodec.cpp:128-160` |
| `reverbBalance` | `LA\La50ParamCodec.cpp:128-160` |
| `totalVolume` | `LA\La50ParamCodec.cpp:128-160` |
| `portaSwitch` | `LA\La50ParamCodec.cpp:128-160` |
| `portaTime` | `LA\La50ParamCodec.cpp:128-160` |
| `portaMode` | `LA\La50ParamCodec.cpp:128-160` |
| `holdMode` | `LA\La50ParamCodec.cpp:128-160` |
| `bendRange` | `LA\La50ParamCodec.cpp:128-160` |
| `afterBend` | `LA\La50ParamCodec.cpp:128-160` |
| `chaseMode` | `LA\La50ParamCodec.cpp:128-160` |
| `chaseLevel` | `LA\La50ParamCodec.cpp:128-160` |
| `chaseTime` | `LA\La50ParamCodec.cpp:128-160` |

#### 9.1.2 Plantillas de tono (164 por tono; `u.` y `l.` las duplican a 328)

| Clave exacta (sin `u.`/`l.`) | Definición |
|---|---|
| `p1.coarse` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.fine` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.keyfollow` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.wgLfoMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.wgPenvMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.wgBendMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.waveform` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pcmWave` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pulseWidth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pwVelocity` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pwLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pwLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.pwAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfCutoff` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfResonance` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfKeyfollow` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfBiasPoint` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfBiasLevel` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnvDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnvVelo` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnvDepthKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaLevel` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaVeloRange` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaBiasPoint1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaBiasLevel1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaBiasPoint2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaBiasLevel2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.mt32PenvDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.mt32LfoRate` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.enabled` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.mt32LfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.mt32LfoModSens` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.t0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.t1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.t2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.t3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.t4` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.l0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.l1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.l2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.l3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.end` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.timeKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvfEnv.velKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.t0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.t1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.t2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.t3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.t4` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.l0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.l1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.l2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.l3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.end` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.timeKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p1.tvaEnv.velKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.coarse` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.fine` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.keyfollow` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.wgLfoMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.wgPenvMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.wgBendMode` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.waveform` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pcmWave` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pulseWidth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pwVelocity` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pwLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pwLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.pwAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfCutoff` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfResonance` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfKeyfollow` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfBiasPoint` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfBiasLevel` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnvDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnvVelo` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnvDepthKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaLevel` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaVeloRange` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaBiasPoint1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaBiasLevel1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaBiasPoint2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaBiasLevel2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaLfoSelect` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaLfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaAftertouch` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.mt32PenvDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.mt32LfoRate` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.enabled` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.mt32LfoDepth` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.mt32LfoModSens` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.t0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.t1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.t2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.t3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.t4` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.l0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.l1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.l2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.l3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.end` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.timeKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvfEnv.velKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.t0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.t1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.t2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.t3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.t4` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.l0` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.l1` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.l2` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.l3` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.end` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.timeKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `p2.tvaEnv.velKf` | `LA\La50ParamCodec.cpp:22-41,57-63,79-80` |
| `structure` | `LA\La50ParamCodec.cpp:68-95` |
| `pmodLfoDepth` | `LA\La50ParamCodec.cpp:68-95` |
| `pmodLever` | `LA\La50ParamCodec.cpp:68-95` |
| `keyShift` | `LA\La50ParamCodec.cpp:68-95` |
| `lowEqGain` | `LA\La50ParamCodec.cpp:68-95` |
| `highEqGain` | `LA\La50ParamCodec.cpp:68-95` |
| `partialMute` | `LA\La50ParamCodec.cpp:68-95` |
| `balance` | `LA\La50ParamCodec.cpp:68-95` |
| `masterFine` | `LA\La50ParamCodec.cpp:68-95` |
| `lowEqFreq` | `LA\La50ParamCodec.cpp:68-95` |
| `highEqFreq` | `LA\La50ParamCodec.cpp:68-95` |
| `highEqQ` | `LA\La50ParamCodec.cpp:68-95` |
| `chorusType` | `LA\La50ParamCodec.cpp:68-95` |
| `chorusRate` | `LA\La50ParamCodec.cpp:68-95` |
| `chorusDepth` | `LA\La50ParamCodec.cpp:68-95` |
| `chorusBalance` | `LA\La50ParamCodec.cpp:68-95` |
| `pmodAftertouch` | `LA\La50ParamCodec.cpp:68-95` |
| `lfo0.wave` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo0.rate` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo0.delay` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo0.sync` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo1.wave` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo1.rate` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo1.delay` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo1.sync` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo2.wave` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo2.rate` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo2.delay` | `LA\La50ParamCodec.cpp:96-112` |
| `lfo2.sync` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.veloMode` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.timeKf` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.t0` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.t1` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.t2` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.t3` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.l0` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.l1` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.l2` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.l3` | `LA\La50ParamCodec.cpp:96-112` |
| `pitchEnv.l4` | `LA\La50ParamCodec.cpp:96-112` |

Ejemplos concretos tras aplicar el prefijo: `u.p1.coarse`, `l.p2.tvaEnv.t4`, `u.lfo2.sync`, `l.pitchEnv.l4`.

### 9.2 Rompler — 79 plantillas → 1.733 claves concretas

Expansión: **12 globales** + **7 `filter2`** + **7 plantillas LFO** × 2 (`lfo1.`/`lfo2.`) + **41 plantillas de parcial** × 4 (`p1.`..`p4.`) + **12 plantillas de drum** × 128 (`drum.<0..127>.`) = **1.733**. Definiciones en `ROM\RomplerParamCodec.cpp:75-190`.

| Plantilla exacta | Prefijos que la instancian | Claves concretas | Definición |
|---|---|---:|---|
| `mode.drum` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `structure` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `filter.model` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `filter.forceModel` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `poly.maxPartials` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `vector.x` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `vector.y` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `level` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `pan` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `porta.enabled` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `porta.legato` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `porta.timeMs` | - | 1 | `ROM\RomplerParamCodec.cpp:151-169` |
| `filter2.enabled` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.model` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.mode` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.cutoffHz` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.resonance` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.morph` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `filter2.drive` | - | 1 | `ROM\RomplerParamCodec.cpp:171-177` |
| `shape` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `sync` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `trigger` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `rate` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `delayMs` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `depth` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `target` | `lfo1, lfo2` | 2 | `ROM\RomplerParamCodec.cpp:88-99,179-180` |
| `enabled` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `source` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `wave` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pw` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `level` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pan` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `coarse` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `fine` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `filterModel` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `filterMode` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `cutoffHz` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `resonance` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `morph` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `drive` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `velLo` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `velHi` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pitchEnvSemi` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `filterEnvOct` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `oneShot` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pingPong` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.t1Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.t2Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.t3Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.t4Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.l1` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.l2` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `amp.l3` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.t1Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.t2Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.t3Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.t4Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.l1` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.l2` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `flt.l3` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.t1Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.t2Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.t3Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.t4Ms` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.l1` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.l2` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `pit.l3` | `p1, p2, p3, p4` | 4 | `ROM\RomplerParamCodec.cpp:75-128,182-183` |
| `muteGroup` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `coarseKey` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `triggerMode` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `level` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `pan` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `reverbSend` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `chorusSend` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `delaySend` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `cutoffHz` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `resonance` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `decayMs` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |
| `pitchKeyTrack` | `drum.<0..127>` | 128 | `ROM\RomplerParamCodec.cpp:53-73,130-145,185-188` |

**Comprobación:** 12 + 7 + 7×2 + 41×4 + 12×128 = 12 + 7 + 14 + 164 + 1.536 = **1.733**. `delaySend` está en el codec (`ROM\RomplerParamCodec.cpp:140`) pero no en `DRUM_KNOBS` (`UI\StructuredRompler\romplerDrumView.js:17-23`).

### 9.3 MCS-48 — 3 claves aceptadas por el motor

| Clave exacta | Definición | UI |
|---|---|---|
| `attack` | `M48\Mcs48SoundEngine.cpp:149` | `UI\Mcs48\mcs48ParamSpecs.js:45` (rango 1..100 vs clamp 0.2..100) |
| `release` | `M48\Mcs48SoundEngine.cpp:150` | `UI\Mcs48\mcs48ParamSpecs.js:34` (rango 10..500 vs clamp 5..500) |
| `preset` | `M48\Mcs48SoundEngine.cpp:151,159,166-178` | toolbar por acciones, no como parámetro (`UI\Mcs48\mcs48ToolbarView.js:78-115`) |

Las 9 claves UI huérfanas y la matriz 64 valores no-op están enumeradas en §3.1; no se repiten aquí.

### 9.4 Bindings declarados (205), uno por uno

Replica consolidada de §1.2 para que el apéndice sea autosuficiente. Clave exacta = `name`; la dirección es la que declara el JSON y debe cotejarse con el hydrator C++ (`SC\HardwareProfileHydrator.cpp:127-178`). Los 48 `SYSEX` se hidratan pero `dispatchBinding()` no los emite.

| Archivo:línea | Perfil | Función | Clave exacta (`name`) | semanticRole | Método | Dirección |
|---|---|---|---|---|---|---|
| `CON\behringer_deepmind12.json:76` | `behringer_deepmind12` | `analog_vcf_filter` | `VCF Cutoff Frequency` | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\behringer_deepmind12.json:88` | `behringer_deepmind12` | `analog_vcf_filter` | `VCF Resonance (Q)` | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\behringer_deepmind12.json:100` | `behringer_deepmind12` | `analog_vcf_filter` | `VCF Slope (2-Pole / 4-Pole)` | `FilterMode` | `MIDI_CC` | CC 80 |
| `CON\behringer_deepmind12.json:116` | `behringer_deepmind12` | `analog_vcf_filter` | `VCF Bass Boost` | `FilterDrive` | `MIDI_CC` | CC 81 |
| `CON\behringer_deepmind12.json:211` | `behringer_deepmind12` | `vcf_adsr_envelope` | `Attack Time (A)` | `-` | `MIDI_CC` | CC 26 |
| `CON\behringer_deepmind12.json:222` | `behringer_deepmind12` | `vcf_adsr_envelope` | `Decay Time (D)` | `-` | `MIDI_CC` | CC 27 |
| `CON\behringer_deepmind12.json:233` | `behringer_deepmind12` | `vcf_adsr_envelope` | `Sustain Level (S)` | `-` | `MIDI_CC` | CC 28 |
| `CON\behringer_deepmind12.json:244` | `behringer_deepmind12` | `vcf_adsr_envelope` | `Release Time (R)` | `-` | `MIDI_CC` | CC 29 |
| `CON\behringer_deepmind6.json:72` | `behringer_deepmind6` | `analog_vcf_filter` | `VCF Cutoff Frequency` | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_deepmind6.json:83` | `behringer_deepmind6` | `analog_vcf_filter` | `VCF Resonance (Q)` | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_deepmind6.json:94` | `behringer_deepmind6` | `analog_vcf_filter` | `VCF Slope (2-Pole / 4-Pole)` | `-` | `MIDI_CC` | CC 80 |
| `CON\behringer_deepmind6.json:109` | `behringer_deepmind6` | `analog_vcf_filter` | `VCF Bass Boost` | `-` | `MIDI_CC` | CC 81 |
| `CON\behringer_deepmind6.json:138` | `behringer_deepmind6` | `vcf_adsr_envelope` | `Attack Time (A)` | `-` | `MIDI_CC` | CC 26 |
| `CON\behringer_deepmind6.json:149` | `behringer_deepmind6` | `vcf_adsr_envelope` | `Decay Time (D)` | `-` | `MIDI_CC` | CC 27 |
| `CON\behringer_deepmind6.json:160` | `behringer_deepmind6` | `vcf_adsr_envelope` | `Sustain Level (S)` | `-` | `MIDI_CC` | CC 28 |
| `CON\behringer_deepmind6.json:171` | `behringer_deepmind6` | `vcf_adsr_envelope` | `Release Time (R)` | `-` | `MIDI_CC` | CC 29 |
| `CON\behringer_jt4000.json:38` | `behringer_jt4000` | `analog_vcf_filter` | `Filter Cutoff` | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_jt4000.json:39` | `behringer_jt4000` | `analog_vcf_filter` | `Resonance` | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_modular_140.json:27` | `behringer_modular_140` | `envelope_1` | `Attack Time (A)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:28` | `behringer_modular_140` | `envelope_1` | `Decay Time (D)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:29` | `behringer_modular_140` | `envelope_1` | `Sustain Level (S)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:30` | `behringer_modular_140` | `envelope_1` | `Release Time (R)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:44` | `behringer_modular_140` | `envelope_2` | `Attack Time (A)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:45` | `behringer_modular_140` | `envelope_2` | `Decay Time (D)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:46` | `behringer_modular_140` | `envelope_2` | `Sustain Level (S)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:47` | `behringer_modular_140` | `envelope_2` | `Release Time (R)` | `-` | `None` | - |
| `CON\behringer_modular_140.json:61` | `behringer_modular_140` | `lfo` | `Frequency Slider` | `-` | `None` | - |
| `CON\behringer_modular_140.json:62` | `behringer_modular_140` | `lfo` | `Delay Slider` | `-` | `None` | - |
| `CON\behringer_modular_140.json:63` | `behringer_modular_140` | `lfo` | `Freq Range Switch` | `-` | `None` | - |
| `CON\behringer_modular_140.json:64` | `behringer_modular_140` | `lfo` | `Waveform Selector` | `-` | `None` | - |
| `CON\behringer_provs_mini.json:39` | `behringer_provs_mini` | `analog_curtis_filter` | `Filter Cutoff` | `-` | `MIDI_CC` | CC 74 |
| `CON\behringer_provs_mini.json:40` | `behringer_provs_mini` | `analog_curtis_filter` | `Resonance` | `-` | `MIDI_CC` | CC 71 |
| `CON\behringer_provs_mini.json:41` | `behringer_provs_mini` | `analog_curtis_filter` | `Vector Joy X (Waveform Blend A-C)` | `-` | `MIDI_CC` | CC 16 |
| `CON\behringer_provs_mini.json:42` | `behringer_provs_mini` | `analog_curtis_filter` | `Vector Joy Y (Waveform Blend B-D)` | `-` | `MIDI_CC` | CC 17 |
| `CON\boss_dr5.json:42` | `boss_dr5` | `dr5_voice_channel` | `Track Level` | `PartVolume` | `MIDI_CC` | CC 7 |
| `CON\boss_dr5.json:43` | `boss_dr5` | `dr5_voice_channel` | `Track Pan` | `PartPan` | `MIDI_CC` | CC 10 |
| `CON\boss_dr5.json:44` | `boss_dr5` | `dr5_voice_channel` | `Reverb Depth` | `PartReverbSend` | `MIDI_CC` | CC 91 |
| `CON\boss_dr5.json:58` | `boss_dr5` | `dr5_gs_drum_nrpn` | `Drum Pitch Coarse` | `DrumKeyPitch` | `NRPN` | NRPN 3072 (24/0) |
| `CON\boss_dr5.json:59` | `boss_dr5` | `dr5_gs_drum_nrpn` | `Drum TVA Level` | `DrumKeyLevel` | `NRPN` | NRPN 3328 (26/0) |
| `CON\boss_dr5.json:60` | `boss_dr5` | `dr5_gs_drum_nrpn` | `Drum Panpot` | `DrumKeyPan` | `NRPN` | NRPN 3584 (28/0) |
| `CON\boss_dr5.json:61` | `boss_dr5` | `dr5_gs_drum_nrpn` | `Drum Reverb Send` | `DrumKeyReverbSend` | `NRPN` | NRPN 3712 (29/0) |
| `CON\casio_cz101.json:42` | `casio_cz101` | `dcw_wave_filter` | `DCW Envelope Depth` | `-` | `MIDI_CC` | CC 16 |
| `CON\casio_cz101.json:53` | `casio_cz101` | `dcw_wave_filter` | `Waveform 1 Select` | `-` | `MIDI_CC` | CC 17 |
| `CON\casio_cz101.json:88` | `casio_cz101` | `dca_amp_envelope` | `Rate 1 (Attack)` | `-` | `MIDI_CC` | CC 20 |
| `CON\casio_cz101.json:99` | `casio_cz101` | `dca_amp_envelope` | `Rate 2 (Decay)` | `-` | `MIDI_CC` | CC 21 |
| `CON\casio_cz101.json:110` | `casio_cz101` | `dca_amp_envelope` | `Level 2 (Sustain)` | `-` | `MIDI_CC` | CC 22 |
| `CON\casio_cz101.json:121` | `casio_cz101` | `dca_amp_envelope` | `Rate 3 (Release)` | `-` | `MIDI_CC` | CC 23 |
| `CON\generic_midi_synth.json:27` | `generic_midi_synth` | `filter_section` | `VCF Cutoff` | `-` | `MIDI_CC` | CC 74 |
| `CON\generic_midi_synth.json:28` | `generic_midi_synth` | `filter_section` | `VCF Resonance` | `-` | `MIDI_CC` | CC 71 |
| `CON\generic_midi_synth.json:42` | `generic_midi_synth` | `envelope_section` | `VCA Attack Time` | `-` | `MIDI_CC` | CC 73 |
| `CON\generic_midi_synth.json:43` | `generic_midi_synth` | `envelope_section` | `VCA Release Time` | `-` | `MIDI_CC` | CC 72 |
| `CON\korg_ms2000.json:43` | `korg_ms2000` | `dsp_multimode_filter` | `Filter Cutoff` | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\korg_ms2000.json:55` | `korg_ms2000` | `dsp_multimode_filter` | `Filter Resonance` | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\korg_ms2000.json:67` | `korg_ms2000` | `dsp_multimode_filter` | `Filter Type` | `FilterMode` | `MIDI_CC` | CC 83 |
| `CON\korg_ms2000.json:98` | `korg_ms2000` | `osc_waveshaper` | `Drive / Shape Depth` | `DistortionDrive` | `MIDI_CC` | CC 79 |
| `CON\korg_prophecy.json:39` | `korg_prophecy` | `dual_multimode_filter` | `Filter 1 Cutoff` | `-` | `MIDI_CC` | CC 74 |
| `CON\korg_prophecy.json:50` | `korg_prophecy` | `dual_multimode_filter` | `Filter 1 Resonance` | `-` | `MIDI_CC` | CC 71 |
| `CON\korg_prophecy.json:61` | `korg_prophecy` | `dual_multimode_filter` | `Filter 2 Cutoff` | `-` | `MIDI_CC` | CC 75 |
| `CON\korg_prophecy.json:85` | `korg_prophecy` | `waveshaper_nonlinear` | `WaveShape Depth` | `-` | `MIDI_CC` | CC 79 |
| `CON\roland_aira_bitrazer.json:58` | `roland_aira_bitrazer` | `bitcrush_main` | `Sample Rate (GRF 1)` | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_bitrazer.json:70` | `roland_aira_bitrazer` | `bitcrush_main` | `Bit Depth (GRF 2)` | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_bitrazer.json:82` | `roland_aira_bitrazer` | `bitcrush_main` | `Filter Cutoff (GRF 3)` | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_bitrazer.json:94` | `roland_aira_bitrazer` | `bitcrush_main` | `Resonance (GRF 4)` | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_bitrazer.json:106` | `roland_aira_bitrazer` | `bitcrush_main` | `Dry/Wet (GRF 5)` | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_bitrazer.json:118` | `roland_aira_bitrazer` | `bitcrush_main` | `Master Volume (GRF 6)` | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_demora.json:58` | `roland_aira_demora` | `delay_main` | `Delay Time (GRF 1)` | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_demora.json:70` | `roland_aira_demora` | `delay_main` | `Feedback (GRF 2)` | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_demora.json:82` | `roland_aira_demora` | `delay_main` | `Modulation (GRF 3)` | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_demora.json:94` | `roland_aira_demora` | `delay_main` | `Color Filter (GRF 4)` | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_demora.json:106` | `roland_aira_demora` | `delay_main` | `Dry/Wet (GRF 5)` | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_demora.json:118` | `roland_aira_demora` | `delay_main` | `Master Output (GRF 6)` | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_scooper.json:58` | `roland_aira_scooper` | `scatter_main` | `Scatter Type (GRF 1)` | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_scooper.json:70` | `roland_aira_scooper` | `scatter_main` | `Scatter Depth (GRF 2)` | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_scooper.json:82` | `roland_aira_scooper` | `scatter_main` | `Pitch Shift (GRF 3)` | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_scooper.json:94` | `roland_aira_scooper` | `scatter_main` | `Filter Cutoff (GRF 4)` | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_scooper.json:106` | `roland_aira_scooper` | `scatter_main` | `Dry/Wet (GRF 5)` | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_scooper.json:118` | `roland_aira_scooper` | `scatter_main` | `Master Level (GRF 6)` | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_aira_submodules.json:31` | `roland_aira_submodules` | `filter_24db` | `Cutoff Frequency` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:40` | `roland_aira_submodules` | `filter_24db` | `Resonance Amount` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:77` | `roland_aira_submodules` | `filter_18db` | `Cutoff Frequency` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:86` | `roland_aira_submodules` | `filter_18db` | `Resonance Amount` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:108` | `roland_aira_submodules` | `filter_12db_hpf` | `Cutoff Frequency` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:117` | `roland_aira_submodules` | `filter_12db_hpf` | `Resonance Amount` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:139` | `roland_aira_submodules` | `filter_bpf` | `Center Frequency` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:148` | `roland_aira_submodules` | `filter_bpf` | `Bandwidth (Q)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:170` | `roland_aira_submodules` | `formant_filter` | `Vowel Morph` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:179` | `roland_aira_submodules` | `formant_filter` | `Formant Shift` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:201` | `roland_aira_submodules` | `svf_filter` | `Cutoff Frequency` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:210` | `roland_aira_submodules` | `svf_filter` | `Mode Morph` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:219` | `roland_aira_submodules` | `svf_filter` | `Resonance (Q)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:241` | `roland_aira_submodules` | `tube_clip` | `Drive Gain` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:250` | `roland_aira_submodules` | `tube_clip` | `Bias / Warmth` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:272` | `roland_aira_submodules` | `overdrive` | `Drive Level` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:281` | `roland_aira_submodules` | `overdrive` | `Tone / Tilt` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:303` | `roland_aira_submodules` | `distortion_hard` | `Gain / Distortion` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:312` | `roland_aira_submodules` | `distortion_hard` | `Clip Threshold` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:334` | `roland_aira_submodules` | `bit_crusher` | `Bit Depth` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:343` | `roland_aira_submodules` | `bit_crusher` | `Sample Rate Decimate` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:365` | `roland_aira_submodules` | `fuzz_germanium` | `Fuzz Intensity` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:374` | `roland_aira_submodules` | `fuzz_germanium` | `Bias Voltage` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:396` | `roland_aira_submodules` | `adsr_envelope` | `Attack Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:405` | `roland_aira_submodules` | `adsr_envelope` | `Decay Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:414` | `roland_aira_submodules` | `adsr_envelope` | `Sustain Level` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:423` | `roland_aira_submodules` | `adsr_envelope` | `Release Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:445` | `roland_aira_submodules` | `ar_envelope` | `Attack Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:454` | `roland_aira_submodules` | `ar_envelope` | `Release Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:476` | `roland_aira_submodules` | `lfo_modulator` | `LFO Rate / Speed` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:485` | `roland_aira_submodules` | `lfo_modulator` | `Waveform Select` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:507` | `roland_aira_submodules` | `dual_lfo` | `LFO 1 Rate` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:516` | `roland_aira_submodules` | `dual_lfo` | `LFO 2 Rate` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:525` | `roland_aira_submodules` | `dual_lfo` | `Cross Mod Depth` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:547` | `roland_aira_submodules` | `short_delay` | `Delay Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:556` | `roland_aira_submodules` | `short_delay` | `Feedback` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:578` | `roland_aira_submodules` | `long_tape_delay` | `Tape Speed / Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:587` | `roland_aira_submodules` | `long_tape_delay` | `Feedback Repeats` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:596` | `roland_aira_submodules` | `long_tape_delay` | `Tape Age / Damping` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:618` | `roland_aira_submodules` | `chorus_ensemble` | `Chorus Rate` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:627` | `roland_aira_submodules` | `chorus_ensemble` | `Chorus Depth` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:636` | `roland_aira_submodules` | `chorus_ensemble` | `Dry/Wet Mix` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:658` | `roland_aira_submodules` | `flanger_bbd` | `Speed` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:667` | `roland_aira_submodules` | `flanger_bbd` | `Manual Delay` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:676` | `roland_aira_submodules` | `flanger_bbd` | `Regeneration (Resonance)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:698` | `roland_aira_submodules` | `phaser_4stage` | `LFO Speed` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:707` | `roland_aira_submodules` | `phaser_4stage` | `Sweep Range` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:716` | `roland_aira_submodules` | `phaser_4stage` | `Feedback` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:738` | `roland_aira_submodules` | `ring_modulator` | `Internal Carrier Freq` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:747` | `roland_aira_submodules` | `ring_modulator` | `Modulation Mix` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:769` | `roland_aira_submodules` | `compressor` | `Threshold` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:778` | `roland_aira_submodules` | `compressor` | `Ratio` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:787` | `roland_aira_submodules` | `compressor` | `Attack Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:796` | `roland_aira_submodules` | `compressor` | `Release Time` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:818` | `roland_aira_submodules` | `noise_generator` | `Noise Color Morph` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:827` | `roland_aira_submodules` | `noise_generator` | `Output Level` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:849` | `roland_aira_submodules` | `sample_and_hold` | `Clock Rate` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:858` | `roland_aira_submodules` | `sample_and_hold` | `Glide / Slew` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:880` | `roland_aira_submodules` | `slew_limiter` | `Rise Time (Slew Up)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:889` | `roland_aira_submodules` | `slew_limiter` | `Fall Time (Slew Down)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:911` | `roland_aira_submodules` | `vca_linear_exp` | `Gain / Initial Level` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:920` | `roland_aira_submodules` | `vca_linear_exp` | `Response Curve (Lin/Exp)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:942` | `roland_aira_submodules` | `mixer_4ch` | `Channel 1 Gain` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:951` | `roland_aira_submodules` | `mixer_4ch` | `Master Output Trim` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:973` | `roland_aira_submodules` | `stereo_panner` | `Pan Position (L-R)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:982` | `roland_aira_submodules` | `stereo_panner` | `Auto-Pan LFO Depth` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1004` | `roland_aira_submodules` | `phase_inverter` | `Scale / Inversion (-1 to +1)` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1026` | `roland_aira_submodules` | `pitch_transposer` | `Interval Transpose` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1035` | `roland_aira_submodules` | `pitch_transposer` | `Direct / Shifted Mix` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1057` | `roland_aira_submodules` | `custom_waveshaper` | `Polynomial Order / Drive` | `-` | `None` | - |
| `CON\roland_aira_submodules.json:1066` | `roland_aira_submodules` | `custom_waveshaper` | `Even/Odd Harmonic Balance` | `-` | `None` | - |
| `CON\roland_aira_torcido.json:58` | `roland_aira_torcido` | `distortion_main` | `Distortion (GRF 1)` | `-` | `SYSEX` | SysEx 10 00 00 01 |
| `CON\roland_aira_torcido.json:70` | `roland_aira_torcido` | `distortion_main` | `Tone Control (GRF 2)` | `-` | `SYSEX` | SysEx 10 00 00 02 |
| `CON\roland_aira_torcido.json:82` | `roland_aira_torcido` | `distortion_main` | `Warmth Bass (GRF 3)` | `-` | `SYSEX` | SysEx 10 00 00 03 |
| `CON\roland_aira_torcido.json:94` | `roland_aira_torcido` | `distortion_main` | `Low-Pass Filter (GRF 4)` | `-` | `SYSEX` | SysEx 10 00 00 04 |
| `CON\roland_aira_torcido.json:106` | `roland_aira_torcido` | `distortion_main` | `Dry/Wet (GRF 5)` | `-` | `SYSEX` | SysEx 10 00 00 05 |
| `CON\roland_aira_torcido.json:118` | `roland_aira_torcido` | `distortion_main` | `Master Volume (GRF 6)` | `-` | `SYSEX` | SysEx 10 00 00 06 |
| `CON\roland_d2.json:41` | `roland_d2` | `d2_tvf` | `TVF Cutoff` | `FilterCutoff` | `MIDI_CC` | CC 74 |
| `CON\roland_d2.json:42` | `roland_d2` | `d2_tvf` | `TVF Resonance` | `FilterResonance` | `MIDI_CC` | CC 71 |
| `CON\roland_d2.json:51` | `roland_d2` | `d2_env` | `Attack Time` | `AmpEnvAttack` | `MIDI_CC` | CC 73 |
| `CON\roland_d2.json:52` | `roland_d2` | `d2_env` | `Decay Time` | `AmpEnvDecay` | `MIDI_CC` | CC 75 |
| `CON\roland_d2.json:53` | `roland_d2` | `d2_env` | `Release Time` | `AmpEnvRelease` | `MIDI_CC` | CC 72 |
| `CON\roland_d50.json:28` | `roland_d50` | `la50_tvf` | `TVF Cutoff` | `FilterCutoff` | `SYSEX` | SysEx 00 00 10 |
| `CON\roland_d50.json:29` | `roland_d50` | `la50_tvf` | `TVF Resonance` | `FilterResonance` | `SYSEX` | SysEx 00 00 11 |
| `CON\roland_d50.json:38` | `roland_d50` | `la50_tva` | `TVA T1 Attack` | `AmpEnvAttack` | `SYSEX` | SysEx 00 00 20 |
| `CON\roland_d50.json:39` | `roland_d50` | `la50_tva` | `TVA T2 Decay` | `AmpEnvDecay` | `SYSEX` | SysEx 00 00 21 |
| `CON\roland_d50.json:40` | `roland_d50` | `la50_tva` | `TVA L3 Sustain` | `AmpEnvSustain` | `SYSEX` | SysEx 00 00 26 |
| `CON\roland_d50.json:41` | `roland_d50` | `la50_tva` | `TVA T5 Release` | `AmpEnvRelease` | `SYSEX` | SysEx 00 00 24 |
| `CON\roland_d50.json:50` | `roland_d50` | `la50_fx` | `Chorus Balance` | `ChorusMix` | `SYSEX` | SysEx 00 02 2F |
| `CON\roland_d50.json:51` | `roland_d50` | `la50_fx` | `Reverb Balance` | `ReverbSend` | `SYSEX` | SysEx 00 06 1D |
| `CON\roland_juno106.json:46` | `roland_juno106` | `ir3109_vcf_filter` | `VCF Cutoff Frequency` | `-` | `SYSEX` | SysEx 21 |
| `CON\roland_juno106.json:57` | `roland_juno106` | `ir3109_vcf_filter` | `VCF Resonance (Q)` | `-` | `SYSEX` | SysEx 22 |
| `CON\roland_juno106.json:68` | `roland_juno106` | `ir3109_vcf_filter` | `ENV Mod Intensity` | `-` | `SYSEX` | SysEx 23 |
| `CON\roland_juno106.json:92` | `roland_juno106` | `analog_bbd_chorus` | `Chorus Mode` | `-` | `SYSEX` | SysEx 2F |
| `CON\roland_juno106.json:123` | `roland_juno106` | `vca_adsr_envelope` | `Attack Time (A)` | `-` | `SYSEX` | SysEx 28 |
| `CON\roland_juno106.json:134` | `roland_juno106` | `vca_adsr_envelope` | `Decay Time (D)` | `-` | `SYSEX` | SysEx 29 |
| `CON\roland_juno106.json:145` | `roland_juno106` | `vca_adsr_envelope` | `Sustain Level (S)` | `-` | `SYSEX` | SysEx 2A |
| `CON\roland_juno106.json:156` | `roland_juno106` | `vca_adsr_envelope` | `Release Time (R)` | `-` | `SYSEX` | SysEx 2B |
| `CON\roland_mc303.json:43` | `roland_mc303` | `tvf_filter` | `TVF Cutoff Freq` | `FilterCutoff` | `NRPN` | NRPN 160 (1/32) |
| `CON\roland_mc303.json:44` | `roland_mc303` | `tvf_filter` | `TVF Resonance` | `FilterResonance` | `NRPN` | NRPN 161 (1/33) |
| `CON\roland_mc303.json:58` | `roland_mc303` | `tva_tvf_envelope` | `Env Attack Time` | `AmpEnvAttack` | `NRPN` | NRPN 227 (1/99) |
| `CON\roland_mc303.json:59` | `roland_mc303` | `tva_tvf_envelope` | `Env Decay Time` | `AmpEnvDecay` | `NRPN` | NRPN 228 (1/100) |
| `CON\roland_mc303.json:60` | `roland_mc303` | `tva_tvf_envelope` | `Env Release Time` | `AmpEnvRelease` | `NRPN` | NRPN 230 (1/102) |
| `CON\roland_mc303.json:74` | `roland_mc303` | `vibrato_lfo` | `Vibrato Rate` | `Lfo1Rate` | `NRPN` | NRPN 136 (1/8) |
| `CON\roland_mc303.json:75` | `roland_mc303` | `vibrato_lfo` | `Vibrato Depth` | `Lfo1Depth` | `NRPN` | NRPN 137 (1/9) |
| `CON\roland_mc303.json:76` | `roland_mc303` | `vibrato_lfo` | `Vibrato Delay` | `Lfo1Delay` | `NRPN` | NRPN 138 (1/10) |
| `CON\roland_mc303.json:90` | `roland_mc303` | `fx_sends` | `Part Volume` | `PartVolume` | `MIDI_CC` | CC 7 |
| `CON\roland_mc303.json:91` | `roland_mc303` | `fx_sends` | `Part Pan` | `PartPan` | `MIDI_CC` | CC 10 |
| `CON\roland_mc303.json:92` | `roland_mc303` | `fx_sends` | `Reverb Depth` | `PartReverbSend` | `MIDI_CC` | CC 91 |
| `CON\roland_mc303.json:93` | `roland_mc303` | `fx_sends` | `Chorus Depth` | `PartChorusSend` | `MIDI_CC` | CC 93 |
| `CON\roland_mc303.json:94` | `roland_mc303` | `fx_sends` | `Drum Pitch Coarse` | `DrumKeyPitch` | `NRPN` | NRPN 3072 (24/0) |
| `CON\roland_mc303.json:95` | `roland_mc303` | `fx_sends` | `Drum TVA Level` | `DrumKeyLevel` | `NRPN` | NRPN 3328 (26/0) |
| `CON\roland_mc303.json:96` | `roland_mc303` | `fx_sends` | `Drum Panpot` | `DrumKeyPan` | `NRPN` | NRPN 3584 (28/0) |
| `CON\roland_mc303.json:97` | `roland_mc303` | `fx_sends` | `Drum Reverb Send` | `DrumKeyReverbSend` | `NRPN` | NRPN 3712 (29/0) |
| `CON\roland_mc303.json:98` | `roland_mc303` | `fx_sends` | `Drum Chorus Send` | `DrumKeyChorusSend` | `NRPN` | NRPN 3840 (30/0) |
| `CON\roland_mt32.json:28` | `roland_mt32` | `mt32_tvf` | `TVF Cutoff` | `FilterCutoff` | `SYSEX` | SysEx 04 00 1A |
| `CON\roland_mt32.json:29` | `roland_mt32` | `mt32_tvf` | `TVF Resonance` | `FilterResonance` | `SYSEX` | SysEx 04 00 1B |
| `CON\roland_mt32.json:38` | `roland_mt32` | `mt32_tva` | `TVA T1 Attack` | `AmpEnvAttack` | `SYSEX` | SysEx 04 00 2C |
| `CON\roland_mt32.json:39` | `roland_mt32` | `mt32_tva` | `TVA T5 Release` | `AmpEnvRelease` | `SYSEX` | SysEx 04 00 30 |
| `CON\roland_sc55.json:37` | `roland_sc55` | `sc55_tvf` | `TVF Cutoff` | `FilterCutoff` | `NRPN` | NRPN 160 (1/32) |
| `CON\roland_sc55.json:38` | `roland_sc55` | `sc55_tvf` | `TVF Resonance` | `FilterResonance` | `NRPN` | NRPN 161 (1/33) |
| `CON\roland_sc55.json:47` | `roland_sc55` | `sc55_env` | `Attack Time` | `AmpEnvAttack` | `NRPN` | NRPN 227 (1/99) |
| `CON\roland_sc55.json:48` | `roland_sc55` | `sc55_env` | `Decay Time` | `AmpEnvDecay` | `NRPN` | NRPN 228 (1/100) |
| `CON\roland_sc55.json:49` | `roland_sc55` | `sc55_env` | `Release Time` | `AmpEnvRelease` | `NRPN` | NRPN 230 (1/102) |
| `CON\yamaha_dx7ii.json:42` | `yamaha_dx7ii` | `dual_voice_fm_engine` | `Performance Mode` | `-` | `SYSEX` | SysEx 50 |
| `CON\yamaha_dx7ii.json:58` | `yamaha_dx7ii` | `dual_voice_fm_engine` | `Voice A/B Detune` | `-` | `SYSEX` | SysEx 51 |
| `CON\yamaha_dx7ii.json:83` | `yamaha_dx7ii` | `fractional_scaling_vced` | `Pitch EG Rate 1` | `-` | `SYSEX` | SysEx 30 |
| `CON\yamaha_dx7ii.json:94` | `yamaha_dx7ii` | `fractional_scaling_vced` | `Pitch EG Level 1` | `-` | `SYSEX` | SysEx 31 |

**Comprobación:** 205 bindings = 52 `MIDI_CC` + 22 `NRPN` + 48 `SYSEX` + 83 `MANUAL`/`None`. Los 22 NRPN son de 7 bits (`controlMethod: NRPN`, sin `nrpn14Bit`); no hay `nrpn14Bit` en ningún perfil.


---

## Nota de actualización y estado aplicado en el código (2026-11-24)

Estado real de ejecución de §7 tras las últimas implementaciones verificadas en código, C++, WASM y Vitest. **Alcance:** el cuerpo de §§1-8 describe el estado anterior; en caso de contradicción prevalece esta nota. El inventario de 205 bindings sigue válido salvo las erratas ya corregidas en `md:78` (`roland_d50`: 14 GM / 22 bindings) y `md:88` (695 GM / 900 bindings).

### REVISIÓN 2026-11-24 (auditoría frente al código en disco) — prevalece sobre el resto de la nota

- **Inventario verificado:** 410/410 citas `CON\*.json` y 205/205 bindings del apéndice coinciden. C++ carga 35 perfiles / 205 controles; TS importa 5 perfiles / 34 controles (`jsonContractHydrator.ts:9-13,191-194`; `HardwareProfileHydrator.cpp:258-283`).
- **P0 (1..6) — COMPLETADOS (6/6), con dos precisiones:** P0-4 no son «24 roles `kDrumKey*`», sino **6 roles** (`SemanticRoleHash.h:143-148`; `StructuredRomplerEngine.cpp:33-38`) dentro de **24 descriptores** totales (`StructuredRomplerEngine.cpp:14-39`). P0-6 cubre esquema/parser/TS/DT1, pero la ruta saliente de `Nrpn14Bit` sigue emitiendo solo CC99→CC98→**CC6 de 7 bits** (`McxHardwareBridge.cpp:29-35`; `McxMidiModDecimator.h:132-152`).
- **P1 (7..15) — 3 COMPLETOS, 5 PARCIALES, 1 PENDIENTE** (no 9/9):
  - Completos: **P1-9** con matiz (chorus ensancha la imagen en `RomplerVoice.cpp:247`; reverb/delay alargan la cola en `RomplerVoiceDrum.cpp:94`; **no hay buses FX**), **P1-13** y **P1-14**.
  - Parciales: **P1-7** (falta `lfo.rate`: UI `0.05..40` en `romplerParamSpecs.js:90` frente a `0.005..1280` en `RomplerParamCodec.cpp:94`; el resto de rangos sí están aplicados); **P1-8** (`buildDefaultRomplerFlatState` no genera `l1/l2` ni defaults `drum.*`, `romplerStateFlatten.js:74-98`); **P1-10** (codec ya clampa D-50 en `La50ParamCodec.cpp:55-65,85-91`, pero la UI sigue en `coarse 0..96`/`tvfKeyfollow 0..16`, `la50ParamSpecs.js:84,90`); **P1-11** (C++ con `mt32Hex` completo, pero el codec JS no tiene encoder equivalente desde parches, `cm32SysexCodec.js:164-180`); **P1-12** (aliases TS presentes, pero `parameters.gen.ts:114,246,276,290` y `ParameterRegistry.gen.h:99,107,109,110` conservan `MasterPan`, `ReverbSend`, `SaturationDrive`, `VectorX`).
  - Pendiente: **P1-15** — no existe normalización de los pasos GS SC-55 `14..114` a `[0,1]`: `jsonContractHydrator.ts:76-77` transporta el valor crudo y `ABDShared\Contracts\Contracts.test.js:197` lo fija explícitamente (`114` sale como `114`).
- **P2 (16..24) — PARCIAL:** aplicados **P2-17**, **P2-22** y **P2-23**; **P2-19 también es parcial** (solo inbound en `McxHardwareInbound.cpp:37-42`; siguen sin CC38 `sendNrpn()` en `McxHardwareBridge.cpp:29-35` y `submitNrpn()` en `McxMidiModDecimator.h:132-152`); parcial **P2-20** (9 perfiles en UI, pero faltan 32 sufijos de partial/Tone en `La50ToneView.js`); pendientes **P2-16**, **P2-18**, **P2-21** y **P2-24**.
- **Cuerpo histórico (no actualizado):** `md:36-37,39,40,60,83,85,88,324-327,358-369,397-411,413-423,429-440,458-467,474-482,525,527-528`. Sí siguen vigentes `md:421` (`spec.step` ignorado) y `md:529` (SysEx inbound solo autodetección). Otras cifras obsoletas: `md:350` dice 26 controles para `abd_mcx0x`, pero son 0 en el JSON (los 26 vienen de `ParameterRegistry.gen.h:93-120`), y `md:40` habla de 4 descriptores «(+None)» cuando son exactamente 4 (ids 1..4).
- **Fallo real de Vitest (reportado, no editado):** `ABDShared`: 67/68 archivos, **773 passed, 1 skipped, 1 failed**. `tests\hartmannTaxonomyAndBrowser.test.js:173` espera 10 knobs, pero `Components\SynthEngines\StructuredRompler\romplerDrumView.js:17-24` (`DRUM_KNOBS`) tiene **11** entradas desde que se añadió `delaySend` (P0-4). `AssertionError: expected 11 to be 10`. El test usa mocks y no lee bancos ni `index.json`; reproducido en aislado. **No se ha tocado el test ni el `.js`** (restricción de esta pasada). `ABDMCX0X`: 8 archivos / 40 tests en verde.
- **P0/P1/P2 de otros documentos:** los de `DOCS\PLAN_SANEAMIENTO_PRE_FASE13.md:25-27` y `ROADMAP.md:294,297,299` (P0 11/11 CTest, P1 62/62 Vitest, P2 1280x720) son un eje distinto; el fallo de Vitest anterior afecta al recuento 62/62 de ese plan.
