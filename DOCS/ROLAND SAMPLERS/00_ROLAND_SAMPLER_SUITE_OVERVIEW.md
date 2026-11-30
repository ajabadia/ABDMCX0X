# Roland Sampler Family — Architecture, Specifications & Engine Blueprint

> **Target Directory**: `D:\desarrollos\ABDSynths\ABDMCX0X\DOCS\ROLAND SAMPLERS`  
> **Audience**: AI Agents (LLMs), DSP Engineers & Software Architects implementing `RolandS7xxSoundEngine` in `ABDShared` / `ABDMCX0X`.  
> **Clean-Room Source Evidence**: Firmware ROM extractions from Roland SP-700 (`M27C020-IC54-UPPER-v1.12.bin` / `M27C010-IC55-LOWER-v1.12.bin`), Roland S-760 (`Roland_S-760_v1.11.BIN`), Roland S-770 BIOS, Roland S-550 (`S-550.BIN`), Roland S-50 (`Roland_s50_IC64.BIN`), and verified parser source `RolandDiskFormat.ts` / `RolandS5xxFormat.ts`.

---

## 1. Executive Summary

The Roland Sampler family (1986–1997) represents one of the most musically acclaimed sampler lines in music production history. Unlike utilitarian samplers, Roland designed them as **full-fledged subtractive synthesis workstations** built around sample playback.

The family divides into two major generations:
1. **First Generation (12-bit Linear, 1986–1989)**:
   - **Hardware**: Roland S-50 (keyboard), S-550 (2U rack), S-330 (1U rack), W-30 (music workstation).
   - **Sound Character**: 12-bit linear PCM at 30 kHz or 15 kHz. Warm, punchy DACs, analog TVF (Time Variant Filter) with genuine self-oscillating resonance.
   - **Filesystem**: 720 KB 3.5" DSDD Floppy disks (737,280 bytes), proprietary sector format.
2. **Second Generation (16-bit Linear, 1990–1997)**:
   - **Hardware**: Roland S-770 (flagship 4U), S-750 (flagship 3U), S-760 (compact 1U "pocket rocket"), SP-700 (sample playback module).
   - **Sound Character**: 16-bit linear PCM at 48 kHz, 44.1 kHz, 24 kHz, 22.05 kHz. Revered differential DACs, renowned for ultra-wide stereo imaging, warm low-end and analog-modeled digital resonant multimode TVF.
   - **Filesystem**: Roland S-7xx proprietary filesystem on CD-ROM, SCSI Hard Disks, MO drives and HD Floppies (1.44 MB).

---

## 2. Hardware Matrix

| Model | Gen | Release | Word / Rates | Polyphony | RAM Max | Filter Modes | Storage Media |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Roland S-50** | Gen 1 | 1986 | 12-bit / 30, 15 kHz | 16 voices | 750 KB | LPF (Resonant analog) | 3.5" DSDD Floppy |
| **Roland S-550** | Gen 1 | 1987 | 12-bit / 30, 15 kHz | 16 voices | 1.5 MB | LPF (Resonant analog) | 3.5" DSDD Floppy, SCSI |
| **Roland W-30** | Gen 1 | 1989 | 12-bit / 30, 15 kHz | 16 voices | 1.5 MB (ROM+RAM) | LPF (Resonant analog) | 3.5" DSDD Floppy, SCSI |
| **Roland S-770** | Gen 2 | 1990 | 16-bit / 48, 44.1, 24, 22 kHz | 24 voices | 16 MB | LPF, BPF, HPF (Resonant) | SCSI HD, CD-ROM, Floppy |
| **Roland S-750** | Gen 2 | 1991 | 16-bit / 48, 44.1, 24, 22 kHz | 24 voices | 18 MB | LPF, BPF, HPF (Resonant) | SCSI HD, CD-ROM, Floppy |
| **Roland SP-700**| Gen 2 | 1992 | 16-bit / 48, 44.1, 24, 22 kHz | 24 voices | 32 MB | LPF, BPF, HPF (Resonant) | SCSI HD, CD-ROM, Floppy |
| **Roland S-760** | Gen 2 | 1993 | 16-bit / 48, 44.1, 32, 24, 22, 16 kHz | 24 voices | 32 MB | LPF, BPF, HPF (Resonant) | SCSI HD, CD-ROM, Floppy |

