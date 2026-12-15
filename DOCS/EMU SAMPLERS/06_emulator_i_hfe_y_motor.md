# 06 — E-mu Emulator I (1981): formato HFE FM y motor `emulator1_synth`

Fecha: 2026-12-15. Estado: **modelo clean-room v2** (parser HFE → `.abdbank` v2 en `ABDNeuModMakr` + motor `emulator1_synth` en `ABDShared` + integración en `ABDMCX0X`).

## 1. Reglas clean-room aplicadas

- No se ha copiado ningún byte de `.hfe`, `.E1O`, tabla ni preset al repositorio.
- Los `.abdbank` convertidos para prueba viven solo en `%TEMP%\opencode\emulator1_oracle`.
- Todas las leyes DSP no medidas se declaran `measuredHardware: false`, `measured: false` y `tolerance: "sin medir"`.

## 2. Disco `.hfe` y banco

| Parámetro | Valor comprobado |
|---|---|
| Contenedor | `HXCPICFE` rev `0`, 35 pistas, 1 cara (Shugart SA400 5.25") |
| Codificación | `track_encoding = 3` (`EMU_FM_ENCODING`), sync `0xFA 0x96`, payload `3584 B` + CRC-16-IBM `0xA001` |
| Mapa de pistas | `0..1` OS, `2..17` Lower (`57344 B`), `18..33` Upper (`57344 B`), `34` secuenciador |
| Banco | `flags0`: bits 0-1 tipo (0 normal, 1 solo, 2 no-transposición), bit 2 `naturalRelease`, bit 4 `multisample`; `flags1` bits 7..5 offset VCF |
| Zonas | `1..32` (librería 1/2/3/4/6), `K = bank[0x20]`, descriptores en `0x11 + 0x10*z`, se ignoran descriptores a cero sin reindexar |
| Tabla de tono | 25 palabras compartidas por banco, índice = tecla local 0..24; `timer = word & 0x03ff`, `vcf = (word >> 13) & 7`; ley propia `f = f_HFVCO / (0x400 - timer)`, `f_HFVCO = 11.55 MHz` nominal |
| Fin de muestra | `endExclusive = (loopEndAddr + tailLen + 1) & 0xffff`; 0 → `0x10000` |
| Loop | estructural: `(loopLen + 1) >= 4 && loopEndAddr > loopStart`; `flags0 & 0x04` es solo `naturalRelease` |
| Audio | PCM 8-bit compandido, ley analítica DAC-76 (`chord 0..7`, `step 0..15`, rango `0..8031`) siempre activa |

La pista 34 es la imagen del secuenciador y **no** se carga como parámetro de sonido.

## 3. Motor y formato `.abdbank` v2

1. `ABDShared/Code/SamplerFormats/EmuEmulator1Hfe.ts`, `EmuEmulator1BankParse.ts`, `EmuEmulator1Format.ts` (copias manuales en `ABDNeuModMakr/vendor/@abdsynths/shared/Code/SamplerFormats/`): decodifican FM HFE y exponen por zona `half`, `flags1`, `introFrames`, `loopStart`, `loopLength`, `loopEnd`, `tailFrames`, `endFrame` y `pitchTable[25]`.
2. `ABDNeuModMakr/src/core/abdbank/emuEmulator1Bank.ts`: emite `schemaVersion: 2` con `banks.lower/upper` (`soundType`, `naturalRelease`, `keysPerZone`) y `stateJson` de 16 parámetros de performance.
3. `ABDShared/Code/SynthEngines/Emulator1/`: `Emulator1BankLoader` acepta v1 (legacy) y v2; `Emulator1SoundEngine` usa máquina de estados `Attack/Loop/Tail` sin ADSR, DAC-76 fijo, filtro 4 polos TPT con Q baja fija y `ctl = clamp(vcf + flags1Offset, 0, 7)` (`fc(ctl) = 12000 * (800/12000)^(ctl/7)`, derivada), afinación por HFVCO (`tune*Cents`, `pitchBendSemitones`) y LFO triangular global de vibrato. Reparto fijo 5/3 o dinámico 8/8 (`dynamicAllocation`), `channelMask`, modos solo/no-transposición/doubling y salida Mix o split Lower/Upper.
4. `ABDShared/Contracts/emu_emulator1_parameter_spec.json` (16 parámetros) + panel `Emulator1EnginePanel.js` con secciones Master Tune, Vibrato/Pitch, Output, Voice/System y Release/Doubling.
5. `ABDMCX0X`: registrado en `McxEngineRegistry` en el slot **`21`** (`kEmulator1TypeIndex`), cableado en `McxMultiBankManager`, `McxLibraryBankScanner`, `PluginProcessor`, `WasmBridge` y WebUI (`McxRomplerStateFlatten` toma los 16 valores de `EMULATOR1_FACTORY_PRESETS`).
