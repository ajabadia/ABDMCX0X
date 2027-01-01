#include "../Source/DSP/Core/McxEngine.h"
#include "../Source/Sequencer/McxPatternSequencer.h"
#include "Testing/RtAllocationGuard.h"

ABD_INSTALL_GLOBAL_RT_NEW_HOOKS()

#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const char* msg)
{
    if (cond)
    {
        ++gPassed;
        std::printf("  [PASS] %s\n", msg);
    }
    else
    {
        ++gFailed;
        std::printf("  [FAIL] %s\n", msg);
    }
}

void pumpAudio(abdmcx::McxEngine& e, int totalSamples, std::vector<float>& outL, std::vector<float>& outR)
{
    outL.assign(static_cast<std::size_t>(totalSamples), 0.0f);
    outR.assign(static_cast<std::size_t>(totalSamples), 0.0f);
    int offset = 0;
    while (offset < totalSamples)
    {
        const int chunk = std::min(128, totalSamples - offset);
        e.processAudio(outL.data() + offset, outR.data() + offset, chunk);
        offset += chunk;
    }
}

void testT1_LazyStartupAndOnDemandMaterialization()
{
    const auto t0 = std::chrono::steady_clock::now();
    auto e = std::make_unique<abdmcx::McxEngine>();
    const auto t1 = std::chrono::steady_clock::now();
    auto& reg = e->engineRegistry();

    check(reg.getMaterializedInstanceCount() == static_cast<std::size_t>(abdmcx::McxEngine::kNumParts),
          "startup materializes only the 64 default rompler slots");

    e->prepare(48000.0);
    const auto t2 = std::chrono::steady_clock::now();
    const double ctorMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double prepMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    std::printf("  [INFO] sizeof(McxEngine)=%zu bytes, ctor=%.3f ms, prepare(48k)=%.3f ms\n",
                sizeof(abdmcx::McxEngine), ctorMs, prepMs);
    check(reg.getMaterializedInstanceCount() == static_cast<std::size_t>(abdmcx::McxEngine::kNumParts),
          "prepare(48000) keeps non-rompler engines unmaterialized (64)");

    const char* ids[] = { "pro800_synth", "sys1m_synth", "tb303_synth", "la50_synth", "jv880_synth" };
    for (int i = 0; i < 5; ++i)
    {
        const int partIdx = i + 1;
        const bool ok = e->selectPartEngineById(partIdx, ids[i]);
        check(ok, "selectPartEngineById succeeds on lazy slot");
        check(reg.getMaterializedInstanceCount() == static_cast<std::size_t>(abdmcx::McxEngine::kNumParts + i + 1),
              "selecting an engine materializes exactly +1 instance");
    }

    check(reg.peekInstanceForPart(abdmcx::McxEngineRegistry::kPro008TypeIndex, 0) == nullptr,
          "unselected part 0 of pro008 remains nullptr");
    check(reg.peekInstanceForPart(abdmcx::McxEngineRegistry::kTb303TypeIndex, 6) == nullptr,
          "unselected part 6 of tb303 remains nullptr");
}

