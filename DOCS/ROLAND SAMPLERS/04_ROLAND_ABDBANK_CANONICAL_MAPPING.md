# Roland Sampler — `.abdbank` Physical Mapping & Vendor Block Specification

> **Principles**:
> 1. Hub-and-Spoke pivot: All cross-sampler conversions pass strictly through `.abdbank` physical units (Hz, ms, 0.0..1.0).
> 2. Bit-exact native playback: Stored in isolated `manifest.rolandS7xx` / `manifest.rolandS5xx` vendor blocks.
> 3. Clean-Room curves: Mathematical forward and inverse formulas declared without empirical fabrication (`measured: false`).

---

## 1. Physical Parameter Mapping Laws

### 1.1 TVF Cutoff Frequency ($\text{raw} \leftrightarrow \text{Hz}$)
The Roland S-7xx and S-5xx TVF uses a 7-bit parameter ($0 \le P \le 127$) corresponding to an exponential frequency scale spanning approximately $20\,\text{Hz}$ to $20\,000\,\text{Hz}$:

$$\text{Hz}(P) = 20.0 \times \left(\frac{20000.0}{20.0}\right)^{\frac{P}{127.0}} = 20.0 \times 1000.0^{\frac{P}{127.0}}$$

**Inverse Law ($Hz \to P$)**:
$$P = \text{clamp}\left(\operatorname{round}\left(127.0 \times \frac{\log(Hz / 20.0)}{\log(1000.0)}\right), 0, 127\right)$$

*Reference values*:
- Panel 0 $\to 20.0\,\text{Hz}$
- Panel 42 $\to 199.5\,\text{Hz}$
- Panel 63 $\to 632.5\,\text{Hz}$
- Panel 84 $\to 1\,995\,\text{Hz}$
- Panel 105 $\to 6\,310\,\text{Hz}$
- Panel 127 $\to 20\,000\,\text{Hz}$

### 1.2 TVF Resonance ($Q \leftrightarrow \text{norm}$)
Roland resonance ranges from 0 to 127. Normalized canonical mapping:
$$\text{norm}(P) = \frac{P}{127.0}, \quad P = \operatorname{round}(\text{norm} \times 127.0)$$

### 1.3 TVA & TVF Envelope Times ($T_n \leftrightarrow \text{ms}$)
In the Roland 4T/4L architecture, higher rate values denote faster transitions. The duration in milliseconds follows an exponential decay of duration as the rate increases:
$$\text{ms}(T) = 4.0 \times 2.0^{\frac{127 - T}{12.0}}$$

**Inverse Law ($\text{ms} \to T$)**:
$$T = \text{clamp}\left(\operatorname{round}\left(127.0 - 12.0 \times \log_2\left(\frac{\max(\text{ms}, 4.0)}{4.0}\right)\right), 0, 127\right)$$

*Reference values*:
- Rate 127 $\to 4.0\,\text{ms}$ (instantaneous percussive attack)
- Rate 103 $\to 16.0\,\text{ms}$
- Rate 79 $\to 64.0\,\text{ms}$
- Rate 55 $\to 256.0\,\text{ms}$
- Rate 31 $\to 1\,024.0\,\text{ms}$ (approx. 1 sec)
- Rate 7 $\to 4\,096.0\,\text{ms}$ (approx. 4.1 sec)
- Rate 0 $\to 6\,150.0\,\text{ms}$

### 1.4 Envelope Levels ($L_n \leftrightarrow \text{norm}$)
Linear normalized scaling from 0 to 127:
$$\text{norm}(L) = \frac{L}{127.0}, \quad L = \operatorname{round}(\text{norm} \times 127.0)$$

---

## 2. Universal Manifest Schema (`manifest.json`)

When an `.abdbank` soundbank is generated from a Roland S-7xx or S-5xx disk:

