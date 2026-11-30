#include "Sequencer/McxChordEngine.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>

using namespace abdmcx;

namespace
{
int gPassed = 0;
int gFailed = 0;
std::size_t gAllocations = 0;
bool gTrackAllocations = false;

void check(bool condition, const char* message)
{
    if (condition) { ++gPassed; std::printf("  [PASS] %s\n", message); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", message); }
}

bool equals(const McxChordNotes& notes, std::initializer_list<uint8_t> expected)
{
    if (notes.count != expected.size()) return false;
    std::size_t i = 0;
    for (uint8_t value : expected)
        if (notes.notes[i++] != value) return false;
    return true;
}

bool same(const McxChordNotes& left, const McxChordNotes& right)
{
    if (left.count != right.count) return false;
    for (uint8_t i = 0; i < left.count; ++i)
        if (left.notes[i] != right.notes[i]) return false;
    return true;
}
} // namespace

// Allocation counter proves the note-generation/strum/memory path stays RT-safe.
void* operator new(std::size_t size)
{
    if (gTrackAllocations) ++gAllocations;
    if (void* ptr = std::malloc(size == 0 ? 1 : size)) return ptr;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

int main()
{
    std::printf("=== ABDMCX0X Chord Engine & Strumming Tests ===\n");
    using Scale = McxScaleType;
    using Quality = McxChordQuality;
    using Voicing = McxChordVoicing;

    // T1: canonical scale cardinalities.
    {
        const std::array<uint8_t, 10> lengths { 7, 7, 7, 7, 5, 5, 6, 7, 7, 7 };
        bool ok = true;
        for (uint8_t i = 0; i < 10; ++i)
            ok = ok && McxChordEngine::scaleLength(static_cast<Scale>(i)) == lengths[i];
        ok = ok && McxChordEngine::scaleLength(Scale::Count) == 0;
        check(ok, "T1: ten canonical scales with correct degree counts");
    }

    // T2: diatonic degree roots, including octave wrap and pentatonic/blues steps.
    {
        bool ok = McxChordEngine::degreeRoot(60, Scale::Major, 1) == 60
            && McxChordEngine::degreeRoot(60, Scale::Major, 2) == 62
            && McxChordEngine::degreeRoot(60, Scale::Major, 8) == 72
            && McxChordEngine::degreeRoot(60, Scale::MinorPentatonic, 6) == 72
            && McxChordEngine::degreeRoot(60, Scale::Blues, 4) == 66;
        check(ok, "T2: degree-to-root mapping wraps into the next octave");
    }

    // T3: diatonic harmonisation qualities from the standard degree tables.
    {
        const std::array<Quality, 7> major { Quality::Major, Quality::Minor, Quality::Minor,
            Quality::Major, Quality::Major, Quality::Minor, Quality::Dim };
        bool ok = true;
        for (uint8_t degree = 1; degree <= 7; ++degree)
            ok = ok && McxChordEngine::qualityForDegree(Scale::Major, degree) == major[degree - 1];
        ok = ok && McxChordEngine::qualityForDegree(Scale::HarmonicMinor, 3) == Quality::Aug
            && McxChordEngine::qualityForDegree(Scale::Lydian, 4) == Quality::Dim
            && McxChordEngine::qualityForDegree(Scale::Mixolydian, 7) == Quality::Major;
        check(ok, "T3: diatonic qualities for major/minor/modal scales");
    }

    // T4: triads in close position.
    {
        const auto major = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        const auto minor = McxChordEngine::generateChordNotes(60, Scale::Minor, 1, Voicing::Close, 0);
        check(equals(major, { 60, 64, 67 }) && equals(minor, { 60, 63, 67 }),
              "T4: C major and C minor close triads");
    }

    // T5: explicit seventh quality with five chord tones available.
    {
        const auto dom7 = McxChordEngine::generateChordNotes(55, Quality::Dom7, Voicing::Close, 0);
        const auto maj9 = McxChordEngine::generateChordNotes(60, Quality::Maj9, Voicing::Close, 0);
        check(equals(dom7, { 55, 59, 62, 65 }) && maj9.count == 5 && maj9.at(4) == 74,
              "T5: G7 and Cmaj9 explicit qualities");
    }

    // T6: open voicing keeps the 1-5-3 play order for strumming.
    {
        const auto open = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Open, 0);
        check(equals(open, { 60, 67, 76 }), "T6: open voicing raises the third an octave");
    }

    // T7: upper-structure inversions and the explicit inversion parameter.
    {
        const auto inv1 = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Inversion1, 0);
        const auto inv2 = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Inversion2, 0);
        const auto param = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 1);
        check(equals(inv1, { 64, 67, 72 }) && equals(inv2, { 67, 72, 76 }) && same(param, inv1),
              "T7: first/second inversion and explicit inversion lift the lowest tones");
    }

    // T8: high registered roots clamp to MIDI 127 without duplicates.
    {
        const auto notes = McxChordEngine::generateChordNotes(120, Scale::Major, 1, Voicing::Close, 2);
        bool ok = notes.count == 3;
        for (uint8_t i = 0; i < notes.count; ++i)
        {
            ok = ok && notes.notes[i] <= 127;
            if (i > 0) ok = ok && notes.notes[i] > notes.notes[i - 1];
        }
        check(ok, "T8: out-of-range notes clamp and stay unique/ascending");
    }

    // T9: downward strum timing and the first-note accent.
    {
        McxChordEngine engine;
        const auto chord = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.spacingMs = 40.0f;
        const auto strum = engine.strum(chord, config, 100);
        bool ok = strum.count == 3 && strum.events[0].note == 60 && strum.events[2].note == 67
            && strum.events[0].delayMs == 0 && strum.events[1].delayMs == 40
            && strum.events[2].delayMs == 80
            && strum.events[0].velocity > strum.events[1].velocity;
        check(ok, "T9: down strum delays notes in ascending order");
    }

    // T10: upward strum reverses the note order but not the relative delays.
    {
        McxChordEngine engine;
        const auto chord = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.direction = McxStrumDirection::Up;
        const auto strum = engine.strum(chord, config, 100);
        check(strum.events[0].note == 67 && strum.events[2].note == 60 && strum.events[1].delayMs == 40,
              "T10: up strum walks the chord from top to bottom");
    }

    // T11: Alternate flips direction on each triggered strum.
    {
        McxChordEngine engine;
        const auto chord = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.direction = McxStrumDirection::Alternate;
        const auto first = engine.strum(chord, config, 90);
        const auto second = engine.strum(chord, config, 90);
        const auto third = engine.strum(chord, config, 90);
        check(first.events[0].note == 60 && second.events[0].note == 67 && third.events[0].note == 60,
              "T11: alternate direction toggles down/up/down");
    }

    // T12: ms-to-tick conversion at the current tempo (PPQ 96).
    {
        McxChordEngine engine;
        const auto chord = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.spacingMs = 500.0f;
        config.bpm = 120.0;
        const auto strum = engine.strum(chord, config, 100);
        check(strum.events[1].delayTicks == 96, "T12: 500 ms at 120 BPM equals 96 PPQ ticks");
    }

    // T13: humanisation is deterministic per seed and stays inside its bounds.
    {
        McxChordEngine engine;
        const auto chord = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.humanizeMs = 6.0f;
        config.velocitySpread = 0.2f;
        config.seed = 12345u;
        const auto first = engine.strum(chord, config, 100);
        const auto second = engine.strum(chord, config, 100);
        bool ok = true;
        for (uint8_t i = 0; i < first.count; ++i)
        {
            ok = ok && first.events[i].delayMs == second.events[i].delayMs
                && first.events[i].velocity == second.events[i].velocity
                && first.events[i].delayMs >= 0
                && first.events[i].velocity >= 1 && first.events[i].velocity <= 127;
        }
        check(ok, "T13: seeded humanisation is repeatable and velocities stay in 1..127");
    }

    // T14: sixteen pads, bounds checks and clearing.
    {
        McxChordMemory memory;
        McxChordDefinition definition;
        definition.rootMidiNote = 60;
        bool ok = true;
        for (uint8_t pad = 0; pad < kMcxChordMemorySlots; ++pad) ok = ok && memory.store(pad, definition);
        ok = ok && memory.store(16, definition) == false && memory.usedCount() == 16
            && memory.get(15) != nullptr && memory.get(16) == nullptr;
        memory.clear(15);
        ok = ok && memory.get(15) == nullptr && memory.usedCount() == 15;
        memory.clearAll();
        ok = ok && memory.usedCount() == 0;
        check(ok, "T14: chord memory holds 16 pads, rejects overflow and clears");
    }

    // T15: live capture infers quality and preserves the played voicing.
    {
        McxChordMemory memory;
        const std::array<uint8_t, 4> held { 60, 64, 67, 71 };
        const bool captured = memory.capture(2, held.data(), held.size());
        const auto* slot = memory.get(2);
        bool ok = captured && slot != nullptr && slot->definition.rootMidiNote == 60
            && slot->definition.quality == Quality::Maj7 && slot->notes.count == 4
            && slot->notes.at(3) == 71;
        const std::array<uint8_t, 3> triad { 60, 64, 67 };
        ok = ok && memory.capture(3, triad.data(), triad.size())
            && memory.get(3)->definition.quality == Quality::Major;
        check(ok, "T15: live capture recognises maj7/major and keeps exact notes");
    }

    // T16: no dynamic allocations anywhere in the note-processing path.
    {
        McxChordEngine engine;
        McxChordMemory memory;
        McxChordDefinition definition;
        gAllocations = 0;
        gTrackAllocations = true;
        const auto notes = McxChordEngine::generateChordNotes(60, Scale::Major, 1, Voicing::Close, 0);
        McxStrumConfig config;
        config.humanizeMs = 3.0f;
        const auto strum = engine.strum(notes, config, 100);
        memory.store(0, definition);
        memory.capture(1, notes.notes.data(), notes.count);
        gTrackAllocations = false;
        check(gAllocations == 0 && notes.count == 3 && strum.count == 3,
              "T16: generation, strumming and memory use zero dynamic allocations");
    }

    std::printf("Chord Engine Tests: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed > 0 ? 1 : 0;
}