---

## 3. Structural Hierarchy (Gen 2: S-7xx)

The Roland S-7xx synthesis architecture is organized in a strict 5-tier object hierarchy:

```
[ PERFORMANCE ] (16 multi-timbral parts, Master Tune, Multi-Out Assign)
       │
       ▼
[ PATCH ] (Common level, coarse/fine tune, priority, "Analog Feel", Octave shift)
       │
       ├── Split Keybed Map (88 keys mapped to Partial IDs 0..127)
       │
       ▼
[ PARTIAL ] (Common level, pan, TVF, TVA, Pitch, LFO 1/2)
       │
       ├── SMT: Sample Mix Table (4 Sub-sample layers 1..4)
       │     ├── Velocity Low / High (V.L, V.H: 1..127)
       │     ├── Velocity Fade Low / High (F.L, F.H: 0..127)
       │     ├── Coarse / Fine Tune, Key Follow
       │     └── Pan & Level
       ▼
[ SAMPLE ] (Audio metadata: Original Key, Sample Rate, Loop Start/End, Loop Mode)
       │
       ▼
[ WAVE PCM ] (Linear 16-bit audio cluster segments in 0x2400-byte blocks)
```

---

## 4. Integration Strategy for ABDMCX0X

To integrate the Roland Sampler family into `ABDMCX0X` following our clean-room, modular architecture:

1. **Format Importer (`ABDShared/Code/SamplerFormats/RolandDiskFormat.ts`)**:
   - Extend the existing `parseRolandDiskProgram()` to populate `filter` (`cutoffHz`, `resonanceDb`, `type`) and `envelope` (`t1Ms..t4Ms`, levels) in the returned `ParsedSamplerPreset`.
2. **Universal Bank Extraction (`ABDNeuModMakr/src/core/abdbank/`)**:
   - Implement `extractRolandS7xxPhysicalPatch(patch, partial)` converting TVF/TVA curves to physical units (Hz, ms, 0..1).
   - Add `buildRolandS7xxBlock()` storing the raw Roland block (`rolandS7xx`) in `manifest.json` for bit-exact reproduction.
3. **C++ DSP Sound Engine (`ABDShared/Code/SynthEngines/RolandS7xx/`)**:
   - Create `RolandS7xxSoundEngine`, `RolandS7xxVoice`, `RolandS7xxParams`.
   - Implement Roland TVF (resonant multimode biquad with Roland resonance saturation curve) and 4T/4L rate-based envelopes.
   - Implement "Analog Feel" pitch/filter subtle random walk.
4. **Host MultiBankManager (`ABDMCX0X/Source/Core/McxMultiBankManager.cpp`)**:
   - Register `kRolandS7xxTypeIndex` in `McxEngineRegistry`.
   - In `loadToneToPart()`, map canonical physical parameters to `roland.setParamByKey()`.

---

## 5. Documentation Map

The remaining documents in this directory specify each subsystem in full detail:
- [`01_ROLAND_S7XX_SYNTHESIS_ARCHITECTURE.md`](./01_ROLAND_S7XX_SYNTHESIS_ARCHITECTURE.md): Detailed DSP & voice signal chain.
- [`02_ROLAND_PARAMETER_DICTIONARY.md`](./02_ROLAND_PARAMETER_DICTIONARY.md): Complete parameter CDD specifications with semantic roles.
- [`03_ROLAND_DISK_FORMAT_SPEC.md`](./03_ROLAND_DISK_FORMAT_SPEC.md): S-7xx and S-5xx disk structures, cluster math and binary layouts.
- [`04_ROLAND_ABDBANK_CANONICAL_MAPPING.md`](./04_ROLAND_ABDBANK_CANONICAL_MAPPING.md): Physical conversion laws ($Hz, ms \leftrightarrow panel$).
- [`05_CPP_SOUND_ENGINE_BLUEPRINT.md`](./05_CPP_SOUND_ENGINE_BLUEPRINT.md): C++ classes and voice rendering code scaffold.
