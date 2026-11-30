# Roland Sampler Disk Format & Storage Specification

> **Verified Evidence**: Extracted from `RolandDiskFormat.ts` and `RolandS5xxFormat.ts` in `ABDShared/Code/SamplerFormats/`, validated against firmware routines.

---

## 1. Roland S-7xx Disk Layout (16-bit Era)

Applicable to Roland S-770, S-750, S-760, and SP-700 disk images (`.iso`, `.img`, `.out`, `.hda`).

### 1.1 Memory Map & Offsets

| Absolute Byte Offset | Length | Description | Structure / Content |
| :--- | :--- | :--- | :--- |
| `0x000000` | 512 B | **ID Area / Master Header** | Byte 4..6: ASCII `"770"`. Offset `0x100`: Disk Label ASCII. |
| `0x000800` | Variable | **Program Text** | Operating System bootstrap code. |
| `0x080800` | 128 KB | **FAT Area (File Allocation Table)** | `0x10000` (65,536) entries of 16-bit segment pointers (Little Endian). Cluster size = `0x2400` bytes (9,216 bytes). |
| `0x0A0800` | Variable | **Directory Area** | Structured directory descriptors for Volumes, Performances, Patches, Partials, Samples. |
| `0x10D800` | Variable | **Parameter Area** | Binary parameter tables for all objects on the disk. |
| `0x2B5800` | Remainder | **Audio Area (Wave PCM)** | Linear clusters of 16-bit signed PCM mono audio. |

### 1.2 Sub-directory Offsets inside Directory Area (`0x0A0800`)

| Directory | Relative Offset | Entries | Entry Size | Description |
| :--- | :--- | :--- | :--- | :--- |
| **Volumes** | `0x0A0800` | 128 | 32 B | Volume names and indices. |
| **Performances** | `0x0A0800 + 0x001000` (`0x0A1800`) | 512 | 32 B | Multi-timbral performance descriptors. |
| **Patches** | `0x0A0800 + 0x008000` (`0x0A8800`) | 1,024 | 32 B | Patch descriptors (name, type `0x42`). |
| **Partials** | `0x0A0800 + 0x020000` (`0x0C0800`) | 4,096 | 32 B | Partial descriptors (name, type `0x43`). |
| **Samples** | `0x0A0800 + 0x040000` (`0x0E0800`) | 8,192 | 32 B | Sample descriptors (name, type `0x44`, FAT start cluster, cluster count). |

*Directory Entry Layout (32 Bytes)*:
- `+0..15`: ASCII Name (null-terminated or space-padded).
- `+16`: File Type (`0x42` = Patch, `0x43` = Partial, `0x44` = Sample; `0x00` or `0xFE` = Free).
- `+26..27`: FAT Start Entry (uint16 LE).
- `+28..29`: Number of Clusters (uint16 LE).

### 1.3 Sub-tables inside Parameter Area (`0x10D800`)

Verified directly against real S-770 CD-ROM images (`Northstar - Drumscapes Roland.iso` and `Sound & Vision - Gigapack I CD 1`):

| Parameter Block | Base Offset | Entry Size | Total Entries | Total Size |
| :--- | :--- | :--- | :--- | :--- |
| **Volume Parameters** | `0x10D800` | 256 B | 128 | `0x08000` (32 KB) |
| **Performance Parameters** | `0x115800` | 512 B | 512 | `0x40000` (256 KB) |
| **Patch Parameters** | `0x155800` | 512 B | 1,024 | `0x80000` (512 KB) |
| **Partial Parameters** | `0x1D5800` | 128 B | 4,096 | `0x80000` (512 KB) |
| **Sample Parameters** | `0x255800` | 48 B | 8,192 | `0x60000` (384 KB) |

*Partial Parameter Layout (128 Bytes at `0x1D5800 + ID*128`, verified from SP-700 Upper ROM v1.12)*:
- `+0..15`: Partial Name.
- `+16..31`: Sample 1 Slot (sample index, coarse, fine, vel low, vel high).
- `+32..47`: Sample 2 Slot.
- `+48..63`: Sample 3 Slot.
- `+64..79`: Sample 4 Slot (overlaps with Partial params from `+75`):
  - `+75 (0x4B)`: **TVF Filter Mode** (`0=Off, 1=LPF, 2=BPF, 3=HPF`).
  - `+76 (0x4C)`: **TVF CutOff Freq** (`0..127`).
  - `+77 (0x4D)`: **TVF Resonance** (`0..127`).
  - `+78 (0x4E)`: **TVF Vel-Curve** (`1..4`).
  - `+79 (0x4F)`: **TVF C.Sens**.
- `+80..95`: TVF Envelope & Modulation:
  - `+80 (0x50)`: TVF Time Vel Sens, `+81 (0x51)`: TVF Env Vel Sens.
  - `+82 (0x52)`: **TVF L4**, `+83 (0x53)`: **TVF L1**, `+84 (0x54)`: **TVF L2**, `+85 (0x55)`: **TVF L3**.
  - `+86 (0x56)`: **TVF T1**, `+87 (0x57)`: **TVF T2**, `+88 (0x58)`: **TVF T3**, `+89 (0x59)`: **TVF T4**.
  - `+90 (0x5A)`: TVF Env Depth, `+91 (0x5B)`: Pitch Env Depth, `+92 (0x5C)`: TVF KF Point, `+93 (0x5D)`: TVF Time KF, `+95 (0x5F)`: CutOff KF.
