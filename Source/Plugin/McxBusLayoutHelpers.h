#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace abdmcx
{

inline bool isMcxBusesLayoutSupported(const juce::AudioProcessor::BusesLayout& layouts)
{
    const auto main = layouts.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::stereo() && main != juce::AudioChannelSet::mono())
        return false;
    for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
    {
        const auto& set = layouts.outputBuses[static_cast<std::size_t>(bus)];
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

/** Bit N marks part N (1..15) routed to aux bus N; part 0 always stays on Main. */
[[nodiscard]] inline std::uint64_t enabledAuxPartMask(const juce::AudioProcessor& proc) noexcept
{
    std::uint64_t mask = 0ull;
    for (int bus = 1; bus < proc.getBusCount(false) && bus <= 15; ++bus)
    {
        const auto* b = proc.getBus(false, bus);
        if (b != nullptr && b->isEnabled() && b->getCurrentLayout() == juce::AudioChannelSet::stereo())
            mask |= (1ull << static_cast<unsigned>(bus));
    }
    return mask;
}

inline void clearPartStems(std::vector<float>& stemL, std::vector<float>& stemR,
                           std::uint64_t mask, int numSamples) noexcept
{
    const std::size_t stride = static_cast<std::size_t>(std::max(0, numSamples));
    if (stride == 0 || stemL.size() < 16u * stride || stemR.size() < 16u * stride) return;
    for (int bus = 1; bus <= 15; ++bus)
    {
        if ((mask & (1ull << static_cast<unsigned>(bus))) == 0ull) continue;
        std::fill_n(stemL.begin() + static_cast<std::ptrdiff_t>(bus) * static_cast<std::ptrdiff_t>(stride), stride, 0.0f);
        std::fill_n(stemR.begin() + static_cast<std::ptrdiff_t>(bus) * static_cast<std::ptrdiff_t>(stride), stride, 0.0f);
    }
}

inline void copyAuxStemsToBuses(juce::AudioProcessor& proc, juce::AudioBuffer<float>& buffer,
                                const std::vector<float>& stemL, const std::vector<float>& stemR,
                                std::uint64_t mask, int numSamples)
{
    const std::size_t stride = static_cast<std::size_t>(std::max(0, numSamples));
    if (stride == 0 || stemL.size() < 16u * stride || stemR.size() < 16u * stride) return;
    for (int bus = 1; bus < proc.getBusCount(false) && bus <= 15; ++bus)
    {
        if ((mask & (1ull << static_cast<unsigned>(bus))) == 0ull) continue;
        auto out = proc.getBusBuffer(buffer, false, bus);
        if (out.getNumChannels() < 2) continue;
        const auto offset = static_cast<std::ptrdiff_t>(bus) * static_cast<std::ptrdiff_t>(stride);
        out.copyFrom(0, 0, stemL.data() + offset, numSamples);
        out.copyFrom(1, 0, stemR.data() + offset, numSamples);
    }
}

} // namespace abdmcx
