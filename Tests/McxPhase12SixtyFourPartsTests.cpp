#include "../Source/Core/McxBankManagerBridge.h"
#include "../Source/DSP/Core/McxEngine.h"
#include "../Source/Hardware/McxHardwareBridge.h"
#include "../Source/Sequencer/McxPatternSequencer.h"
#include "../Source/Sequencer/McxSongAndScenes.h"
#include "../Source/Sequencer/McxSongJsonCodec.h"
#include "McxPhase12SixtyFourPartsTestsSections.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace
{

using abdmcx::test_phase12::pumpAudio;

void testT1_SixtyFourPartDefaultInitAndZeroIdleAudio()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(44100.0);

    for (int i = 0; i < 16; ++i) assert(e->part(i).enabled);
    assert(e->part(9).isDrumKit && e->part(9).midiChannel == 10);
    for (int i = 16; i < abdmcx::McxEngine::kNumParts; ++i)
    {
        assert(!e->part(i).enabled);
        assert(!e->part(i).isDrumKit);
        assert(e->part(i).midiInPortIndex == -1);
    }

    const auto& layout = e->bankLayout();
    assert(layout.bankCount == 2 && layout.activeBank == 0);
    assert(layout.pinnedMask == 0x000000000000FFFFull);
    assert(layout.usedPartsMask() == 0x000000000000FFFFull);

    std::vector<float> l(1024, 0.0f), r(1024, 0.0f);
    e->processAudio(l.data(), r.data(), 1024);
    for (float s : l) assert(s == 0.0f);
    assert(e->getActiveVoiceCount() == 0);
    std::cout << "[T1] 64-part default init (A+B enabled, 16..63 clean disabled, 0 idle CPU) verified.\n";
}

void testT2_MultiPortInboundIsolationAndSharedPortChannelOut()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    abdmcx::McxMidiOutQueue<1024> outQ;
    e->setOutboundMidiQueue(&outQ);
    e->prepare(44100.0);

    // Kick (part 17) + Snare (part 18) sharing hardware port 3 & CH 10
    e->setPartEnabled(17, true);
    e->setPartEnabled(18, true);
    for (int pIdx : { 17, 18 })
    {
        auto& pt = e->part(pIdx);
        pt.routeMode = abdmcx::McxPartRouteMode::ExternalMidi;
        pt.midiPortIndex = 3;
        pt.midiChannel = 10;
    }
    e->triggerPartNoteOn(17, 36, 0.90f, 0);
    e->triggerPartNoteOn(18, 38, 0.85f, 4);
    assert(e->getActiveVoiceCount() == 0 && outQ.size() == 2);

    abdmcx::McxMidiOutMessage m1 {}, m2 {};
    assert(outQ.pop(m1) && outQ.pop(m2));
    assert(m1.portIndex == 3 && m1.bytes[0] == 0x99 && m1.bytes[1] == 36);
    assert(m2.portIndex == 3 && m2.bytes[0] == 0x99 && m2.bytes[1] == 38);

    // Inbound port isolation: CH 1 on port 0 hits only part 0; CH 1 on port 2 hits only part 16
    e->setPartEnabled(16, true);
    e->part(16).routeMode = abdmcx::McxPartRouteMode::Internal;
    e->part(16).midiChannel = 1;
    e->part(16).midiInPortIndex = 2;

    e->routeMidiPortChannelNoteOn(0, 1, 60, 0.8f, 0);
    auto& pool = e->engineRegistry().romplerPool();
    assert(pool.getOwnerActiveVoiceCount(0) == 1 && pool.getOwnerActiveVoiceCount(16) == 0);

    e->routeMidiPortChannelNoteOn(2, 1, 64, 0.8f, 0);
    assert(pool.getOwnerActiveVoiceCount(0) == 1 && pool.getOwnerActiveVoiceCount(16) == 1);

    e->routeMidiPortChannelCc(0, 1, 64, 127);
    e->routeMidiPortChannelNoteOff(0, 1, 60, 0);
    assert(pool.hasHeldMelodicVoice(0) == false && pool.getOwnerActiveVoiceCount(0) == 1);
    assert(pool.getOwnerActiveVoiceCount(16) == 1);
    e->routeMidiPortChannelNoteOff(2, 1, 64, 0);
    e->routeMidiPortChannelCc(0, 1, 64, 0);
    std::cout << "[T2] Multi-port inbound isolation & shared hardware (port, ch) split verified.\n";
}

void testT3_DisablePartChokesVoicesAndClearsSolo()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(44100.0);
    e->setPartEnabled(20, true);
    e->part(20).solo = true;
    e->triggerPartNoteOn(20, 60, 0.9f);
    assert(e->engineRegistry().romplerPool().getOwnerActiveVoiceCount(20) == 1);
    assert(e->isAnyPartSoloed() && !e->isPartAudible(0));

    e->setPartEnabled(20, false);
    pumpAudio(*e, 1024);
    assert(!e->part(20).enabled && !e->part(20).solo);
    assert(!e->isAnyPartSoloed() && e->isPartAudible(0));
    assert(e->getActiveVoiceCount() == 0);
    std::cout << "[T3] setPartEnabled(false) chokes voices, clears solo & frees audio cleanly.\n";
}

} // namespace

int main()
{
    std::cout << "=== ABDMCX0X Phase 13A: 64-Part Core, Multi-Port & 64-Bit Scene Tests ===\n";
    testT1_SixtyFourPartDefaultInitAndZeroIdleAudio();
    testT2_MultiPortInboundIsolationAndSharedPortChannelOut();
    testT3_DisablePartChokesVoicesAndClearsSolo();
    abdmcx::test_phase12::runSixtyFourPartSections();
    std::cout << "=== All Phase 13A Tests PASSED (7/7) ===\n";
    return 0;
}