```json
{
  "formatId": "abdbank",
  "version": "1.0.0",
  "bankId": "roland_s760_orchestral_strings",
  "name": "Roland S-760 Orchestral Strings",
  "author": "Clean-Room Extracted Archive",
  "targetHardwareFamily": "Roland S-7xx Clean-Room Compatible",
  "compatibleEngines": ["roland_s7xx_synth", "structured_rompler", "emax_synth"],
  "tones": [
    {
      "id": "t_001",
      "name": "Analog Warmth",
      "category": "Pad",
      "partials": [
        {
          "cutoffHz": 3200.0,
          "resonance": 0.25,
          "filterModel": "roland_tvf_lpf24",
          "filterType": "lpf",
          "ampEnv4T4L": {
            "t1Ms": 25.0,
            "t2Ms": 120.0,
            "t3Ms": 500.0,
            "t4Ms": 350.0,
            "l0": 0.0,
            "l1": 1.0,
            "l2": 0.85,
            "l3": 0.70,
            "l4": 0.0
          }
        }
      ]
    }
  ],
  "rolandS7xx": {
    "engineTypeId": "roland_s7xx_synth",
    "measured": false,
    "patchCommon": {
      "level": 100,
      "pan": 0,
      "coarseTune": 0,
      "fineTune": 0,
      "analogFeel": 24,
      "priority": 1
    },
    "partials": [
      {
        "partialIndex": 0,
        "name": "Warmth_Part",
        "filterMode": 1,
        "cutoff": 92,
        "resonance": 32,
        "cutoffKeyFollow": 100,
        "tvfRates": [115, 80, 50, 60],
        "tvfLevels": [127, 100, 80, 0],
        "tvaRates": [118, 75, 45, 55],
        "tvaLevels": [127, 110, 90, 0],
        "lfo": {
          "waveform": 0,
          "rate": 45,
          "delay": 15,
          "pitchDepth": 8,
          "tvfDepth": 12
        },
        "smt": [
          {
            "sampleIndex": 0,
            "waveId": "w_001",
            "velLow": 1,
            "velHigh": 90,
            "fadeLow": 0,
            "fadeHigh": 15,
            "pan": -10,
            "level": 110
          },
          {
            "sampleIndex": 1,
            "waveId": "w_002",
            "velLow": 80,
            "velHigh": 127,
            "fadeLow": 15,
            "fadeHigh": 0,
            "pan": 10,
            "level": 127
          }
        ]
      }
    ]
  }
}
```

---

## 3. TypeScript Builder Implementation (`extractRolandS7xxPhysicalPatch`)

In `ABDNeuModMakr/src/core/abdbank/rolandS7xxBank.ts`:
```typescript
import type { McxPartialConfig } from './types.ts';

export function tvfToHz(panel: number): number {
  const norm = Math.max(0, Math.min(127, panel)) / 127.0;
  return 20.0 * Math.pow(1000.0, norm);
}

export function rolandRateToMs(rate: number): number {
  const clamped = Math.max(0, Math.min(127, rate));
  return 4.0 * Math.pow(2.0, (127.0 - clamped) / 12.0);
}

export function extractRolandS7xxPhysicalPatch(
  rawPartial: { cutoff: number; resonance: number; tvaRates: number[]; tvaLevels: number[] }
): Partial<McxPartialConfig> {
  return {
    cutoffHz: tvfToHz(rawPartial.cutoff),
    resonance: rawPartial.resonance / 127.0,
    filterModel: 'roland_tvf_lpf24' as any,
    filterType: 'lpf',
    ampEnv4T4L: {
      t1Ms: rolandRateToMs(rawPartial.tvaRates[0] ?? 127),
      t2Ms: rolandRateToMs(rawPartial.tvaRates[1] ?? 80),
      t3Ms: 1000.0,
      t4Ms: rolandRateToMs(rawPartial.tvaRates[3] ?? 60),
      l0: 0.0,
      l1: (rawPartial.tvaLevels[0] ?? 127) / 127.0,
      l2: (rawPartial.tvaLevels[1] ?? 100) / 127.0,
      l3: (rawPartial.tvaLevels[2] ?? 80) / 127.0,
      l4: 0.0,
    },
  };
}
```
