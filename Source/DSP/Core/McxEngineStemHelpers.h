#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace abdmcx
{

inline void copyPartStem(float* stemL, float* stemR, int partIdx, int stride,
                         int offset, int count, const float* srcL, const float* srcR) noexcept
{
    if (stemL == nullptr || stemR == nullptr || stride <= 0 || partIdx < 0
        || srcL == nullptr || srcR == nullptr || count <= 0)
        return;
    const auto base = static_cast<std::size_t>(partIdx) * static_cast<std::size_t>(stride)
        + static_cast<std::size_t>(offset);
    std::copy_n(srcL, static_cast<std::size_t>(count), stemL + base);
    std::copy_n(srcR, static_cast<std::size_t>(count), stemR + base);
}

template <std::size_t N>
inline void decayPartMidiPeaks(std::array<float, N>& peaks, int numSamples, double sampleRate) noexcept
{
    const float sr = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    const float decay = std::exp(-static_cast<float>(numSamples) / (sr * 0.14f));
    for (float& peak : peaks)
    {
        peak *= decay;
        if (peak < 1.0e-4f) peak = 0.0f;
    }
}

} // namespace abdmcx
