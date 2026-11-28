#pragma once

/* ABDMCX0X -- Sections testT4..testT7 of McxPhase12SixtyFourPartsTests, as inline functions.
   Split 2026-11-28 so both files stay under 300 lines; included only by that .cpp and called
   from its main(). CMake/CTest unchanged. See DOCS/AUDITORIA_LIMITES_LINEAS.md */

#include "../Source/Core/McxBankManagerBridge.h"
#include "../Source/DSP/Core/McxEngine.h"
#include "../Source/Hardware/McxHardwareBridge.h"
#include "../Source/Sequencer/McxPatternSequencer.h"
#include "../Source/Sequencer/McxSongAndScenes.h"
#include "../Source/Sequencer/McxSongJsonCodec.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace abdmcx::test_phase12
{

inline void pumpAudio(abdmcx::McxEngine& e, int totalSamples)
{
    std::vector<float> l(256, 0.0f), r(256, 0.0f);
    for (int pos = 0; pos < totalSamples; pos += 256)
        e.processAudio(l.data(), r.data(), std::min(256, totalSamples - pos));
}

inline void testT4_SixtyFourBitSceneMasksAndJsonRoundtrip()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(44100.0);
    e->setPartEnabled(31, true);
    e->setPartEnabled(47, true);
    e->setPartEnabled(63, true);

    const std::uint64_t expectedMask =
        (1ull << 0) | (1ull << 15) | (1ull << 16) | (1ull << 31) | (1ull << 47) | (1ull << 63);
    e->songAndScenes().setScene(2, expectedMask, -4, "HighBankMask");
    e->triggerScene(2, true);

    assert(e->part(0).mute && !e->part(1).mute && e->part(15).mute && e->part(16).mute);
    assert(e->part(31).mute && e->part(47).mute && !e->part(62).mute && e->part(63).mute);
    assert(e->getTransposer().getTransposeSemitones() == -4);

    e->captureCurrentToScene(5);
    assert(e->songAndScenes().scene(5).muteMask == expectedMask);

    const std::string json = abdmcx::serializeSongAndScenesJson(e->songAndScenes());
    abdmcx::McxSongAndScenes restored;
    assert(abdmcx::deserializeSongAndScenesJson(restored, json));
    assert(restored.scene(2).muteMask == expectedMask);
    assert(restored.scene(5).muteMask == expectedMask);

    // Legacy v1 song JSON fallback (16-bit muteMask only)
    const std::string v1Song = R"({"formatId":"abd_mcx_song_scenes_v1","songMode":false,"songLoop":true,"scenes":[{"index":1,"name":"Legacy","muteMask":4101,"transpose":2}],"blocks":[]})";
    abdmcx::McxSongAndScenes fromV1;
    assert(abdmcx::deserializeSongAndScenesJson(fromV1, v1Song));
    assert(fromV1.scene(1).muteMask == 4101ull && fromV1.scene(1).transposeSemitones == 2);
    std::cout << "[T4] 64-bit scene mute masks, JSON codec & v1 backward compatibility verified.\n";
}

inline void testT5_SixtyFourPartSequencerAndGroove()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(44100.0);
    e->setMasterTempoBpm(120.0f);
    e->setPartEnabled(55, true);
    e->part(55).reverbSend = 0.0f;
    e->part(55).chorusSend = 0.0f;
    e->part(55).partials[0].cutoffHz = 12000.0f;

    e->sequencer().setPartSwing50to75(55, 0.75f);
    assert(e->sequencer().groove().getEffectiveGroove(55).amount > 0.9f);

    abdmcx::McxPatternSequencer::PartPattern p0 {}, p55 {};
    p0.eventCount = 1;
    p0.events[0] = { 0, 24, 48, 100, false, true };
    p55.eventCount = 2;
    p55.events[0] = { 0, 24, 60, 110, false, true };
    p55.events[1] = { 24, 24, 67, 100, false, true };
    e->sequencer().replacePartPattern(0, p0);
    e->sequencer().replacePartPattern(55, p55);

    e->setSequencerPlaying(true, true);
    pumpAudio(*e, 12000);
    assert(e->getPartPeaks()[0] > 0.001f && e->getPartPeaks()[55] > 0.001f);

    e->setSequencerPlaying(false, true);
    pumpAudio(*e, 1024);
    assert(e->getActiveVoiceCount() == 0);
    std::cout << "[T5] 64-part Sequencer + GrooveShuffleEngine (part 0 & part 55) verified.\n";
}

