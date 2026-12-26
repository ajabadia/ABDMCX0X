#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/Sys1m/Sys1mSoundEngine.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

using abd::engines::Sys1mSoundEngine;

int main()
{
    int failed = 0;
    auto check = [&](bool cond, const char* msg) {
        std::printf("  [%s] %s\n", cond ? "PASS" : "FAIL", msg);
        if (!cond) ++failed;
    };

    auto engine = std::make_unique<Sys1mSoundEngine>();
    engine->prepare(48000.0, 256);

    const auto desc = engine->getDescriptor();
    check(std::string(desc.typeId) == "sys1m_synth", "typeId == sys1m_synth");
    check(!desc.supportsDrumMode && desc.supportsBankArchives, "descriptor supportsBankArchives == true, drum == false");
    check(engine->getFactoryPresetCount() == 24, "24 factory presets");

    std::size_t ctrlCount = 0;
    const auto* ctrls = engine->getControlInputDescriptors(ctrlCount);
    bool allRolesValid = (ctrls != nullptr && ctrlCount >= 12);
    for (std::size_t i = 0; i < ctrlCount; ++i)
        if (ctrls[i].semanticRole == 0) allRolesValid = false;
    check(allRolesValid, "all control inputs declare valid SemanticRoleHash");

    // Host physical aliases
    float val = 0.0f;
    check(engine->setParamByKey("cutoffHz", 1500.0f) && engine->getParamByKey("cutoffHz", val) && std::abs(val - 1500.0f) < 1.0f,
          "cutoffHz host alias round-trip");
    check(engine->setParamByKey("p1.resonance", 0.5f) && engine->getParamByKey("p1.resonance", val) && std::abs(val - 0.5f) < 0.01f,
          "p1.resonance host alias round-trip");
    check(engine->setParamByKey("p1.level", 0.8f) && engine->getParamByKey("p1.level", val) && std::abs(val - 0.8f) < 0.01f,
          "p1.level host alias round-trip");

    // Idle auto-sleep before noteOn
    std::array<float, 256> l {}, r {};
    check(!engine->renderBlock(l.data(), r.data(), 256), "idle auto-sleep returns false before noteOn");

    // NoteOn renders audible stereo audio
    engine->noteOn(60, 0.9f);
    float peak = 0.0f;
    for (int b = 0; b < 8; ++b)
    {
        (void)engine->renderBlock(l.data(), r.data(), 256);
        for (float s : l) peak = std::max(peak, std::abs(s));
    }
    check(peak > 0.01f && std::isfinite(peak), "noteOn renders audible finite stereo audio");

    // Auto-sleep after noteOff & tail drain
    engine->allNotesOff();
    bool slept = false;
    for (int b = 0; b < 400; ++b)
    {
        if (!engine->renderBlock(l.data(), r.data(), 256)) { slept = true; break; }
    }
    check(slept, "engine auto-sleeps after tail decays");

    // JSON round-trip
    (void)engine->setParamByKey("lpf_cutoff", 980.0f);
    const std::string json = engine->serializeStateJson();
    auto restored = std::make_unique<Sys1mSoundEngine>();
    restored->prepare(48000.0, 256);
    check(restored->deserializeStateJson(json) && restored->getParamByKey("lpf_cutoff", val) && std::abs(val - 980.0f) < 1.0f,
          "JSON state round-trip preserves physical lpf_cutoff");

    // McxEngineRegistry slot 16
    auto registry = std::make_unique<abdmcx::McxEngineRegistry>();
    const int idx = registry->findEngineTypeIndex("sys1m_synth");
    check(idx == abdmcx::McxEngineRegistry::kSys1mTypeIndex && idx == 16, "McxEngineRegistry registers sys1m_synth at index 16");
    bool all64 = true;
    for (int p = 0; p < abdmcx::McxEngineRegistry::kNumParts; ++p)
    {
        auto* inst = registry->getInstanceForPart(idx, p);
        if (!inst || std::string(inst->getEngineTypeId()) != "sys1m_synth") { all64 = false; break; }
    }
    check(all64, "McxEngineRegistry provides 64 valid sys1m_synth part instances");

    return failed == 0 ? 0 : 1;
}
