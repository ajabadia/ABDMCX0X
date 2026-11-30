#pragma once

// Thin compatibility shim for ABDMCX0X delegating canonical chord synthesis,
// strumming, and memory slots to abd::synth::ChordEngine (ABDShared::SynthCore).

#include "SynthCore/ChordEngine.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace abdmcx
{
inline constexpr std::size_t kMcxChordMaxNotes = abd::synth::kChordMaxNotes;
inline constexpr std::size_t kMcxChordMemorySlots = abd::synth::kChordMemorySlots;
inline constexpr int kMcxChordPpq = abd::synth::kChordPpq;

using McxScaleType = abd::synth::ScaleType;
using McxChordQuality = abd::synth::ChordQuality;
using McxChordVoicing = abd::synth::ChordVoicing;
using McxStrumDirection = abd::synth::StrumDirection;
using McxChordNotes = abd::synth::ChordNotes;
using McxChordDefinition = abd::synth::ChordDefinition;
using McxStrumConfig = abd::synth::StrumConfig;
using McxStrumNote = abd::synth::StrumNote;
using McxStrumSequence = abd::synth::StrumSequence;
using McxChordSlot = abd::synth::ChordSlot;
using McxChordEngine = abd::synth::ChordEngine;
using McxChordMemory = abd::synth::ChordMemory;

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
