#include "Sequencer/McxChordEngine.h"

#include <algorithm>
#include <array>
#include <cstdio>

using namespace abdmcx;

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool condition, const char* message)
{
    if (condition) { ++gPassed; std::printf("  [PASS] %s\n", message); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", message); }
}

bool sameNotes(const McxChordNotes& left, const McxChordNotes& right)
{
    if (left.count != right.count) return false;
    for (uint8_t i = 0; i < left.count; ++i)
        if (left.notes[i] != right.notes[i]) return false;
    return true;
}

bool sameLabel(const std::array<char, 17>& left, const std::array<char, 17>& right)
{
    for (std::size_t i = 0; i < left.size(); ++i)
        if (left[i] != right[i]) return false;
    return true;
}
} // namespace

int main()
{
    std::printf("McxDawStateTests\n");

    // T1: missing chunk state -> 16 diatonic C-major pads + host sync enabled.
    {
        const auto defaults = defaultMcxDawChordClockState();
        bool ok = defaults.hostSyncEnabled && defaults.pads.size() == kMcxChordMemorySlots;
        constexpr std::array<uint8_t, 7> roots { 60, 62, 64, 65, 67, 69, 71 };
        constexpr std::array<uint8_t, 7> qualities { 0, 1, 1, 0, 0, 1, 2 };
        for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
        {
            const auto& p = defaults.pads[pad];
            const auto degree = static_cast<std::size_t>(pad % 7u);
            ok = ok && p.valid && p.noteCount >= 3 && p.rootNote == roots[degree]
              && p.quality == qualities[degree] && p.label[0] != '\0';
        }
        McxChordMemory memory;
        bool hostSync = false;
        importMcxDawChordClockState(memory, defaults, hostSync);
        ok = ok && hostSync && memory.usedCount() == kMcxChordMemorySlots;
        check(ok, "T1: defaults restore 16 C-major pads and host sync on");
    }

    // T2: export -> import preserves definitions, labels and exact note voicings.
    {
        McxChordMemory source;
        constexpr std::array<const char*, 4> labels { "Cmaj7", "Dm", "G/B", "F#alt" };
        for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
        {
            McxChordDefinition def {};
            def.rootMidiNote = static_cast<uint8_t>(60 + (pad % 7));
            def.quality = static_cast<McxChordQuality>((pad + 1) % 5);
            def.voicing = static_cast<McxChordVoicing>(pad % static_cast<uint8_t>(McxChordVoicing::Count));
            def.inversion = static_cast<int8_t>(pad % 3);
            copyMcxDawChordLabel(def.label, labels[pad % labels.size()]);
            auto notes = McxChordEngine::generateChordNotes(
                def.rootMidiNote, def.quality, def.voicing, def.inversion);
            if (pad % 4 == 3 && notes.count > 1)
                notes.notes[notes.count - 1u] = static_cast<uint8_t>(
                    std::min<int>(127, notes.notes[notes.count - 1u] + 12));
            (void)source.store(pad, def, &notes);
        }

        McxDawChordClockState exported {};
        exportMcxDawChordClockState(source, false, exported);
        McxChordMemory restored;
        bool hostSync = true;
        importMcxDawChordClockState(restored, exported, hostSync);

        bool ok = !hostSync && restored.usedCount() == kMcxChordMemorySlots;
        for (uint8_t pad = 0; pad < kMcxChordMemorySlots && ok; ++pad)
        {
            const auto* before = source.get(pad);
            const auto* after = restored.get(pad);
            if (before == nullptr || after == nullptr) { ok = false; break; }
            ok = before->definition.rootMidiNote == after->definition.rootMidiNote
              && before->definition.quality == after->definition.quality
              && before->definition.voicing == after->definition.voicing
              && before->definition.inversion == after->definition.inversion
              && sameLabel(before->definition.label, after->definition.label)
              && sameNotes(before->notes, after->notes);
        }
        check(ok, "T2: export/import round-trips 16 pads and exact notes");
    }

    // T3: clamps hostile values instead of trusting DAW chunk contents.
    {
        McxDawChordClockState state {};
        state.hostSyncEnabled = false;
        auto& pad = state.pads[0];
        pad.valid = true;
        pad.rootNote = 200;
        pad.quality = 250;
        pad.voicing = 250;
        pad.inversion = 250;
        pad.noteCount = 3;
        pad.notes[0] = 200;
        pad.notes[1] = 64;
        pad.notes[2] = 67;
        copyMcxDawChordLabel(pad.label, "0123456789abcdefEXTRA");
        McxChordMemory memory;
        bool hostSync = true;
        importMcxDawChordClockState(memory, state, hostSync);
        const auto* restored = memory.get(0);
        const bool ok = !hostSync && restored != nullptr
            && restored->definition.rootMidiNote == 127
            && static_cast<uint8_t>(restored->definition.quality)
               == static_cast<uint8_t>(McxChordQuality::Count) - 1
            && restored->definition.inversion == 2
            && restored->notes.notes[0] == 127
            && restored->definition.label[16] == '\0';
        check(ok, "T3: out-of-range chunk values are clamped safely");
    }

    std::printf("Mcx Daw State Tests: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed > 0 ? 1 : 0;
}