inline void testT6_BankManagerV2PersistenceAndV1Fallback()
{
    auto src = std::make_unique<abdmcx::McxEngine>();
    src->prepare(44100.0);
    abdmcx::McxHardwareBridge brSrc(*src);

    auto& layout = src->bankLayout();
    layout.bankCount = 3;
    layout.activeBank = 2;
    layout.slots[2][0] = 20;
    layout.setPinned(0, false);
    layout.setPinned(20, true);

    src->setPartEnabled(20, true);
    src->part(20).routeMode = abdmcx::McxPartRouteMode::BothAB;
    src->part(20).midiPortIndex = 4;
    src->part(20).midiInPortIndex = 2;
    src->part(20).midiChannel = 7;
    src->part(20).setMidiOutDeviceName("Roland JV-1080");
    src->part(20).setMidiInDeviceName("Keystep Pro");
    src->setPartPresetName(20, "RackLead 20");

    const std::string v2Json = abdmcx::McxBankManagerBridge::serializeToJson(*src, brSrc, "V2Multi");
    assert(v2Json.find("abd_mcx0x_preset_v2") != std::string::npos);

    auto dst = std::make_unique<abdmcx::McxEngine>();
    dst->prepare(44100.0);
    abdmcx::McxHardwareBridge brDst(*dst);
    assert(abdmcx::McxBankManagerBridge::deserializeFromJson(*dst, brDst, v2Json));

    assert(dst->bankLayout().bankCount == 3 && dst->bankLayout().activeBank == 2);
    assert(dst->bankLayout().slots[2][0] == 20);
    assert(!dst->bankLayout().isPinned(0) && dst->bankLayout().isPinned(20));
    assert(dst->part(20).enabled && dst->part(20).midiPortIndex == 4 && dst->part(20).midiInPortIndex == 2);
    assert(dst->part(20).midiChannel == 7 && std::strcmp(dst->part(20).midiOutDeviceName, "Roland JV-1080") == 0);
    assert(std::strcmp(dst->part(20).midiInDeviceName, "Keystep Pro") == 0);
    assert(std::strcmp(dst->getPartDisplayPresetName(20), "RackLead 20") == 0);
    assert(!dst->part(21).enabled);

    // Legacy v1 preset JSON fallback
    const std::string v1Json = R"({"schema":"abd_mcx0x_preset_v1","name":"OldV1","parts":[{"index":0,"presetName":"LegacyZero","midiChannel":3,"midiPortIndex":2,"level":0.66}]})";
    auto dstV1 = std::make_unique<abdmcx::McxEngine>();
    dstV1->prepare(44100.0);
    abdmcx::McxHardwareBridge brV1(*dstV1);
    assert(abdmcx::McxBankManagerBridge::deserializeFromJson(*dstV1, brV1, v1Json));
    assert(dstV1->part(0).enabled && dstV1->part(15).enabled && !dstV1->part(16).enabled);
    assert(dstV1->part(0).midiChannel == 3 && dstV1->part(0).midiPortIndex == 2);
    assert(dstV1->bankLayout().bankCount == 2 && dstV1->bankLayout().pinnedMask == 0x000000000000FFFFull);
    assert(dstV1->bankLayout().bankMuteMask == 0 && dstV1->bankLayout().bankSoloMask == 0);
    assert(dstV1->bankLayout().bankName(0).empty() && dstV1->bankLayout().bankName(1).empty());
    std::cout << "[T6] BankManager v2 persistence (3 banks, pins, devices) & v1 fallback verified.\n";
}

inline void testT7_TwoLevelGroupMuteSoloAndBankNamesPersistence()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(44100.0);
    abdmcx::McxHardwareBridge br(*e);

    auto& layout = e->bankLayout();
    layout.bankCount = 3;
    layout.slots[2][0] = 20;
    e->setPartEnabled(20, true);
    layout.setBankName(0, "Drums \"TR\"");
    layout.setBankName(1, "  Bass & Sub  ");
    layout.setBankName(2, "Leads");

    // 1. Muted Bank B silences B1..B8 while Bank A remains audible
    layout.setBankMuted(1, true);
    assert(e->isPartAudible(0) && !e->isPartAudible(8) && !e->isPartAudible(9) && e->isPartAudible(20));

    // 2. Soloing Bank B isolates unmuted tracks in B while keeping child muted tracks muted
    layout.setBankMuted(1, false);
    layout.setBankSoloed(1, true);
    e->part(9).mute = true;
    assert(!e->isPartAudible(0) && e->isPartAudible(8) && !e->isPartAudible(9) && !e->isPartAudible(20));

    // 3. Child Solo passes through a muted parent bus while remaining children stay silent
    layout.setBankSoloed(1, false);
    layout.setBankMuted(1, true);
    e->part(9).mute = false;
    e->part(9).solo = true;
    assert(!e->isPartAudible(0) && !e->isPartAudible(8) && e->isPartAudible(9) && !e->isPartAudible(20));

    // 4. Clearing child solo restores parent bank mute state
    e->part(9).solo = false;
    assert(e->isPartAudible(0) && !e->isPartAudible(8) && !e->isPartAudible(9) && e->isPartAudible(20));

    // 5. Project / Preset JSON persistence preserves bankNames (with escaped quotes) & bankMuteMask/bankSoloMask
    layout.setBankSoloed(2, true);
    const std::string saved = abdmcx::McxBankManagerBridge::serializeToJson(*e, br, "GroupNamesProject");

    auto restored = std::make_unique<abdmcx::McxEngine>();
    restored->prepare(44100.0);
    abdmcx::McxHardwareBridge brRestored(*restored);
    assert(abdmcx::McxBankManagerBridge::deserializeFromJson(*restored, brRestored, saved));
    assert(restored->bankLayout().bankName(0) == "Drums \"TR\"");
    assert(restored->bankLayout().bankName(1) == "Bass & Sub");
    assert(restored->bankLayout().bankName(2) == "Leads");
    assert(restored->bankLayout().isBankMuted(1));
    assert(!restored->bankLayout().isBankSoloed(1) && restored->bankLayout().isBankSoloed(2));
    std::cout << "[T7] Two-level DAW group mute/solo audibility & persistent bank names verified.\n";
}

inline void runSixtyFourPartSections()
{
    testT4_SixtyFourBitSceneMasksAndJsonRoundtrip();
    testT5_SixtyFourPartSequencerAndGroove();
    testT6_BankManagerV2PersistenceAndV1Fallback();
    testT7_TwoLevelGroupMuteSoloAndBankNamesPersistence();
}

} // namespace abdmcx::test_phase12
