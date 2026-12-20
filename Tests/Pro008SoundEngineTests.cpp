#include "Core/McxBankManagerBridge.h"
#include "DSP/Core/McxEngine.h"
#include "DSP/Core/McxEngineRegistry.h"
#include "Hardware/McxHardwareBridge.h"
#include "Pro008SysExCodec.h"
#include "SynthCore/SemanticRoleHash.h"
#include "SynthEngines/Pro008/Pro008SoundEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <vector>

using abd::engines::Pro008SoundEngine;

namespace
{
int gPassed = 0;
int gFailed = 0;
std::size_t gAllocations = 0;
bool gTrack = false;

void check(bool ok, const char* msg)
{
    if (ok) { ++gPassed; std::printf("  [PASS] %s\n", msg); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", msg); }
}

float peakOf(const float* b, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; ++i) p = std::max(p, std::fabs(b[i]));
    return p;
}

bool finiteAudio(const float* b, int n)
{
    return std::all_of(b, b + n, [](float v) { return std::isfinite(v); });
}

bool silentBuffer(const float* b, int n)
{
    return std::all_of(b, b + n, [](float v) { return v == 0.0f; });
}

bool rolesBound(const Pro008SoundEngine& e)
{
    using namespace abd::synth::role;
    return e.findInputByRole(kFilterCutoff) == 1
        && e.findInputByRole(kFilterResonance) == 2
        && e.findInputByRole(kFilterEnvDepth) == 3
        && e.findInputByRole(kAmpEnvAttack) == 4
        && e.findInputByRole(kAmpEnvDecay) == 5
        && e.findInputByRole(kAmpEnvSustain) == 6
        && e.findInputByRole(kAmpEnvRelease) == 7
        && e.findInputByRole(kLfo1Depth) == 8
        && e.findInputByRole(kPartVolume) == 9
        && e.findInputByRole(kPartPan) == 10
        && e.findInputByRole(kPortamentoGlideTime) == 11
        && e.findInputByRole(kModulationWheel) == 12;
}
} // namespace

