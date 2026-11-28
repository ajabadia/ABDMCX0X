#include "../Source/Core/McxBankManagerBridge.h"
#include "../Source/Core/McxCommandQueue.h"
#include "../Source/Core/McxParamRouter.h"
#include "../Source/Core/McxPadLayerSelector.h"
#include "../Source/DSP/Core/McxEngine.h"
#include "../Source/Hardware/McxHardwareBridge.h"
#include "../Source/MIDI/McxMidiModDecimator.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool condition, const char* label)
{
    if (condition)
    {
        ++gPassed;
        std::printf("  [PASS] %s\n", label);
    }
    else
    {
        ++gFailed;
        std::printf("  [FAIL] %s\n", label);
    }
}

float renderRmsL(abdmcx::McxEngine& eng, int samples)
{
    std::vector<float> l(static_cast<std::size_t>(samples), 0.0f);
    std::vector<float> r(static_cast<std::size_t>(samples), 0.0f);
    eng.processAudio(l.data(), r.data(), samples);
    double sum = 0.0;
    for (float x : l)
        sum += static_cast<double>(x) * static_cast<double>(x);
    return static_cast<float>(std::sqrt(sum / static_cast<double>(samples)));
}
} // namespace

int main()
{
    using namespace abdmcx;
    std::printf("=== ABDMCX0X Phase 6 Core Infrastructure & Root Fixes Tests ===\n");

    // 1. Real NoteOn/NoteOff MIDI Out with portIndex & dual MIDI peaks
    {
        auto engPtr = std::make_unique<McxEngine>(); auto& engine = *engPtr;
        engine.prepare(44100.0);
        McxHardwareBridge bridge(engine);

        auto& p1 = engine.part(1);
        p1.routeMode = McxPartRouteMode::ExternalMidi;
        p1.midiChannel = 3;
        p1.midiPortIndex = 2;

        engine.triggerPartNoteOn(1, 64, 0.8f, 12);
        engine.releasePartNoteOff(1, 64, 48);

        check(engine.getActiveVoiceCount() == 0, "ExternalMidi part allocates 0 internal DSP voices");
        check(engine.getPartMidiPeaks()[1] > 0.75f, "External NoteOn updates partMidiPeaks telemetry");

        McxMidiOutMessage mOn {}, mOff {};
        const bool ok1 = bridge.getOutboundQueue().pop(mOn);
        const bool ok2 = bridge.getOutboundQueue().pop(mOff);
        check(ok1 && ok2 &&
                  mOn.portIndex == 2 && mOn.bytes[0] == 0x92 && mOn.bytes[1] == 64 && mOn.sampleOffset == 12 &&
                  mOff.portIndex == 2 && mOff.bytes[0] == 0x82 && mOff.bytes[1] == 64 && mOff.sampleOffset == 48,
              "triggerPartNoteOn/Off emits real 0x90/0x80 with portIndex and sampleOffset");

        std::vector<float> l(512, 0.0f), r(512, 0.0f);
        for (int b = 0; b < 120; ++b)
            engine.processAudio(l.data(), r.data(), 512);
        check(engine.getPartMidiPeaks()[1] == 0.0f, "partMidiPeaks decays cleanly to 0.0 in silence");
    }

    // 2. McxCommandQueue preserves exact partIdx without 4-bit MIDI channel collision
    {
        auto engPtr = std::make_unique<McxEngine>(); auto& engine = *engPtr;
        engine.prepare(44100.0);
        McxHardwareBridge bridge(engine);
        McxCommandQueue<1024> cmdQueue;

        engine.part(0).routeMode = McxPartRouteMode::Internal;
        engine.part(0).midiChannel = 1;
        engine.part(1).routeMode = McxPartRouteMode::ExternalMidi;
        engine.part(1).midiChannel = 1; // Shares channel 1 with Part 0!

        cmdQueue.push({ McxUiCommand::Type::PartNoteOn, 1, 60, 0, -1, 0.9f });
        drainCommandQueue(cmdQueue, engine);

        check(engine.getActiveVoiceCount() == 0 && bridge.getOutboundQueue().size() == 1,
              "McxCommandQueue routes Part 1 (CH1 External) without triggering Part 0 (CH1 Internal)");
    }

    // 3. Anti-hanging-note latch map across live transpose/scale changes
    {
        auto engPtr = std::make_unique<McxEngine>(); auto& engine = *engPtr;
        engine.prepare(44100.0);
        McxHardwareBridge bridge(engine);

        engine.part(0).routeMode = McxPartRouteMode::BothAB;
        engine.part(0).followGlobalTranspose = true;
        engine.setGlobalTranspose(0);

        engine.triggerPartNoteOn(0, 60, 0.85f);
        engine.setGlobalTranspose(7); // Transpose +7 semitones while key 60 is still held!
        engine.releasePartNoteOff(0, 60);

        McxMidiOutMessage mOn {}, mOff {};
        bridge.getOutboundQueue().pop(mOn);
        bridge.getOutboundQueue().pop(mOff);

        std::vector<float> l(256, 0.0f), r(256, 0.0f);
        for (int b = 0; b < 60; ++b)
            engine.processAudio(l.data(), r.data(), 256);

        check(mOn.bytes[1] == 60 && mOff.bytes[1] == 60 && engine.getActiveVoiceCount() == 0,
              "latchedNoteMap releases exact NoteOn pitch internally and externally after live transpose");
    }

    // 4. GrooveArpeggiator on ExternalMidi part emits MIDI Out without internal voices
    {
        auto engPtr = std::make_unique<McxEngine>(); auto& engine = *engPtr;
        engine.prepare(44100.0);
        McxHardwareBridge bridge(engine);

        auto& p2 = engine.part(2);
        p2.routeMode = McxPartRouteMode::ExternalMidi;
        p2.midiChannel = 4;
        p2.arp.setEnabled(true);
        p2.arp.setMotif(abd::synth::GrooveArpMotif::Up);

        engine.triggerPartNoteOn(2, 60, 0.9f);
        std::vector<float> l(128, 0.0f), r(128, 0.0f);
        engine.processAudio(l.data(), r.data(), 128);

        McxMidiOutMessage arpMsg {};
        const bool gotArp = bridge.getOutboundQueue().pop(arpMsg);
        check(engine.getActiveVoiceCount() == 0 && gotArp && arpMsg.bytes[0] == 0x93 && arpMsg.bytes[1] == 60,
              "GrooveArpeggiator routes NoteOn to ExternalMidi queue without waking internal voices");
    }

    // Sections 5-8 live in McxPhase6CoreInfraTestsSections.inc; splicing them here keeps a
    // single translation unit (same binary and CTest name). See DOCS/AUDITORIA_LIMITES_LINEAS.md.
#include "McxPhase6CoreInfraTestsSections.inc"

    std::printf("\n=== Results: %d passed, %d failed ===\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
