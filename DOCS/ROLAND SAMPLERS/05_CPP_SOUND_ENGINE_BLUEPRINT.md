# Roland S-7xx C++ Sound Engine Blueprint (`RolandS7xxSoundEngine`)

> **Target Namespace**: `abd::synth::roland_s7xx`  
> **Source Locations**: `ABDShared/Code/SynthEngines/RolandS7xx/`  
> **Host Integration**: `ABDMCX0X/Source/Core/McxEngineRegistry.h` and `McxMultiBankManager.cpp`

---

## 1. Class Structure & File Breakdown

Following the strict ABD modular standard (< 200–250 lines per translation unit):

1. `RolandS7xxCore.h` / `RolandS7xxCore.cpp`: Data types, `ParamId` enum, `kParamInfo` descriptors, mathematical curve helpers (`hzToTvf`, `tvfToHz`, `msToRate`, `rateToMs`).
2. `RolandS7xxSoundEngine.h`: Engine facade class inheriting from `SynthEngine` / `ISoundEngine`.
3. `RolandS7xxSoundEngine.cpp`: Lifecycle, note-on/off, MIDI dispatch, voice allocation.
4. `RolandS7xxSoundEngineParams.cpp`: `setParamByKey()`, `getParamByKey()`, canonical alias resolution (`cutoffHz`, `p1.amp.t1Ms`, etc.).
5. `RolandS7xxSoundEngineState.cpp`: JSON state serialization / deserialization.
6. `RolandS7xxVoice.h` / `RolandS7xxVoice.cpp`: Polyphonic voice DSP, resampler, Roland TVF biquad, 4T/4L rate-based envelope generators, and "Analog Feel" drift generator.

---

## 2. Core Definitions (`RolandS7xxCore.h`)

```cpp
#pragma once

#include <string_view>
#include <array>
#include <cmath>
#include <algorithm>

namespace abd::synth::roland_s7xx
{

enum class ParamId : int
{
    PatchLevel,
    PatchPan,
    OctaveShift,
    CoarseTune,
    FineTune,
    AnalogFeel,
    Priority,
    PartialLevel,
    PartialPan,
    FilterMode,
    Cutoff,
    Resonance,
    CutoffKeyFollow,
    TvfVelSens,
    TvfEnvDepth,
    TvfT1, TvfL1, TvfT2, TvfL2, TvfT3, TvfL3, TvfT4, TvfL4,
    TvaVelSens,
    TvaLevelKeyFollow,
    TvaT1, TvaL1, TvaT2, TvaL2, TvaT3, TvaL3, TvaT4,
    LfoWaveform,
    LfoRate,
    LfoDelay,
    LfoKeySync,
    LfoPitchDepth,
    LfoTvfDepth,
    LfoTvaDepth,
    LfoPanDepth,
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo
{
    const char* key;
    float lo;
    float hi;
    float def;
};

// Inverse curve: physical Hz to Roland 0..127
inline int hzToTvf(float hz) noexcept
{
    if (!(hz > 20.0f)) return 0;
    if (hz >= 20000.0f) return 127;
    return std::clamp(static_cast<int>(std::lround(
        127.0f * std::log(hz / 20.0f) / std::log(1000.0f))), 0, 127);
}

// Forward curve: Roland 0..127 to physical Hz
inline float tvfToHz(int tvf) noexcept
{
    const float norm = std::clamp(tvf, 0, 127) / 127.0f;
    return 20.0f * std::pow(1000.0f, norm);
}

// Inverse curve: physical duration in ms to Roland Rate 0..127
inline int msToRate(float ms) noexcept
{
    if (!(ms > 4.0f)) return 127; // Instantaneous attack
    const float rate = 127.0f - 12.0f * std::log2(ms / 4.0f);
    return std::clamp(static_cast<int>(std::lround(rate)), 0, 127);
}

// Forward curve: Roland Rate 0..127 to ms
inline float rateToMs(int rate) noexcept
{
    const float clamped = static_cast<float>(std::clamp(rate, 0, 127));
    return 4.0f * std::pow(2.0f, (127.0f - clamped) / 12.0f);
}

} // namespace abd::synth::roland_s7xx
```

---

## 3. Parameter Dispatch Blueprint (`RolandS7xxSoundEngineParams.cpp`)