void* operator new(std::size_t size)
{
    if (gTrack) ++gAllocations;
    if (void* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main()
{
    std::printf("=== ABDPro008 SoundEngine Integration Tests ===\n");
    constexpr int kBlock = 256;
    std::vector<float> outL(kBlock, 0.0f);
    std::vector<float> outR(kBlock, 0.0f);

    Pro008SoundEngine engine;
    engine.prepare(44100.0, kBlock);

    // 1. Descriptor & semantic control roles
    const auto desc = engine.getDescriptor();
    check(std::string(desc.typeId) == "pro800_synth", "typeId == pro800_synth");
    check(std::string(desc.displayName) == "Behringer Pro-800", "displayName == Behringer Pro-800");
    check(!desc.supportsDrumMode && desc.supportsBankArchives, "supportsDrumMode=false, supportsBankArchives=true");
    check(rolesBound(engine), "all 12 semantic control input roles bound cleanly");

    // 2. Idle auto-sleep
    std::fill(outL.begin(), outL.end(), 0.0f);
    std::fill(outR.begin(), outR.end(), 0.0f);
    const bool idleRender = engine.renderBlock(outL.data(), outR.data(), kBlock);
    check(!idleRender && silentBuffer(outL.data(), kBlock) && silentBuffer(outR.data(), kBlock),
          "idle renderBlock returns false (0% CPU auto-sleep)");

    // 3. All 8 factory presets produce finite, non-silent stereo audio and return to auto-sleep
    check(engine.getFactoryPresetCount() == 8, "8 factory presets available");
    bool allPresetsOk = true;
    for (int p = 0; p < engine.getFactoryPresetCount(); ++p)
    {
        engine.reset();
        const bool loaded = engine.loadFactoryPreset(p);
        engine.noteOn(60, 0.9f);
        float maxPeak = 0.0f;
        bool renderedAny = false;
        for (int b = 0; b < 32; ++b)
        {
            if (engine.renderBlock(outL.data(), outR.data(), kBlock))
            {
                renderedAny = true;
                maxPeak = std::max(maxPeak, std::max(peakOf(outL.data(), kBlock), peakOf(outR.data(), kBlock)));
                if (!finiteAudio(outL.data(), kBlock) || !finiteAudio(outR.data(), kBlock))
                    allPresetsOk = false;
            }
        }
        engine.noteOff(60);
        bool returnedToSleep = false;
        for (int b = 0; b < 3000; ++b)
        {
            if (!engine.renderBlock(outL.data(), outR.data(), kBlock))
            {
                returnedToSleep = true;
                break;
            }
        }
        if (!loaded || !renderedAny || maxPeak < 1e-4f || maxPeak > 2.5f || !returnedToSleep)
        {
            allPresetsOk = false;
            std::printf("    preset %d (%s) failed: loaded=%d rendered=%d peak=%.6f sleep=%d\n",
                        p, engine.getFactoryPresetName(p), loaded, renderedAny, maxPeak, returnedToSleep);
        }
    }
    check(allPresetsOk, "all 8 factory presets render valid audio and return to auto-sleep");

    // 4. Zero heap allocations during RT audio thread calls
    engine.reset();
    engine.loadFactoryPreset(1);
    std::array<float, 16> ctrlVals {};
    ctrlVals[1] = 0.25f;
    ctrlVals[2] = 0.15f;
    abd::engines::EngineTransportContext ctx {};
    ctx.bpm = 132.0;
    ctx.pitchBendSemitones = 0.5f;
    ctx.modWheel01 = 0.4f;

    std::vector<float> varL(512, 0.0f);
    std::vector<float> varR(512, 0.0f);
    gAllocations = 0;
    gTrack = true;
    engine.setTransportContext(ctx);
    engine.setControlInputs(ctrlVals.data(), ctrlVals.size());
    engine.noteOn(60, 0.85f);
    engine.noteOn(64, 0.80f);
    for (int sz : { 64, 128, 256 })
    {
        const bool ok = engine.renderBlock(varL.data(), varR.data(), sz);
        if (!ok || !finiteAudio(varL.data(), sz) || !finiteAudio(varR.data(), sz))
            gAllocations += 999;
    }
    engine.noteOff(60);
    engine.noteOff(64);
    engine.allNotesOff();
    gTrack = false;
    check(gAllocations == 0, "zero heap allocations on RT noteOn/control/renderBlock/noteOff/allNotesOff");

    // 5. Parameter key access, host alias, & JSON round-trip
    check(engine.setParamByKey("filterCutoff", 77.0f), "setParamByKey(filterCutoff) succeeds");
    float readCut = 0.0f;
    check(engine.getParamByKey("filterCutoff", readCut) && std::fabs(readCut - 77.0f) < 0.01f,
          "getParamByKey(filterCutoff) matches");
    check(engine.setParamByKey("cutoffHz", 1000.0f), "setParamByKey(cutoffHz) host alias succeeds");
    float readCutAlias = 0.0f;
    check(engine.getParamByKey("cutoffHz", readCutAlias) && std::fabs(readCutAlias - 1000.0f) < 25.0f,
          "getParamByKey(cutoffHz) host alias round-trips");

    (void)engine.setParamByKey("filterCutoff", 82.0f);
    const std::string savedJson = engine.serializeStateJson();
    Pro008SoundEngine restored;
    restored.prepare(44100.0, kBlock);
    check(restored.deserializeStateJson(savedJson), "deserializeStateJson succeeds");
    float restoredCut = 0.0f;
    check(restored.getParamByKey("filterCutoff", restoredCut) && std::fabs(restoredCut - 82.0f) < 0.01f,
          "JSON state round-trip preserves filterCutoff");

    // 6. Behringer Pro-800 SysEx round-trip
    std::vector<std::uint8_t> syxMsg;
    abd::pro008::dsp::buildSyxMessage(engine.patch(), "TestPro8", 3, syxMsg);
    Pro008SoundEngine syxEngine;
    syxEngine.prepare(44100.0, kBlock);
    float syxCut = 0.0f;
    check(!syxMsg.empty() && syxEngine.loadSysExPatch(syxMsg.data(), syxMsg.size())
          && std::string(syxEngine.getCurrentPresetName()) == "TestPro8"
          && syxEngine.getParamByKey("filterCutoff", syxCut) && std::fabs(syxCut - 82.0f) < 0.2f,
          "Pro-800 SysEx single patch round-trip preserves name & params");

    // 7. McxEngineRegistry integration at kPro008TypeIndex == 22
    abdmcx::McxEngineRegistry registry;
    registry.prepare(44100.0, kBlock);
    const int idx = registry.findEngineTypeIndex("pro800_synth");
    check(idx == abdmcx::McxEngineRegistry::kPro008TypeIndex && idx == 22,
          "McxEngineRegistry registers pro800_synth at index 22");
    bool all64Valid = true;
    for (int part = 0; part < abdmcx::McxEngineRegistry::kNumParts; ++part)
    {
        auto* inst = registry.getInstanceForPart(idx, part);
        if (inst == nullptr || std::string(inst->getEngineTypeId()) != "pro800_synth")
        {
            all64Valid = false;
            break;
        }
    }
    check(all64Valid, "McxEngineRegistry provides valid pro800_synth instances for all 64 parts");

    // 8. Project / DAW state serialization round-trip via McxBankManagerBridge
    {
        auto srcEng = std::make_unique<abdmcx::McxEngine>();
        abdmcx::McxHardwareBridge srcHw(*srcEng);
        srcEng->prepare(44100.0);
        (void)srcEng->selectPartEngineType(4, abdmcx::McxEngineRegistry::kPro008TypeIndex);
        (void)srcEng->setPartEngineParamByKey(4, "filterCutoff", 91.0f);
        (void)srcEng->setPartEngineParamByKey(4, "filterResonance", 55.0f);
        const std::string projJson = abdmcx::McxBankManagerBridge::serializeToJson(*srcEng, srcHw, "Pro008Proj");

        auto dstEng = std::make_unique<abdmcx::McxEngine>();
        abdmcx::McxHardwareBridge dstHw(*dstEng);
        dstEng->prepare(44100.0);
        const bool okProj = abdmcx::McxBankManagerBridge::deserializeFromJson(*dstEng, dstHw, projJson);
        float dstCut = 0.0f;
        float dstRes = 0.0f;
        const bool gotCut = dstEng->getPartEngineParamByKey(4, "filterCutoff", dstCut);
        const bool gotRes = dstEng->getPartEngineParamByKey(4, "filterResonance", dstRes);
        check(okProj
              && dstEng->getPartEngineTypeIndex(4) == abdmcx::McxEngineRegistry::kPro008TypeIndex
              && gotCut && std::fabs(dstCut - 91.0f) < 0.01f
              && gotRes && std::fabs(dstRes - 55.0f) < 0.01f,
              "McxBankManagerBridge project JSON preserves pro800_synth part and patch state");
    }

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
