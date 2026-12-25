# Roland Samplers - Discovered Resources & Test Fixtures Inventory

*Generated on 2026-11-27*
*Location of resources: `D:\desarrollos\ABDSynths\_RESOURCES\roland\S50\`*

---

## 1. High-Value Test Fixtures (Real Roland CD-ROM Images)

We have verified real, commercial Roland S-7xx formatted CD-ROM / hard disk image files (`.iso`) with genuine Roland S-770 headers (`S770 MR25A` + `SYS-772 HardDisk Sys Ver.2.13b`):

### A. Northstar Drumscapes Roland (Vol 1)
- **Path**: `D:\desarrollos\ABDSynths\_RESOURCES\roland\S50\northstar-drumscapes-roland.zip`
- **Contained ISO**: `Northstar - Drumscapes Roland.iso` (296,562,688 bytes ~ 282 MB)
- **Format Verification**:
  - Offset `0x000000`: `00 00 00 00 53 37 37 30 20 4D 52 32 35 41 00 00` -> ASCII `"S770 MR25A"`
  - System software: `"SYS-772 HardDisk Sys Ver.2.13b"`
  - Roland FAT Table at offset `0x080800`: verified standard entry chaining (`FA FF D3 1D 03 00 04 00...`)
- **Use**: Ideal test fixture for parsing Roland S-7xx Volume / Performance / Patch / Partial hierarchy and extracting 16-bit 44.1kHz sample data with real TVF and TVA envelope parameters.

### B. Best Service - Sound & Vision Gigapack I (Roland)
- **Path**: `D:\desarrollos\ABDSynths\_RESOURCES\roland\S50\BestServiceGigapackRoland.zip` (1,140,146,004 bytes ~ 1.06 GB, 100% verified complete download)
- **Contained ISOs**:
  - `Sound & Vision - Gigapack I CD 1 (Roland).iso`
  - `Sound & Vision - Gigapack I CD 2 (Roland).iso`
- **Format**: Official Roland S-7xx multisampled instruments library spanning keyboards, orchestral, basses, synths, and percussions.

---

## 2. Roland S-50 / S-550 Factory Disk Archives

### A. Factory Library Archive
- **Path**: `D:\desarrollos\ABDSynths\_RESOURCES\roland\S50\roland-s-50.zip`
- **Contained Archive**: `Roland S-50 + S-550 (L-50x, RSB-50x, and RSB-550x).rar` (535,745,090 bytes)
- **Format**: S-50 / S-550 raw floppy disk images (`.out` / `.img`, 737,280 bytes each) for the L-50x and RSB series. Contains 12-bit / 30kHz / 15kHz samples and 8-stage TVF/TVA envelope parameters.

---

## 3. Firmware ROMs Available for Disassembly & Clean-Room Analysis

Located in `D:\desarrollos\ABDSynths\_RESOURCES\roms\`:
1. `Roland S50 Firmware.zip`:
   - `S-550.BIN` (16 KB)
   - `Roland S-760_v1.11.BIN` (32 KB)
   - `Roland S-770 V1_12 BIOS.BIN` (16 KB)
   - `M27C020-IC54-UPPER-v1.12.bin` (262 KB - SP-700/S-770 full UI and parameter handling)
   - `M27C010-IC55-LOWER-v1.12.bin` (131 KB)
   - `Roland W-30 (1.03) even/odd.bin` (8 KB each)

---

## 4. Technical Documentation Available

1. `Roland_S550_Specifications.pdf` (Extracted into `DOCS/ROLAND SAMPLERS/`):
   - W-30 / S-550 / S-50 memory architecture, voice allocation, SysEx parameter overview.
2. Architecture & Implementation Suite in `DOCS/ROLAND SAMPLERS/`:
   - `00_ROLAND_SAMPLER_SUITE_OVERVIEW.md`
   - `01_ROLAND_S7XX_SYNTHESIS_ARCHITECTURE.md`
   - `02_ROLAND_PARAMETER_DICTIONARY.md`
   - `03_ROLAND_DISK_FORMAT_SPEC.md`
   - `04_ROLAND_ABDBANK_CANONICAL_MAPPING.md`
   - `05_CPP_SOUND_ENGINE_BLUEPRINT.md`
   - Spec canónico de parámetros: `ABDShared/Contracts/roland_s760_parameter_spec.json` (engineId `roland_s7xx_synth`)
