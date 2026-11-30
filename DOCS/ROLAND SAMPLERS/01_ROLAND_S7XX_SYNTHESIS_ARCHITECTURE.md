# Roland S-7xx Synthesis & Voice Signal Chain Architecture

> **Clean-Room Source Evidence**: Extracted from Roland SP-700 Upper ROM (`M27C020-IC54-UPPER-v1.12.bin` offsets `0x27ff0`–`0x28900`) and S-760 firmware.

---

## 1. Complete Voice Signal Chain

A single voice in the Roland S-7xx engine executes the following signal flow per audio frame:

```
[ MIDI Note On (Note, Vel) ]
             │
             ├── Pitch Calculator (Key, Coarse, Fine, Pitch Env, LFO1/2, "Analog Feel")
             │
             ▼
[ SMT (Sample Mix Table) Selector ]
   Evaluates 4 Sample Sub-Layers per Partial:
   - Check Velocity Window: V.L <= Vel <= V.H
   - Compute Crossfade Weight: F.L / F.H crossfade ramps
   - Linear / Cubic Sample Resampler (30kHz / 44.1kHz / 48kHz native)
             │
             ▼ Summed SMT Audio Output
             │
             ▼
[ TVF (Time Variant Filter) ]
   - Filter Mode: Off | LPF (-24dB/oct) | BPF (-12dB/oct) | HPF (-24dB/oct)
   - Cutoff Calculation: CutOff Freq (0..127) + Cutoff KeyFollow + VelSens + TVF Envelope
   - Resonance (0..127) with mild analog saturation
   - TVF 4T/4L Rate-Based Envelope (T1..T4, L1..L4)
             │
             ▼ Filtered Audio
             │
             ▼
[ TVA (Time Variant Amplifier) ]
   - Level Calculation: Partial Lev (0..127) + Patch Lev + Level KeyFollow + VelSens
   - TVA 4T/4L Rate-Based Envelope (T1..T4, L1..L4)
   - Panning (L64 .. 0 .. R63) + LFO Pan Depth
             │
             ▼
[ Output Stage & Bus Routing ]
   - Individual Output Assign (1:4st, 2:MIX, 3:1st+6outs, 4:8outs)
```

---

## 2. Subsystem Specifications

### 2.1 SMT (Sample Mix Table)
Each Partial contains **4 sample sub-layers**. Each sub-layer provides independent key and velocity conditioning:
- **`Sample Index`**: Pointer into the Sample Directory (0..8191).
- **`K.F` (Key Follow)**: Pitch tracking factor (Off, 0.2, 0.5, 1.0, 1.5, 2.0).
- **`C.T` (Coarse Tune)**: -48 .. +48 semitones.
- **`F.T` (Fine Tune)**: -50 .. +50 cents.
- **`Pan`**: -64 (Left) .. 0 (Center) .. +63 (Right).
- **`Lev` (Level)**: 0 .. 127.
- **`V.L` (Velocity Low)** & **`V.H` (Velocity High)**: 1 .. 127.
- **`F.L` (Fade Low)** & **`F.H` (Fade High)**: 0 .. 127.
  - When `Vel < V.L + F.L`: Gain ramps linearly from 0.0 to 1.0.
  - When `Vel > V.H - F.H`: Gain ramps linearly from 1.0 to 0.0.

### 2.2 TVF (Time Variant Filter)
The Roland S-7xx TVF is celebrated for its musicality, warm resonance, and clean top-end without harsh digital aliasing.
- **Filter Modes**:
  1. `Off`: Bypasses filter calculations.
  2. `LPF`: 4-pole (-24 dB/oct) low-pass filter with resonance.
  3. `BPF`: 2-pole (-12 dB/oct) band-pass filter with center frequency resonance.
  4. `HPF`: 4-pole (-24 dB/oct) high-pass filter with resonance.
- **`CutOff Freq` (0..127)**: Mapped logarithmically from ~20 Hz to ~20 kHz (see [`04_ROLAND_ABDBANK_CANONICAL_MAPPING.md`](./04_ROLAND_ABDBANK_CANONICAL_MAPPING.md)).
- **`Resonance` (0..127)**: Controls filter feedback gain $Q$. Values above 100 enter self-oscillation.
- **`CutOff KF` (Key Follow)**: -100% .. +200% centered around `KF Point` (A0 .. C8).
- **`Vel-Curve`**: 4 selectable velocity curves:
  - `1`: Linear
  - `2`: Exponential / S-curve
  - `3`: Logarithmic (soft touch sensitive)
  - `4`: High-threshold compressed
- **`Vel-C.Sens`**: -63 .. +63 velocity sensitivity scaling.

### 2.3 TVF & TVA 4T/4L Envelopes
Both TVF and TVA use Roland's classic **4-Rate / 4-Level** envelope generators:
- **`Time 1` ($T_1$)**: Attack time from 0 to Level 1.
- **`Level 1` ($L_1$)**: Attack peak level (0..127).
- **`Time 2` ($T_2$)**: Decay time from Level 1 to Level 2.
- **`Level 2` ($L_2$)**: Breakpoint level (0..127).
- **`Time 3` ($T_3$)**: Decay time from Level 2 to Level 3.
- **`Level 3` ($L_3$)**: Sustain level (held while key is depressed).
- **`Time 4` ($T_4$)**: Release time from Level 3 to 0.
- **`Level 4` ($L_4$)**: Release level (normally 0).

*Rate Math*: Unlike standard ADSR where parameters represent durations directly, Roland rates represent **slope speed** (rate of change):
$$\Delta V = \frac{L_{target} - L_{current}}{\text{duration}(T_n)}$$
Higher rate value = faster slope speed = shorter duration.

### 2.4 Dual LFO Subsystem
Each Partial contains two independent multi-waveform LFOs:
- **`Waveforms`**:
  - `Sin`: Pure Sine wave
  - `Tri`: Triangle wave
  - `SwUP`: Rising Sawtooth
  - `SwDW`: Falling Sawtooth
  - `Squ`: 50% Bipolar Square
  - `Rnd`: Sample & Hold Random steps
  - `B.UP`: Bender Up ramp
  - `B.DW`: Bender Down ramp
- **`Rate` (0..127)**: 0.1 Hz to 30.0 Hz.
- **`Detune`**: Subtle frequency offset between LFO phases.
- **`Delay` (0..127)**: Initial delay before LFO oscillation kicks in.
- **`Key Sync`**: Resets LFO phase on Note-On if enabled.
- **Destinations & Depths**:
  - `Pitch Depth` (Vibrato)
  - `TVF Depth` (Wah / Filter sweep)
  - `TVA Depth` (Tremolo)
  - `PAN Depth` (Auto-pan)

### 2.5 "Analog Feel" (Pitch & Cutoff Micro-Drift)
One of the trademark features found in `Patch Common (PchCom2)`:
- Range: `0` (Off) to `127` (Maximum).
- Function: Introduces correlated low-frequency noise (1/f pink noise) and subtle voice-to-voice temperature variance to pitch and filter cutoff, emulating the slight instability of analog VCO/VCF circuits.
