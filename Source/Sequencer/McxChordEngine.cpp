#include "McxChordEngine.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace abdmcx
{
namespace
{
// Pitch-class steps relative to the scale tonic. Data only; shared facts of
// standard music theory, independently transcribed here.
constexpr std::array<std::array<uint8_t, 7>, 10> kScaleSteps { {
    { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 },
    { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 3, 5, 7, 9, 11 },
    { 0, 2, 4, 7, 9, 0, 0 },  { 0, 3, 5, 7, 10, 0, 0 },
    { 0, 3, 5, 6, 7, 10, 0 }, { 0, 2, 3, 5, 7, 9, 10 },
    { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 4, 6, 7, 9, 11 }
} };
constexpr std::array<uint8_t, 10> kScaleLengths { 7, 7, 7, 7, 5, 5, 6, 7, 7, 7 };
// Row into kDiatonicQualities, or 7 when the quality is derived from scale steps.
constexpr std::array<uint8_t, 10> kDiatonicRow { 0, 1, 2, 3, 7, 7, 7, 4, 5, 6 };
using Quality = McxChordQuality;
constexpr std::array<std::array<uint8_t, 7>, 7> kDiatonicQuality { {
    { 0, 1, 1, 0, 0, 1, 2 }, { 1, 2, 0, 1, 1, 0, 0 },
    { 1, 2, 4, 1, 0, 0, 2 }, { 1, 1, 4, 0, 0, 2, 2 },
    { 1, 1, 0, 0, 1, 2, 0 }, { 0, 1, 2, 0, 1, 1, 0 },
    { 0, 0, 1, 2, 0, 1, 1 }
} };
// ROOT, THIRD, FIFTH, EXT1, EXT2 (-1 = unused slot).
constexpr std::array<std::array<int8_t, 5>, 30> kQualityIntervals { {
    { 0, 4, 7, -1, -1 }, { 0, 3, 7, -1, -1 }, { 0, 3, 6, -1, -1 }, { 0, 4, 6, -1, -1 }, { 0, 4, 8, -1, -1 },
    { 0, 5, 7, -1, -1 }, { 0, 2, 7, -1, -1 }, { 0, 4, 7, 11, -1 }, { 0, 3, 7, 10, -1 },
    { 0, 4, 7, 10, -1 }, { 0, 4, 7, 9, -1 }, { 0, 3, 7, 9, -1 }, { 0, 4, 7, 11, 14 },
    { 0, 3, 7, 10, 14 }, { 0, 4, 7, 10, 15 }, { 0, 3, 6, 10, -1 }, { 0, 4, 7, 10, 14 },
    { 0, 4, 7, 14, -1 }, { 0, 4, 7, 17, -1 }, { 0, 3, 7, 10, 17 }, { 0, 5, 7, 10, -1 },
    { 0, 3, 7, 11, -1 }, { 0, 4, 7, 11, 21 }, { 0, 4, 7, 9, 14 }, { 0, 4, 7, 10, 13 },
    { 0, 4, 6, 10, 13 }, { 0, 4, 7, 11, 18 }, { 0, 4, 7, 10, 21 }, { 0, 3, 6, 9, -1 }
} };

constexpr uint8_t clampNote(int value) noexcept
{
    return value < 0 ? 0u : (value > 127 ? 127u : static_cast<uint8_t>(value));
}
uint16_t pitchMask(Quality quality) noexcept
{
    uint16_t mask = 0;
    for (int8_t interval : kQualityIntervals[static_cast<std::size_t>(quality)])
        if (interval >= 0) mask |= static_cast<uint16_t>(1u << (interval % 12));
    return mask;
}
Quality inferQuality(int third, int fifth) noexcept
{
    if (third == 4 && fifth == 7) return Quality::Major;
    if (third == 3 && fifth == 7) return Quality::Minor;
    if (third == 3 && fifth == 6) return Quality::Dim;
    if (third == 4 && fifth == 6) return Quality::Flat5;
    if (third == 4 && fifth == 8) return Quality::Aug;
    if (third == 2 && fifth == 7) return Quality::Sus2;
    if (third == 5 && fifth == 7) return Quality::Sus4;
    if (third == 3) return Quality::Minor;
    if (third == 4) return Quality::Major;
    if (third == 5) return Quality::Sus4;
    if (third == 2) return Quality::Sus2;
    if (third == 7) return Quality::Flat5;
    return Quality::Major;
}
} // namespace

uint8_t McxChordEngine::scaleLength(McxScaleType scale) noexcept
{
    const auto index = static_cast<std::size_t>(scale);
    return index < kScaleLengths.size() ? kScaleLengths[index] : 0u;
}
const std::array<int8_t, 5>& McxChordEngine::qualityIntervals(McxChordQuality quality) noexcept
{
    const auto index = static_cast<std::size_t>(quality);
    return kQualityIntervals[index < kQualityIntervals.size() ? index : 0u];
}
McxChordQuality McxChordEngine::qualityForDegree(McxScaleType scale, uint8_t degree) noexcept
{
    const auto index = static_cast<std::size_t>(scale);
    if (index >= kScaleLengths.size() || degree == 0) return Quality::Major;
    const uint8_t step = static_cast<uint8_t>(degree - 1u);
    const uint8_t row = kDiatonicRow[index];
    if (row != 7u)
        return static_cast<Quality>(kDiatonicQuality[row][step % 7u]);

    const uint8_t length = kScaleLengths[index];
    const auto& notes = kScaleSteps[index];
    const int rootStep = notes[step % length];
    const int third = notes[(step + 2u) % length] + 12 * ((step + 2u) / length) - rootStep;
    const int fifth = notes[(step + 4u) % length] + 12 * ((step + 4u) / length) - rootStep;
    return inferQuality(third, fifth);
}
uint8_t McxChordEngine::degreeRoot(uint8_t rootMidiNote, McxScaleType scale, uint8_t degree) noexcept
{
    const auto index = static_cast<std::size_t>(scale);
    if (index >= kScaleLengths.size() || degree == 0) return rootMidiNote;
    const uint8_t length = kScaleLengths[index];
    const uint8_t step = degree - 1u;
    const int note = static_cast<int>(rootMidiNote) + kScaleSteps[index][step % length]
                   + 12 * static_cast<int>(step / length);
    return clampNote(note);
}
void McxChordEngine::sortCounted(std::array<uint8_t, kMcxChordMaxNotes>& notes, uint8_t count) noexcept
{
    for (uint8_t i = 1; i < count; ++i)
    {
        const uint8_t value = notes[i];
        int8_t j = static_cast<int8_t>(i) - 1;
        while (j >= 0 && notes[static_cast<std::size_t>(j)] > value)
        {
            notes[static_cast<std::size_t>(j) + 1u] = notes[static_cast<std::size_t>(j)];
            --j;
        }
        notes[static_cast<std::size_t>(j) + 1u] = value;
    }
}
void McxChordEngine::raiseLowest(std::array<uint8_t, kMcxChordMaxNotes>& notes, uint8_t count) noexcept
{
    if (count == 0) return;
    uint8_t lowestIndex = 0;
    for (uint8_t i = 1; i < count; ++i)
        if (notes[i] < notes[lowestIndex]) lowestIndex = i;
    if (notes[lowestIndex] <= 115) notes[lowestIndex] = static_cast<uint8_t>(notes[lowestIndex] + 12);
}
McxChordNotes McxChordEngine::generateChordNotes(uint8_t rootMidiNote, McxChordQuality quality,
                                                  McxChordVoicing voicing, int8_t inversion) noexcept
{
    McxChordNotes result {};
    std::array<uint8_t, kMcxChordMaxNotes> slots {};
    uint8_t count = 0;
    for (int8_t interval : qualityIntervals(quality))
    {
        if (interval < 0) continue;
        const uint8_t note = clampNote(static_cast<int>(rootMidiNote) + interval);
        bool duplicate = false;
        for (uint8_t i = 0; i < count; ++i) duplicate = duplicate || slots[i] == note;
        if (!duplicate && count < kMcxChordMaxNotes) slots[count++] = note;
    }
    if (count == 0) slots[count++] = clampNote(rootMidiNote);
    sortCounted(slots, count);

    int lifts = std::clamp(static_cast<int>(inversion), 0, 2);
    if (voicing == McxChordVoicing::Inversion1) lifts = std::max(lifts, 1);
    if (voicing == McxChordVoicing::Inversion2) lifts = std::max(lifts, 2);
    for (int i = 0; i < lifts; ++i) raiseLowest(slots, count);
    sortCounted(slots, count);
    uint8_t unique = 0;
    for (uint8_t i = 0; i < count; ++i)
        if (i == 0 || slots[i] != slots[unique - 1u]) slots[unique++] = slots[i];
    count = unique;

    // OPEN: root - fifth - third an octave up (the familiar 1-5-3 order).
    if (voicing == McxChordVoicing::Open && count >= 3)
    {
        const uint8_t third = slots[1];
        slots[1] = slots[2];
        slots[2] = clampNote(static_cast<int>(third) + 12);
    }
    for (uint8_t i = 0; i < count; ++i) result.notes[i] = slots[i];
    result.count = count;
    return result;
}
McxChordNotes McxChordEngine::generateChordNotes(uint8_t rootMidiNote, McxScaleType scale,
                                                  uint8_t degree, McxChordVoicing voicing,
                                                  int8_t inversion) noexcept
{
    const uint8_t degreeRootNote = degreeRoot(rootMidiNote, scale, degree);
    return generateChordNotes(degreeRootNote, qualityForDegree(scale, degree), voicing, inversion);
}
McxChordNotes McxChordEngine::generateChordNotes(const McxChordDefinition& definition) noexcept
{
    return generateChordNotes(definition.rootMidiNote, definition.scale, definition.degree,
                              definition.voicing, definition.inversion);
}
float McxChordEngine::nextRandom() noexcept
{
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return static_cast<float>(rngState_ >> 8) / 16777216.0f;
}
McxStrumSequence McxChordEngine::strum(const McxChordNotes& chord, const McxStrumConfig& config,
                                       uint8_t baseVelocity) noexcept
{
    McxStrumSequence result {};
    rngState_ = config.seed != 0u ? config.seed : 0x9E3779B9u;
    const bool upward = config.direction == McxStrumDirection::Up
        || (config.direction == McxStrumDirection::Alternate && alternateUp_);
    if (config.direction == McxStrumDirection::Alternate) alternateUp_ = !alternateUp_;
    const double ticksPerMs = static_cast<double>(kMcxChordPpq) * config.bpm / 60000.0;
    const float spacing = std::clamp(config.spacingMs, 0.0f, 2000.0f);

    for (uint8_t i = 0; i < chord.count && i < kMcxChordMaxNotes; ++i)
    {
        const uint8_t index = upward ? static_cast<uint8_t>(chord.count - 1u - i) : i;
        const float jitter = (nextRandom() * 2.0f - 1.0f) * std::max(config.humanizeMs, 0.0f);
        const int delay = std::max(0, static_cast<int>(std::lround(static_cast<float>(i) * spacing + jitter)));
        float velocity = static_cast<float>(baseVelocity)
            * (1.0f + (nextRandom() * 2.0f - 1.0f) * std::clamp(config.velocitySpread, 0.0f, 1.0f));
        if (i == 0) velocity *= 1.06f;
        auto& event = result.events[i];
        event.note = chord.notes[index];
        event.velocity = clampNote(static_cast<int>(std::lround(velocity)));
        event.velocity = std::max<uint8_t>(1, event.velocity);
        event.delayMs = delay;
        event.delayTicks = static_cast<int32_t>(std::lround(static_cast<double>(delay) * ticksPerMs));
    }
    result.count = chord.count;
    return result;
}
bool McxChordMemory::store(uint8_t pad, const McxChordDefinition& definition,
                           const McxChordNotes* explicitNotes) noexcept
{
    if (pad >= kMcxChordMemorySlots) return false;
    auto& slot = slots_[pad];
    slot.definition = definition;
    slot.notes = explicitNotes != nullptr ? *explicitNotes
                                          : McxChordEngine::generateChordNotes(definition);
    if (explicitNotes == nullptr)
        slot.definition.quality = McxChordEngine::qualityForDegree(definition.scale, definition.degree);
    slot.valid = true;
    return true;
}
bool McxChordMemory::capture(uint8_t pad, const uint8_t* notes, std::size_t count) noexcept
{
    if (pad >= kMcxChordMemorySlots || notes == nullptr || count == 0) return false;
    uint8_t lowest = notes[0];
    for (std::size_t i = 1; i < count; ++i) lowest = std::min(lowest, notes[i]);
    uint16_t held = 0;
    for (std::size_t i = 0; i < count; ++i)
        held |= static_cast<uint16_t>(1u << ((notes[i] - lowest) % 12));

    int bestScore = -1000;
    auto best = Quality::Major;
    for (uint8_t q = 0; q < static_cast<uint8_t>(Quality::Count); ++q)
    {
        const uint16_t candidate = pitchMask(static_cast<Quality>(q));
        const int score = 2 * std::popcount(static_cast<uint16_t>(held & candidate))
                        - std::popcount(static_cast<uint16_t>(candidate & static_cast<uint16_t>(~held)))
                        - std::popcount(static_cast<uint16_t>(held & static_cast<uint16_t>(~candidate)));
        if (score > bestScore) { bestScore = score; best = static_cast<Quality>(q); }
    }
    McxChordDefinition definition {};
    definition.rootMidiNote = lowest;
    definition.quality = best;
    McxChordNotes voiced {};
    for (std::size_t i = 0; i < count && voiced.count < kMcxChordMaxNotes; ++i)
    {
        const uint8_t note = notes[i] > 127 ? 127u : notes[i];
        bool duplicate = false;
        for (uint8_t j = 0; j < voiced.count; ++j) duplicate = duplicate || voiced.notes[j] == note;
        if (!duplicate) voiced.notes[voiced.count++] = note;
    }
    for (uint8_t i = 1; i < voiced.count; ++i)
        for (int8_t j = static_cast<int8_t>(i) - 1;
             j >= 0 && voiced.notes[static_cast<std::size_t>(j)] > voiced.notes[static_cast<std::size_t>(j) + 1u]; --j)
            std::swap(voiced.notes[static_cast<std::size_t>(j)], voiced.notes[static_cast<std::size_t>(j) + 1u]);
    return store(pad, definition, &voiced);
}
const McxChordSlot* McxChordMemory::get(uint8_t pad) const noexcept
{
    return pad < kMcxChordMemorySlots && slots_[pad].valid ? &slots_[pad] : nullptr;
}
McxChordSlot* McxChordMemory::get(uint8_t pad) noexcept
{
    return pad < kMcxChordMemorySlots && slots_[pad].valid ? &slots_[pad] : nullptr;
}
void McxChordMemory::clear(uint8_t pad) noexcept
{
    if (pad < kMcxChordMemorySlots) slots_[pad] = McxChordSlot {};
}
void McxChordMemory::clearAll() noexcept
{
    slots_ = {};
}
uint8_t McxChordMemory::usedCount() const noexcept
{
    uint8_t used = 0;
    for (const auto& slot : slots_) if (slot.valid) ++used;
    return used;
}
} // namespace abdmcx