void testT2_ZeroLeakageAcrossPartsAndSwitches()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(48000.0);

    for (int p = 0; p < 7; ++p)
        e->setPartEnabled(p, true);

    check(e->selectPartEngineById(0, "pro800_synth"), "select part 0 pro800_synth");
    check(e->selectPartEngineById(1, "sys1m_synth"), "select part 1 sys1m_synth");
    check(e->selectPartEngineById(2, "tb303_synth"), "select part 2 tb303_synth");
    check(e->selectPartEngineById(3, "cm32_synth"), "select part 3 cm32_synth");
    check(e->selectPartEngineById(4, "minimoog_synth"), "select part 4 minimoog_synth");
    check(e->selectPartEngineById(5, "tb303_synth"), "select part 5 tb303_synth");
    check(e->selectPartEngineById(6, "tb303_synth"), "select part 6 tb303_synth");

    // Snapshot serialized state of parts 1..4 before mutating part 0
    std::array<std::string, 4> beforeJson {};
    for (int i = 0; i < 4; ++i)
        beforeJson[static_cast<std::size_t>(i)] = e->serializePartEngineStateJson(i + 1);

    // 1) Audio isolation: note only on part 0
    e->triggerPartNoteOn(0, 60, 0.9f, 0);
    std::vector<float> l, r;
    pumpAudio(*e, 1024, l, r);
    const auto peaks1 = e->getPartPeaks();
    check(peaks1[0] > 1e-4f, "part 0 pro008 produces audio");
    bool otherSilent = true;
    for (int p = 1; p < abdmcx::McxEngine::kNumParts; ++p)
    {
        if (peaks1[static_cast<std::size_t>(p)] != 0.0f)
        {
            otherSilent = false;
            break;
        }
    }
    check(otherSilent, "parts 1..63 stay at exact 0.0f peak when only part 0 plays");

    // 2) State/parameter isolation: mutate part 0 params, modRouter, sustain pedal
    (void)e->setPartEngineParamByKey(0, "cutoff", 0.25f);
    e->modRouter(0).setDirectOffset(0, 0.5f);
    e->setPartSustainPedal(0, true);
    bool stateUnchanged = true;
    for (int i = 0; i < 4; ++i)
    {
        if (e->serializePartEngineStateJson(i + 1) != beforeJson[static_cast<std::size_t>(i)])
            stateUnchanged = false;
    }
    check(stateUnchanged, "mutating part 0 leaves parts 1..4 serialized state byte-identical");

    // 3) Isolation on engine switch: sound part 2 (tb303) with pedal+offset, switch to external_midi
    e->setPartSustainPedal(2, true);
    e->part(2).semanticOffsets.cutoffOctaves = 0.75f;
    e->triggerPartNoteOn(2, 48, 0.9f, 0);
    pumpAudio(*e, 512, l, r);
    check(e->getPartPeaks()[2] > 1e-4f, "part 2 tb303 produces audio before switch");

    check(e->selectPartEngineById(2, "external_midi"), "switch part 2 to external_midi");
    pumpAudio(*e, 512, l, r);
    const auto peaks2 = e->getPartPeaks();
    check(peaks2[2] == 0.0f, "switched part 2 external_midi has 0.0f audio leak");
    check(peaks2[0] > 1e-4f, "part 0 continues sounding cleanly across part 2 switch");

    // 4) Same-engine isolation: part 5 vs part 6 both tb303_synth with distinct cutoffs
    const bool set5 = e->setPartEngineParamByKey(5, "cutoff", 300.0f);
    const bool set6 = e->setPartEngineParamByKey(6, "cutoff", 4200.0f);
    e->triggerPartNoteOn(5, 45, 0.85f, 0);
    pumpAudio(*e, 512, l, r);
    const auto peaks3 = e->getPartPeaks();
    float p5Cutoff = 0.0f, p6Cutoff = 0.0f;
    const bool get5 = e->getPartEngineParamByKey(5, "cutoff", p5Cutoff);
    const bool get6 = e->getPartEngineParamByKey(6, "cutoff", p6Cutoff);
    check(set5 && set6 && get5 && get6, "same-engine cutoff set/get succeeds");
    check(peaks3[5] > 1e-4f && peaks3[6] == 0.0f, "same-engine part 5 audio does not leak to part 6");
    check(std::fabs(p5Cutoff - 300.0f) < 1.0f && std::fabs(p6Cutoff - 4200.0f) < 1.0f,
          "same-engine part 5 and part 6 keep independent cutoff parameters");
}

void testT3_RtZeroAllocMultiEngine()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(48000.0);

    for (int p : { 0, 1, 5 })
        e->setPartEnabled(p, true);

    check(e->selectPartEngineById(0, "pro800_synth"), "T3 select pro800_synth");
    check(e->selectPartEngineById(1, "sys1m_synth"), "T3 select sys1m_synth");
    check(e->selectPartEngineById(5, "tb303_synth"), "T3 select tb303_synth");

    e->triggerPartNoteOn(0, 60, 0.85f, 0);
    e->triggerPartNoteOn(1, 64, 0.80f, 0);
    e->triggerPartNoteOn(5, 48, 0.90f, 0);

    std::array<float, 128> outL {}, outR {};
    e->processAudio(outL.data(), outR.data(), 128);

    bool allFinite = true;
    bool nonSilent = false;
    {
        abd::testing::RtAllocationGuard rtGuard;
        for (int b = 0; b < 8; ++b)
        {
            e->processAudio(outL.data(), outR.data(), 128);
            for (int i = 0; i < 128; ++i)
            {
                if (!std::isfinite(outL[static_cast<std::size_t>(i)]) || !std::isfinite(outR[static_cast<std::size_t>(i)]))
                    allFinite = false;
                if (std::fabs(outL[static_cast<std::size_t>(i)]) > 1e-4f)
                    nonSilent = true;
            }
        }
        check(rtGuard.isZeroAlloc(), "multi-engine processAudio performs 0 heap allocations on RT thread");
    }
    check(allFinite && nonSilent, "multi-engine processAudio produces finite non-silent audio");
}