```cpp
#include "RolandS7xxSoundEngine.h"
#include "RolandS7xxCore.h"

namespace abd::synth::roland_s7xx
{

bool RolandS7xxSoundEngine::setParamByKey(std::string_view key, float value) noexcept
{
    if (!std::isfinite(value)) return false;

    // ─── CANONICAL PHYSICAL PIVOT ALIASES (.abdbank integration) ───
    if (key == "cutoffHz" || key == "p1.cutoffHz")
    {
        params_[static_cast<std::size_t>(ParamId::Cutoff)] = static_cast<float>(hzToTvf(value));
        refreshVoiceFilters();
        return true;
    }
    if (key == "resonance" || key == "p1.resonance")
    {
        params_[static_cast<std::size_t>(ParamId::Resonance)] = std::clamp(value * 127.0f, 0.0f, 127.0f);
        refreshVoiceFilters();
        return true;
    }
    if (key == "p1.amp.t1Ms" || key == "attackMs")
    {
        params_[static_cast<std::size_t>(ParamId::TvaT1)] = static_cast<float>(msToRate(value));
        return true;
    }
    if (key == "p1.amp.t2Ms" || key == "decayMs")
    {
        params_[static_cast<std::size_t>(ParamId::TvaT2)] = static_cast<float>(msToRate(value));
        return true;
    }
    if (key == "p1.amp.l3" || key == "sustain")
    {
        params_[static_cast<std::size_t>(ParamId::TvaL3)] = std::clamp(value * 127.0f, 0.0f, 127.0f);
        return true;
    }
    if (key == "p1.amp.t4Ms" || key == "releaseMs")
    {
        params_[static_cast<std::size_t>(ParamId::TvaT4)] = static_cast<float>(msToRate(value));
        return true;
    }

    // ─── NATIVE CDD PARAMETERS ───
    const int idx = paramIndex(key);
    if (idx >= 0)
    {
        params_[static_cast<std::size_t>(idx)] = std::clamp(value, kParamInfo[idx].lo, kParamInfo[idx].hi);
        return true;
    }
    return false;
}

} // namespace abd::synth::roland_s7xx
```

---

## 4. Voice DSP & TVF Biquad Architecture (`RolandS7xxVoice.cpp`)

```cpp
// Roland TVF Multimode Biquad Filter Calculation:
void RolandS7xxVoice::updateTvfCoefficients(float sampleRate) noexcept
{
    const float rawCutoff = engine_.param(ParamId::Cutoff);
    const float rawReso = engine_.param(ParamId::Resonance);
    const int filterMode = static_cast<int>(engine_.param(ParamId::FilterMode)); // 0=Off, 1=LPF, 2=BPF, 3=HPF

    if (filterMode == 0) {
        filterEnabled_ = false;
        return;
    }
    filterEnabled_ = true;

    // Modulate cutoff by envelope and velocity
    const float effectiveCutoffHz = std::clamp(
        tvfToHz(static_cast<int>(rawCutoff)) * tvfEnvMult_, 20.0f, sampleRate * 0.48f);

    // Roland resonance curve: gentle below 80, steep saturation above 100
    const float qNorm = rawReso / 127.0f;
    const float qFactor = 0.707f + (qNorm * qNorm * 18.0f);

    const float omega = 2.0f * 3.1415926535f * effectiveCutoffHz / sampleRate;
    const float sinOmega = std::sin(omega);
    const float cosOmega = std::cos(omega);
    const float alpha = sinOmega / (2.0f * qFactor);

    if (filterMode == 1) // LPF (4-pole cascaded or 2-pole)
    {
        b0_ = (1.0f - cosOmega) * 0.5f;
        b1_ = 1.0f - cosOmega;
        b2_ = (1.0f - cosOmega) * 0.5f;
        a0_ = 1.0f + alpha;
        a1_ = -2.0f * cosOmega;
        a2_ = 1.0f - alpha;
    }
    else if (filterMode == 2) // BPF
    {
        b0_ = alpha;
        b1_ = 0.0f;
        b2_ = -alpha;
        a0_ = 1.0f + alpha;
        a1_ = -2.0f * cosOmega;
        a2_ = 1.0f - alpha;
    }
    else if (filterMode == 3) // HPF
    {
        b0_ = (1.0f + cosOmega) * 0.5f;
        b1_ = -(1.0f + cosOmega);
        b2_ = (1.0f + cosOmega) * 0.5f;
        a0_ = 1.0f + alpha;
        a1_ = -2.0f * cosOmega;
        a2_ = 1.0f - alpha;
    }

    // Normalize
    b0_ /= a0_; b1_ /= a0_; b2_ /= a0_;
    a1_ /= a0_; a2_ /= a0_;
}
```

---

## 5. Host Integration Checklist for `ABDMCX0X`

1. **`McxEngineRegistry.h`**:
   - Add `kRolandS7xxTypeIndex` to engine type enum.
   - Add `RolandS7xxSoundEngine& rolandS7xx(int partIdx)` accessor.
2. **`McxMultiBankManager.cpp`**:
   - In `loadToneToPart()`, add branch:
     ```cpp
     if (engine.getPartEngineTypeIndex(clampedPart) == McxEngineRegistry::kRolandS7xxTypeIndex)
     {
         auto& roland = engine.engineRegistry().rolandS7xx(clampedPart);
         // Propagate canonical physical parameters from loaded tone
         const auto& pc = tone->partials[0];
         if (pc.cutoffHz > 20.0f && pc.cutoffHz < 20000.0f)
             roland.setParamByKey("cutoffHz", pc.cutoffHz);
         if (pc.resonance >= 0.0f)
             roland.setParamByKey("resonance", pc.resonance);
         if (pc.ampEnv.t1Ms > 0.0f)
             roland.setParamByKey("p1.amp.t1Ms", pc.ampEnv.t1Ms);
         // ...
     }
     ```
3. **Vitest / Unit Test**:
   - Add `tests/rolandS7xxConversion.test.js` validating $\pm 5\%$ accuracy across physical transformations.
