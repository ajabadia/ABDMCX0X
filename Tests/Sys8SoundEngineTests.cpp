#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/Sys8/Sys8FactoryPresets.h"
#include "SynthEngines/Sys8/Sys8SoundEngine.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

using abd::engines::Sys8SoundEngine;

int main()
{
    int failed = 0;
    auto check = [&](bool cond, const char* msg) {
        std::printf("  [%s] %s\n", cond ? "PASS" : "FAIL", msg);
        if (!cond) ++failed;
    };

    auto engine = std::make_unique<Sys8SoundEngine>();
    engine->prepare(48000.0, 256);

    const auto desc = engine->getDescriptor();
    check(std::string(desc.typeId) == "sys8_synth", "typeId == sys8_synth");
    check(!desc.supportsDrumMode && desc.supportsBankArchives, "descriptor supportsBankArchives == true, drum == false");
    check(engine->getFactoryPresetCount() == 16, "16 factory presets");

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
    check(engine->setParamByKey("lfo1.rate", 6.5f) && engine->getParamByKey("lfo1.rate", val) && std::abs(val - 6.5f) < 0.01f,
          "lfo1.rate host alias round-trip");
    check(engine->setParamByKey("p1.level", 0.8f) && engine->getParamByKey("p1.level", val) && std::abs(val - 0.8f) < 0.01f,
          "p1.level host alias round-trip");

    // Idle auto-sleep before noteOn
    std::array<float, 256> l {}, r {};
    check(!engine->renderBlock(l.data(), r.data(), 256), "idle auto-sleep returns false before noteOn");

    // NoteOn renders audible finite stereo audio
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
    for (int b = 0; b < 600; ++b)
    {
        if (!engine->renderBlock(l.data(), r.data(), 256)) { slept = true; break; }
    }
    check(slept, "engine auto-sleeps after tail decays");

    // JSON round-trip
    (void)engine->setParamByKey("filter_cutoff", 142.0f);
    const std::string json = engine->serializeStateJson();
    auto restored = std::make_unique<Sys8SoundEngine>();
    restored->prepare(48000.0, 256);
    check(restored->deserializeStateJson(json) && restored->getParamByKey("filter_cutoff", val) && std::abs(val - 142.0f) < 0.1f,
          "JSON state round-trip preserves filter_cutoff");

    // 0 dB A/B equivalence against direct ABDRSYS8VoiceBlueprint (factory preset 0, note 60)
    {
        auto engA = std::make_unique<Sys8SoundEngine>();
        engA->prepare(48000.0, 256);
        engA->loadFactoryPreset(0);
        engA->noteOn(60, 0.85f);

        auto bpB = std::make_unique<abd::abdrsys8::plugin::ABDRSYS8VoiceBlueprint>();
        bpB->prepare(48000.0);
        std::array<float, ABDRSYS8::Registry::kParameterCount> rawB {};
        const auto ixB = abd::abdrsys8::plugin::resolveSys8Indices();
        abd::abdrsys8::plugin::applySys8FactoryPreset(rawB, 0, ixB);
        const auto patchB = abd::abdrsys8::plugin::decodeSys8Patch(rawB, ixB);
        bpB->noteOn(60, 0.85f, patchB);

        float maxDiff = 0.0f;
        std::array<float, 256> aL {}, aR {}, bL {}, bR {};
        for (int blk = 0; blk < 4; ++blk)
        {
            (void)engA->renderBlock(aL.data(), aR.data(), 256);
            (void)bpB->render(bL.data(), bR.data(), 256, patchB);
            for (std::size_t i = 0; i < 256; ++i)
            {
                maxDiff = std::max(maxDiff, std::abs(aL[i] - bL[i]));
                maxDiff = std::max(maxDiff, std::abs(aR[i] - bR[i]));
            }
        }
        check(maxDiff < 1.0e-6f, "0 dB A/B parity between Sys8SoundEngine and ABDRSYS8VoiceBlueprint");
    }

    // McxEngineRegistry slot 17
    auto registry = std::make_unique<abdmcx::McxEngineRegistry>();
    const int idx = registry->findEngineTypeIndex("sys8_synth");
    check(idx == abdmcx::McxEngineRegistry::kSys8TypeIndex && idx == 17, "McxEngineRegistry registers sys8_synth at index 17");
    bool all64 = true;
    for (int p = 0; p < abdmcx::McxEngineRegistry::kNumParts; ++p)
    {
        auto* inst = registry->getInstanceForPart(idx, p);
        if (!inst || std::string(inst->getEngineTypeId()) != "sys8_synth") { all64 = false; break; }
    }
    check(all64, "McxEngineRegistry provides 64 valid sys8_synth part instances");

    return failed == 0 ? 0 : 1;
}