void testT4_RtZeroAllocOnSwitchBetweenMaterializedEngines()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(48000.0);
    e->setPartEnabled(0, true);
    check(e->prewarmPartEngine(0, abdmcx::McxEngineRegistry::kPro008TypeIndex), "T4 prewarm pro800_synth");
    check(e->prewarmPartEngine(0, abdmcx::McxEngineRegistry::kTb303TypeIndex), "T4 prewarm tb303_synth");
    check(e->prewarmPartEngine(0, abdmcx::McxEngineRegistry::kSys8TypeIndex), "T4 prewarm sys8_synth");
    check(e->prewarmPartEngine(0, abdmcx::McxEngineRegistry::kMatrix6kTypeIndex), "T4 prewarm matrix6k_synth");

    std::array<float, 128> outL {}, outR {};
    {
        abd::testing::RtAllocationGuard rtGuard;
        (void)e->selectPartEngineType(0, abdmcx::McxEngineRegistry::kPro008TypeIndex);
        e->triggerPartNoteOn(0, 60, 0.85f, 0);
        e->processAudio(outL.data(), outR.data(), 128);
        (void)e->selectPartEngineType(0, abdmcx::McxEngineRegistry::kTb303TypeIndex);
        e->triggerPartNoteOn(0, 48, 0.90f, 0);
        e->processAudio(outL.data(), outR.data(), 128);
        (void)e->selectPartEngineType(0, abdmcx::McxEngineRegistry::kSys8TypeIndex);
        e->triggerPartNoteOn(0, 60, 0.85f, 0);
        e->processAudio(outL.data(), outR.data(), 128);
        (void)e->selectPartEngineType(0, abdmcx::McxEngineRegistry::kMatrix6kTypeIndex);
        e->triggerPartNoteOn(0, 60, 0.85f, 0);
        e->processAudio(outL.data(), outR.data(), 128);
        (void)e->selectPartEngineType(0, abdmcx::McxEngineRegistry::kRomplerTypeIndex);
        e->processAudio(outL.data(), outR.data(), 128);
        check(rtGuard.isZeroAlloc(), "switching between already-materialized engines performs 0 heap allocations on RT thread");
    }
}

void testT5_RtZeroAllocOnSequencerParam95Automation()
{
    auto e = std::make_unique<abdmcx::McxEngine>();
    e->prepare(48000.0);
    e->setPartEnabled(0, true);
    check(e->engineRegistry().peekInstanceForPart(abdmcx::McxEngineRegistry::kMinMgTypeIndex, 0) == nullptr,
          "T5 minmg not materialized initially");

    e->sequencer().clearStagingPart(0);
    e->sequencer().addStagingMotion(0, 0, 95, 0, static_cast<float>(abdmcx::McxEngineRegistry::kMinMgTypeIndex));
    e->sequencer().commitStagingPart(0);
    e->setSequencerPlaying(true, true);

    std::array<float, 128> outL {}, outR {};
    {
        abd::testing::RtAllocationGuard rtGuard;
        e->processAudio(outL.data(), outR.data(), 128);
        check(rtGuard.isZeroAlloc(), "T5 sequencer param-95 to unmaterialized engine performs 0 RT allocations");
    }
    check(e->getPartEngineTypeIndex(0) == abdmcx::McxEngineRegistry::kRomplerTypeIndex,
          "T5 RT thread defers unmaterialized param-95 switch");
    check(e->flushPendingEngineSwitches() == 1, "T5 flushPendingEngineSwitches applies deferred switch");
    check(e->getPartEngineTypeIndex(0) == abdmcx::McxEngineRegistry::kMinMgTypeIndex,
          "T5 part 0 switches to minmg after flush");

    e->setSequencerPlaying(false, true);
    e->sequencer().clearStagingPart(0);
    e->sequencer().addStagingMotion(0, 0, 95, 0, static_cast<float>(abdmcx::McxEngineRegistry::kSys1mTypeIndex));
    e->sequencer().commitStagingPart(0);
    check(e->prewarmReferencedPatternEngines() >= 1, "T5 prewarmReferencedPatternEngines materializes param-95 target");
    e->setSequencerPlaying(true, true);
    {
        abd::testing::RtAllocationGuard rtGuard2;
        e->processAudio(outL.data(), outR.data(), 128);
        check(rtGuard2.isZeroAlloc(), "T5 prewarmed param-95 target switches with 0 RT allocations");
    }
    check(e->getPartEngineTypeIndex(0) == abdmcx::McxEngineRegistry::kSys1mTypeIndex,
          "T5 part 0 switched to prewarmed sys1m_synth on RT thread");
}
} // namespace

int main()
{
    std::printf("=== ABDMCX0X Phase 16: Lazy Registry & Zero-Leakage Tests ===\n");
    testT1_LazyStartupAndOnDemandMaterialization();
    testT2_ZeroLeakageAcrossPartsAndSwitches();
    testT3_RtZeroAllocMultiEngine();
    testT4_RtZeroAllocOnSwitchBetweenMaterializedEngines();
    testT5_RtZeroAllocOnSequencerParam95Automation();
    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