- `+96..111`: TVA & Envelope:
  - `+96 (0x60)`: TVA Vel-Curve, `+97 (0x61)`: TVA C.Sens, `+98 (0x62)`: TVA Time Vel Sens.
  - `+100 (0x64)`: **TVA L1**, `+101 (0x65)`: **TVA L2**, `+102 (0x66)`: **TVA L3** (`L4` is fixed 0).
  - `+103 (0x67)`: **TVA T1**, `+104 (0x68)`: **TVA T2**, `+105 (0x69)`: **TVA T3**, `+106 (0x6A)`: **TVA T4**.
  - `+108 (0x6C)`: TVA KF Point, `+109 (0x6D)`: TVA Time KF, `+111 (0x6F)`: TVA Level KF.
- `+112..123`: LFO & R.Velo Sens:
  - `+112 (0x70)`: LFO Waveform (`0=Sin..7=B.DW`), `+113 (0x71)`: LFO Rate, `+114 (0x72)`: LFO Key Sync (`0=Off, 1=On`), `+115 (0x73)`: LFO Delay, `+116 (0x74)`: LFO Delay KF, `+117 (0x75)`: LFO Detune.
  - `+118 (0x76)`: Pitch Depth, `+119 (0x77)`: TVF Depth, `+120 (0x78)`: TVA Depth, `+121 (0x79)`: PAN Depth.
  - `+122 (0x7A)`: TVF R.Velo Sens, `+123 (0x7B)`: TVA R.Velo Sens.

### 1.4 Audio Cluster Format & Decoding
- Audio cluster size: `SAMPLE_BLOCK_SIZE = 0x2400` bytes (9,216 bytes).
- At 16-bit linear mono PCM, each cluster contains exactly `4,608 samples`.
- Cluster index 2 is the first audio cluster, mapped directly at absolute offset `0x2B5800`.
- Cluster $N$ is located at:
  $$\text{Offset}(N) = 0\text{x}2B5800 + (N - 2) \times 0\text{x}2400$$
- Linear FAT traversal: The next cluster index is read as `fatEntries[currentCluster]`. Traversal ends when `nextCluster >= 0xFFF8`.

---

## 2. Roland S-5xx Disk Layout (12-bit Era)

Applicable to Roland S-50, S-550, S-330, and W-30 3.5" floppy disk images (737,280 bytes = 720 KB).

### 2.1 Disk Offsets

| Offset | Length | Description |
| :--- | :--- | :--- |
| `0x000000` | 69,120 B | System bootstrap and Disk Directory. |
| `69,120` (`0x10E00`) | 1,024 B | 8 Tones of 128 bytes each (Tone 1..8). |
| `70,144` (`0x11200`) | 3,584 B | Tone 9..32 (S-550/W-30 expanded banks). |
| `73,728` (`0x12000`) | 331,776 B | **Bank A Waveform PCM Audio Area** (18 segments of 18,432 bytes). |
| `405,504` (`0x63000`) | 331,776 B | **Bank B Waveform PCM Audio Area** (18 segments of 18,432 bytes). |

### 2.2 S-5xx Tone Structure (128 Bytes at `69120 + ID*128`)
- `+0..5`: Sample Name ASCII.
- `+6`: Wave Bank (0 = Bank A, 1 = Bank B).
- `+7`: Wave Segment Top (0..18).
- `+8`: Wave Segment Length (number of 18,432-byte segments).
- `+10..12`: Sample Start Point (uint24 LE).
- `+13..15`: Sample End Point (uint24 LE).
- `+16`: Loop Mode (0 = Forward, 1 = Alternating, 2 = One-shot).
- `+17..19`: Loop Point (uint24 LE).
- `+20..22`: Loop Length (uint24 LE).
- `+30`: Level (0..127).
- `+40`: **TVF CutOff** (0..127).
- `+41`: **TVF Resonance** (0..127).

### 2.3 12-bit PCM Audio Unpacking
Audio in S-5xx is stored in **packed 12-bit signed linear PCM** (3 bytes = 2 audio samples):
```cpp
void unpackRoland12bitPcm(const uint8_t* in, int inBytes, int16_t* out) {
    int src = 0, dst = 0;
    while (src + 2 < inBytes) {
        uint8_t b0 = in[src++];
        uint8_t b1 = in[src++];
        uint8_t b2 = in[src++];
        
        int16_t s1 = (b0 << 4) | (b1 >> 4);
        if (s1 >= 2048) s1 -= 4096;
        out[dst++] = s1 << 4; // Scale to 16-bit
        
        int16_t s2 = ((b1 & 0x0F) << 8) | b2;
        if (s2 >= 2048) s2 -= 4096;
        out[dst++] = s2 << 4; // Scale to 16-bit
    }
}
```
