#pragma once

// Clean-room C++20 chord generation / strumming engine.
// Musical data comes from standard diatonic harmonisation facts; no external
// firmware source is included, linked or copied. RT-safe: no dynamic allocation.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace abdmcx
{
inline constexpr std::size_t kMcxChordMaxNotes = 12;
inline constexpr std::size_t kMcxChordMemorySlots = 16;
inline constexpr int kMcxChordPpq = 96;

enum class McxScaleType : uint8_t
{
    Major = 0, Minor, HarmonicMinor, MelodicMinor,
    MajorPentatonic, MinorPentatonic, Blues,
    Dorian, Mixolydian, Lydian, Count
};

// Persistable identifiers: append new values, never reorder existing ones.
enum class McxChordQuality : uint8_t
{
    Major = 0, Minor, Dim, Flat5, Aug, Sus4, Sus2,
    Maj7, Min7, Dom7, Maj6, Min6, Maj9, Min9, Dom7Sharp9,
    HalfDim7, Dom9, Add9, Add11, Min11, Sus4_7, MinMaj7,
    Maj13, Six9, Dom7b9, Dom7Alt, Maj7Sharp11, Dom13, Dim7, Count
};

enum class McxChordVoicing : uint8_t
{
    Close = 0, Open, Inversion1, Inversion2, Count
};

enum class McxStrumDirection : uint8_t
{
    Down = 0, Up, Alternate, Count
};

struct McxChordNotes
{
    std::array<uint8_t, kMcxChordMaxNotes> notes {};
    uint8_t count { 0 };

    [[nodiscard]] uint8_t at(uint8_t index) const noexcept
    {
        return index < count ? notes[static_cast<std::size_t>(index)] : 0u;
    }
};

struct McxChordDefinition
{
    uint8_t rootMidiNote { 60 };
    McxScaleType scale { McxScaleType::Major };
    uint8_t degree { 1 };                 // 1-based scale degree (1 = tonic)
    McxChordVoicing voicing { McxChordVoicing::Close };
    int8_t inversion { 0 };               // 0..2, extra upper-structure octave lifts
    McxChordQuality quality { McxChordQuality::Major }; // resolved/captured quality
    std::array<char, 17> label {};        // NUL-terminated UTF-8, max 16 chars
};

struct McxStrumConfig
{
    McxStrumDirection direction { McxStrumDirection::Down };
    float spacingMs { 40.0f };            // inter-note delay (SLOW 200 / MED 80 / FAST 40)
    float humanizeMs { 0.0f };            // deterministic +/- jitter per note
    float velocitySpread { 0.0f };        // deterministic +/- velocity fraction
    double bpm { 120.0 };
    uint32_t seed { 0x9E3779B9u };
};

struct McxStrumNote
{
    uint8_t note { 0 };
    uint8_t velocity { 0 };
    int32_t delayMs { 0 };
    int32_t delayTicks { 0 };
};

struct McxStrumSequence
{
    std::array<McxStrumNote, kMcxChordMaxNotes> events {};
    uint8_t count { 0 };
};

struct McxChordSlot
{
    McxChordDefinition definition {};
    McxChordNotes notes {};
    bool valid { false };
};

class McxChordEngine
{
public:
    static McxChordNotes generateChordNotes(uint8_t rootMidiNote, McxScaleType scale,
                                            uint8_t degree, McxChordVoicing voicing,
                                            int8_t inversion) noexcept;
    static McxChordNotes generateChordNotes(uint8_t rootMidiNote, McxChordQuality quality,
                                            McxChordVoicing voicing, int8_t inversion) noexcept;
    static McxChordNotes generateChordNotes(const McxChordDefinition& definition) noexcept;

    [[nodiscard]] static McxChordQuality qualityForDegree(McxScaleType scale, uint8_t degree) noexcept;
    [[nodiscard]] static uint8_t degreeRoot(uint8_t rootMidiNote, McxScaleType scale, uint8_t degree) noexcept;
    [[nodiscard]] static uint8_t scaleLength(McxScaleType scale) noexcept;
    [[nodiscard]] static const std::array<int8_t, 5>& qualityIntervals(McxChordQuality quality) noexcept;

    // Alternate direction and humanisation state are instance-local, never global.
    McxStrumSequence strum(const McxChordNotes& chord, const McxStrumConfig& config,
                           uint8_t baseVelocity) noexcept;
    void resetStrumState() noexcept { alternateUp_ = false; rngState_ = 0x9E3779B9u; }

private:
    static void sortCounted(std::array<uint8_t, kMcxChordMaxNotes>& notes, uint8_t count) noexcept;
    static void raiseLowest(std::array<uint8_t, kMcxChordMaxNotes>& notes, uint8_t count) noexcept;
    [[nodiscard]] float nextRandom() noexcept;

    bool alternateUp_ { false };
    uint32_t rngState_ { 0x9E3779B9u };
};

class McxChordMemory
{
public:
    bool store(uint8_t pad, const McxChordDefinition& definition,
               const McxChordNotes* explicitNotes = nullptr) noexcept;
    // Live capture: infer root/quality from held notes and keep their exact voicing.
    bool capture(uint8_t pad, const uint8_t* notes, std::size_t count) noexcept;
    [[nodiscard]] const McxChordSlot* get(uint8_t pad) const noexcept;
    [[nodiscard]] McxChordSlot* get(uint8_t pad) noexcept;
    void clear(uint8_t pad) noexcept;
    void clearAll() noexcept;
    [[nodiscard]] uint8_t usedCount() const noexcept;

private:
    std::array<McxChordSlot, kMcxChordMemorySlots> slots_ {};
};

// --- DAW state snapshot: fixed-size, JUCE-free, UI-thread only --------------
struct McxDawChordPadState
{
    uint8_t rootNote { 60 };
    uint8_t quality { 0 };
    uint8_t voicing { 0 };
    uint8_t inversion { 0 };
    uint8_t noteCount { 0 };
    bool valid { false };
    std::array<uint8_t, kMcxChordMaxNotes> notes {};
    std::array<char, 17> label {};
};

struct McxDawChordClockState
{
    std::array<McxDawChordPadState, kMcxChordMemorySlots> pads {};
    bool hostSyncEnabled { true };
};

inline void copyMcxDawChordLabel(std::array<char, 17>& dest, const char* src) noexcept
{
    std::size_t i = 0;
    if (src != nullptr)
        for (; i < 16 && src[i] != '\0'; ++i) dest[i] = src[i];
    for (; i < 17; ++i) dest[i] = '\0';
}

[[nodiscard]] inline McxDawChordClockState defaultMcxDawChordClockState() noexcept
{
    McxDawChordClockState state {};
    constexpr std::array<uint8_t, 7> roots { 60, 62, 64, 65, 67, 69, 71 };
    constexpr std::array<uint8_t, 7> qualities { 0, 1, 1, 0, 0, 1, 2 };
    constexpr std::array<const char*, 14> names {
        "C", "Dm", "Em", "F", "G", "Am", "Bdim",
        "C open", "Dm open", "Em open", "F open", "G open", "Am open", "Bdim open"
    };
    for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
    {
        const uint8_t degree = static_cast<uint8_t>(pad % 7u);
        auto& out = state.pads[pad];
        out.rootNote = roots[degree];
        out.quality = qualities[degree];
        out.voicing = static_cast<uint8_t>(pad < 7 ? McxChordVoicing::Close
                                          : (pad < 14 ? McxChordVoicing::Open : McxChordVoicing::Close));
        out.inversion = pad < 14 ? 0 : static_cast<uint8_t>(pad - 13);
        out.valid = true;
        copyMcxDawChordLabel(out.label, pad < 14 ? names[pad] : (pad == 14 ? "C/E" : "G/B"));
        const auto notes = McxChordEngine::generateChordNotes(
            out.rootNote, static_cast<McxChordQuality>(out.quality),
            static_cast<McxChordVoicing>(out.voicing), static_cast<int8_t>(out.inversion));
        out.noteCount = notes.count;
        for (uint8_t i = 0; i < notes.count; ++i) out.notes[i] = notes.notes[i];
    }
    state.hostSyncEnabled = true;
    return state;
}

inline void exportMcxDawChordClockState(const McxChordMemory& memory, bool hostSyncEnabled,
                                        McxDawChordClockState& out) noexcept
{
    out = defaultMcxDawChordClockState();
    out.hostSyncEnabled = hostSyncEnabled;
    for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
    {
        const auto* slot = memory.get(pad);
        auto& dst = out.pads[pad];
        dst.valid = slot != nullptr;
        dst.noteCount = 0;
        if (slot == nullptr)
        {
            dst.label.fill('\0');
            continue;
        }
        dst.rootNote = slot->definition.rootMidiNote;
        dst.quality = static_cast<uint8_t>(slot->definition.quality);
        dst.voicing = static_cast<uint8_t>(slot->definition.voicing);
        dst.inversion = static_cast<uint8_t>(std::clamp<int>(slot->definition.inversion, 0, 2));
        dst.noteCount = slot->notes.count;
        for (uint8_t i = 0; i < slot->notes.count; ++i) dst.notes[i] = slot->notes.notes[i];
        dst.label = slot->definition.label;
    }
}

inline void importMcxDawChordClockState(McxChordMemory& memory,
                                        const McxDawChordClockState& state,
                                        bool& hostSyncEnabledOut) noexcept
{
    memory.clearAll();
    for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
    {
        const auto& src = state.pads[pad];
        if (!src.valid) continue;
        McxChordDefinition def {};
        def.rootMidiNote = static_cast<uint8_t>(std::clamp<int>(src.rootNote, 0, 127));
        def.quality = static_cast<McxChordQuality>(std::clamp<int>(
            src.quality, 0, static_cast<int>(McxChordQuality::Count) - 1));
        def.voicing = static_cast<McxChordVoicing>(std::clamp<int>(
            src.voicing, 0, static_cast<int>(McxChordVoicing::Count) - 1));
        def.inversion = static_cast<int8_t>(std::clamp<int>(src.inversion, 0, 2));
        def.scale = McxScaleType::Major;
        def.degree = 1;
        def.label = src.label;

        McxChordNotes notes {};
        notes.count = static_cast<uint8_t>(std::clamp<int>(src.noteCount, 0, kMcxChordMaxNotes));
        for (uint8_t i = 0; i < notes.count; ++i)
            notes.notes[i] = static_cast<uint8_t>(std::clamp<int>(src.notes[i], 0, 127));
        if (notes.count == 0)
            notes = McxChordEngine::generateChordNotes(def.rootMidiNote, def.quality, def.voicing, def.inversion);
        (void)memory.store(pad, def, &notes);
    }
    hostSyncEnabledOut = state.hostSyncEnabled;
}
} // namespace abdmcx
