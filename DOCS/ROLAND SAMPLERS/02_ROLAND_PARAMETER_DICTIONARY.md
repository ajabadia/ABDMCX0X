# Roland S-7xx Parameter Dictionary (Clean-Room CDD Contract)

> **Schema**: `parameter_dictionary.schema.json` v2.0.0  
> **Engine Identifier**: `roland_s7xx_synth`  
> **Clean-Room Source Evidence**: Extracted from Roland SP-700 Upper ROM (`M27C020-IC54-UPPER-v1.12.bin`) parameter definitions and verified CDD naming conventions.

---

## 1. Parameter Table

| ID | Name | Group | Scope | Min | Max | Default | Unit | Semantic Role | Wire / Notes |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| `patchLevel` | Patch Level | Common | Patch | 0 | 127 | 100 | raw | `MasterLevel` | Patch volume scaler |
| `patchPan` | Patch Panning | Common | Patch | -64 | +63 | 0 | raw | `MasterPan` | Bipolar stereo balance |
| `octaveShift` | Octave Shift | Common | Patch | -2 | +2 | 0 | oct | `OctaveTranspose` | Global pitch transposition |
| `coarseTune` | Coarse Tune | Common | Patch | -48 | +48 | 0 | semitones | `TuneCoarse` | Patch semitones offset |
| `fineTune` | Fine Tune | Common | Patch | -50 | +50 | 0 | cents | `TuneFine` | Patch fine cents offset |
| `analogFeel` | Analog Feel | Common | Patch | 0 | 127 | 0 | raw | `AnalogDrift` | Micro-drift depth (pitch/VCF) |
| `priority` | Voice Priority | Common | Patch | 0 | 1 | 1 | enum | `VoicePriority` | 0=Latest, 1=Highest |
| `partialLevel` | Partial Level | Partial | Partial | 0 | 127 | 100 | raw | `PartLevel` | Partial volume scaler |
| `partialPan` | Partial Panning | Partial | Partial | -64 | +63 | 0 | raw | `PartPan` | Bipolar partial pan |
| `filterMode` | Filter Mode | TVF | Partial | 0 | 3 | 1 | enum | `FilterType` | 0=Off, 1=LPF, 2=BPF, 3=HPF |
| `cutoff` | Cutoff Frequency | TVF | Partial | 0 | 127 | 127 | raw | `FilterCutoff` | Logarithmic 20Hz..20kHz |
| `resonance` | Resonance (Q) | TVF | Partial | 0 | 127 | 0 | raw | `FilterResonance` | Filter feedback intensity |
| `cutoffKeyFollow`| Cutoff Key Follow | TVF | Partial | -100 | +200 | 100 | % | `FilterKeyTrack` | Tracking relative to KF point |
| `tvfVelSens` | TVF Velocity Sens | TVF | Partial | -63 | +63 | 30 | raw | `FilterEnvVelocity` | Velocity to cutoff modulation |
| `tvfEnvDepth` | TVF Envelope Depth | TVF | Partial | -63 | +63 | 0 | raw | `FilterEnvAmount` | Envelope modulation depth |
| `tvfT1` | TVF Time 1 (Attack) | TVF Env | Partial | 0 | 127 | 10 | raw | `FilterEnvAttack` | Rate to Level 1 |
| `tvfL1` | TVF Level 1 | TVF Env | Partial | 0 | 127 | 127 | raw | `FilterEnvPeak` | Attack peak target |
| `tvfT2` | TVF Time 2 (Decay 1)| TVF Env | Partial | 0 | 127 | 40 | raw | `FilterEnvDecay` | Rate to Level 2 |
| `tvfL2` | TVF Level 2 | TVF Env | Partial | 0 | 127 | 100 | raw | `FilterEnvBreak` | Breakpoint target |
| `tvfT3` | TVF Time 3 (Decay 2)| TVF Env | Partial | 0 | 127 | 50 | raw | `FilterEnvSustain` | Rate to Level 3 |
| `tvfL3` | TVF Level 3 (Sustain)| TVF Env | Partial | 0 | 127 | 80 | raw | `FilterEnvSustainLevel`| Sustain level |
| `tvfT4` | TVF Time 4 (Release)| TVF Env | Partial | 0 | 127 | 30 | raw | `FilterEnvRelease` | Rate to Level 4 |
| `tvfL4` | TVF Level 4 | TVF Env | Partial | 0 | 127 | 0 | raw | `FilterEnvReleaseLevel`| Final release level |
| `tvaVelSens` | TVA Velocity Sens | TVA | Partial | -63 | +63 | 40 | raw | `AmpEnvVelocity` | Velocity to volume modulation |
| `tvaLevelKeyFollow`| TVA Level Key Follow | TVA | Partial | -100 | +100 | 0 | % | `AmpKeyTrack` | Keybed scaling |
| `tvaT1` | TVA Time 1 (Attack) | TVA Env | Partial | 0 | 127 | 5 | raw | `AmpAttack` | Rate to Level 1 |
| `tvaL1` | TVA Level 1 | TVA Env | Partial | 0 | 127 | 127 | raw | `AmpPeak` | Attack peak volume |
| `tvaT2` | TVA Time 2 (Decay 1)| TVA Env | Partial | 0 | 127 | 30 | raw | `AmpDecay` | Rate to Level 2 |
| `tvaL2` | TVA Level 2 | TVA Env | Partial | 0 | 127 | 110 | raw | `AmpBreak` | Breakpoint volume |
| `tvaT3` | TVA Time 3 (Decay 2)| TVA Env | Partial | 0 | 127 | 40 | raw | `AmpDecay2` | Rate to Level 3 |
| `tvaL3` | TVA Level 3 (Sustain)| TVA Env | Partial | 0 | 127 | 100 | raw | `AmpSustain` | Sustain volume |
| `tvaT4` | TVA Time 4 (Release)| TVA Env | Partial | 0 | 127 | 25 | raw | `AmpRelease` | Rate to zero |
| `lfoWaveform` | LFO Waveform | LFO | Partial | 0 | 7 | 0 | enum | `LfoWaveform` | Sin, Tri, SwUp, SwDw, Squ, Rnd, BUp, BDw |
| `lfoRate` | LFO Rate | LFO | Partial | 0 | 127 | 50 | raw | `LfoRate` | 0.1 Hz to 30.0 Hz |
| `lfoDelay` | LFO Delay | LFO | Partial | 0 | 127 | 0 | raw | `LfoDelay` | Onset delay in ms |
| `lfoKeySync` | LFO Key Sync | LFO | Partial | 0 | 1 | 1 | bool | `LfoSync` | Phase reset on key strike |
| `lfoPitchDepth` | LFO to Pitch Depth | LFO | Partial | 0 | 127 | 0 | raw | `LfoToPitch` | Vibrato depth |
| `lfoTvfDepth` | LFO to TVF Depth | LFO | Partial | 0 | 127 | 0 | raw | `LfoToFilter` | Filter modulation depth |
| `lfoTvaDepth` | LFO to TVA Depth | LFO | Partial | 0 | 127 | 0 | raw | `LfoToVolume` | Tremolo depth |
| `lfoPanDepth` | LFO to Pan Depth | LFO | Partial | 0 | 127 | 0 | raw | `LfoToPan` | Auto-pan depth |

---

## 2. Canonical Host Aliases

For interoperability with `ABDMCX0X` host controllers and `.abdbank` universal loaders:

- `cutoffHz` / `p1.cutoffHz`: Maps directly to `cutoff` via $f_{\text{raw}} = \text{hzToTvf}(Hz)$.
- `resonance` / `p1.resonance`: Normalized 0.0..1.0 $\to$ raw 0..127.
- `attackMs` / `p1.amp.t1Ms`: Milliseconds $\to$ Roland TVA Time 1 rate.
- `decayMs` / `p1.amp.t2Ms`: Milliseconds $\to$ Roland TVA Time 2 rate.
- `sustain` / `p1.amp.l3`: Normalized 0.0..1.0 $\to$ raw 0..127.
- `releaseMs` / `p1.amp.t4Ms`: Milliseconds $\to$ Roland TVA Time 4 rate.
