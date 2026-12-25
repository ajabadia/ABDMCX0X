#include "DSP/Core/McxEngineRegistry.h"
#include "Core/McxLibraryService.h"
#include "AbyssMindFxAndSeqTests.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <vector>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const char* msg)
{
    if (cond) { ++gPassed; std::printf("  [PASS] %s\n", msg); }
    else      { ++gFailed; std::printf("  [FAIL] %s\n", msg); }
}

bool finiteAudio(const float* buf, int n)
{
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(buf[i])) return false;
    return true;
}

float peakOf(const float* buf, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; ++i) p = std::max(p, std::fabs(buf[i]));
    return p;
}
} // namespace

int main()
{
    std::printf("=== AbyssMind Sound Engine Tests (Modelo A SSOT) ===\n");
    constexpr int kBlock = 256;
    float left[kBlock] {};
    float right[kBlock] {};

    // T1: Registry registers abyssmind_synth at slot 8 without shifting other indices.
    {
        auto registry = std::make_unique<abdmcx::McxEngineRegistry>();
        using R = abdmcx::McxEngineRegistry;
        const auto desc = registry->getTypeDescriptor(R::kAbyssMindTypeIndex);
        // Capacity is pinned to the catalog, never to a literal: the last declared slot must fit the
        // array AND must really be registered, so lowering capacity cannot pass silently.
        constexpr int kDeclaredEngineTypes = R::kMc303TypeIndex + 1;
        const bool ok = R::kMaxEngineTypes >= kDeclaredEngineTypes
            && registry->getTypeCount() >= kDeclaredEngineTypes
            && registry->getTypeDescriptor(R::kMc303TypeIndex).typeId != nullptr
            && R::kAbyssMindTypeIndex == 13
            && R::kTr808TypeIndex == 50
            && R::kMinMgTypeIndex == 10
            && registry->findEngineTypeIndex("abyssmind_synth") == R::kAbyssMindTypeIndex
            && desc.typeId != nullptr && std::strcmp(desc.typeId, "abyssmind_synth") == 0
            && !desc.supportsDrumMode && desc.supportsBankArchives
            && &registry->abyssMind(63) == registry->getInstanceForPart(R::kAbyssMindTypeIndex, 63);
        check(ok, "T1: abyssmind_synth registered at explicit slot 13 with 64 instances");
    }

    // T2: NoteOn renders audible finite stereo audio using ABDEep's pure SynthVoice.
    {
        auto engine = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        engine->prepare(48000.0, kBlock);
        const bool idleBefore = engine->renderBlock(left, right, kBlock);
        engine->noteOn(60, 0.9f, 0.0f);
        float maxPeak = 0.0f;
        bool rendered = false;
        for (int b = 0; b < 4; ++b)
        {
            rendered |= engine->renderBlock(left, right, kBlock);
            maxPeak = std::max(maxPeak, std::max(peakOf(left, kBlock), peakOf(right, kBlock)));
        }
        check(!idleBefore && rendered && maxPeak > 0.01f && finiteAudio(left, kBlock) && finiteAudio(right, kBlock),
              "T2: noteOn renders finite audible stereo audio and stays silent at rest");
    }

    // T3: allNotesOff + reset returns engine to 0% CPU idle state.
    {
        auto engine = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        engine->prepare(48000.0, kBlock);
        engine->noteOn(64, 0.8f);
        (void)engine->renderBlock(left, right, kBlock);
        engine->allNotesOff();
        const bool activeAfterStop = engine->renderBlock(left, right, kBlock);
        check(!activeAfterStop && engine->activeVoiceCount() == 0,
              "T3: allNotesOff returns engine to auto-sleep idle");
    }

    // T4: Parameter roundtrip & JSON state serialization roundtrip.
    {
        auto src = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        src->prepare(48000.0, kBlock);
        src->setParamByKey("cutoffHz", 1450.0f);
        src->setParamByKey("resonance", 0.62f);
        src->setParamByKey("filterEnvOct", -2.25f);
        src->setParamByKey("pulseWidth", 0.25f);
        src->setParamByKey("vcfModel", 2.0f);
        const std::string json = src->serializeStateJson();

        auto dst = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        dst->prepare(48000.0, kBlock);
        const bool loaded = dst->deserializeStateJson(json);
        float c = 0.0f, r = 0.0f, e = 0.0f, pw = 0.0f, m = 0.0f;
        dst->getParamByKey("cutoffHz", c);
        dst->getParamByKey("resonance", r);
        dst->getParamByKey("filterEnvOct", e);
        dst->getParamByKey("pulseWidth", pw);
        dst->getParamByKey("vcfModel", m);
        const bool ok = loaded && std::fabs(c - 1450.0f) < 1.0f && std::fabs(r - 0.62f) < 0.01f
            && std::fabs(e + 2.25f) < 0.01f && std::fabs(pw - 0.25f) < 0.01f && std::fabs(m - 2.0f) < 0.01f;
        check(ok, "T4: parameter & JSON state roundtrip preserves settings");
    }

    // T5: 12 presets load & render finite non-silent audio, and canonical control inputs are bound.
    {
        auto engine = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        engine->prepare(48000.0, kBlock);
        bool presetsOk = engine->getFactoryPresetCount() == 12;
        for (int i = 0; i < 12; ++i)
        {
            presetsOk &= engine->loadFactoryPreset(i) && engine->getFactoryPresetName(i)[0] != '\0';
            engine->reset();
            engine->noteOn(60, 0.9f);
            float pPeak = 0.0f;
            for (int b = 0; b < 6; ++b)
            {
                (void)engine->renderBlock(left, right, kBlock);
                pPeak = std::max(pPeak, peakOf(left, kBlock));
            }
            presetsOk &= finiteAudio(left, kBlock) && pPeak > 0.001f;
        }
        const bool rolesOk = engine->findInputByRole(abd::synth::role::kFilterCutoff) != abd::synth::kNoModDestination
            && engine->findInputByRole(abd::synth::role::kFilterResonance) != abd::synth::kNoModDestination
            && engine->findInputByRole(abd::synth::role::kPartVolume) != abd::synth::kNoModDestination;
        check(presetsOk && rolesOk, "T5: 12 presets render non-silent finite audio and semantic roles bind");
    }

    // T6: Stereo BBD Chorus alters signal, Mod Matrix bus roundtrips, and SysEx unpacks cleanly.
    {
        auto renderDryOrWet = [&](float chorusSend, float* outBuf) {
            auto eng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
            eng->prepare(48000.0, kBlock);
            eng->setParamByKey("chorusSend", chorusSend);
            eng->noteOn(60, 0.9f);
            for (int b = 0; b < 4; ++b)
                (void)eng->renderBlock(outBuf, right, kBlock);
        };
        float dry[kBlock] {};
        float wet[kBlock] {};
        renderDryOrWet(0.0f, dry);
        renderDryOrWet(0.8f, wet);
        float maxDiff = 0.0f;
        for (int i = 0; i < kBlock; ++i) maxDiff = std::max(maxDiff, std::fabs(wet[i] - dry[i]));

        auto modEng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        modEng->prepare(48000.0, kBlock);
        modEng->setParamByKey("mod.0.source", 7.0f);
        modEng->setParamByKey("mod.0.destination", 19.0f);
        modEng->setParamByKey("mod.0.depth", -64.0f);
        float src = 0.0f, dst = 0.0f, dep = 0.0f;
        modEng->getParamByKey("mod.0.source", src);
        modEng->getParamByKey("mod.0.destination", dst);
        modEng->getParamByKey("mod.0.depth", dep);
        const bool modOk = std::fabs(src - 7.0f) < 0.01f && std::fabs(dst - 19.0f) < 0.01f && std::fabs(dep + 64.0f) < 0.01f;

        // Build packed 291-byte Behringer DeepMind Single Program Dump (cmd 0x02)
        std::array<std::uint8_t, 242> raw {};
        raw[20] = 1;   // oscSync
        raw[39] = 128; // midpoint VCF cutoff -> ~640 Hz
        raw[41] = 100; // resonance
        raw[55] = 200; // sustain
        raw[91] = 88;  // portaOscBal (-40)
        raw[93] = 7; raw[94] = 19; raw[95] = 64; // mod slot 0: src=7, dst=19, depth=-64
        const char* patchTitle = "DM12TestPatch   ";
        for (int i = 0; i < 16; ++i) raw[223u + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(patchTitle[i]);

        std::array<std::uint8_t, 291> syx {};
        syx[0] = 0xF0; syx[1] = 0x00; syx[2] = 0x20; syx[3] = 0x32; syx[4] = 0x20; syx[6] = 0x02; syx[290] = 0xF7;
        std::size_t r = 0, w = 10;
        while (r < 242 && w < 288)
        {
            std::uint8_t msb = 0;
            const std::size_t hdr = w++;
            for (int k = 1; k < 8 && r < 242; ++k)
            {
                std::uint8_t v = raw[r++];
                if (v & 0x80u) { msb |= static_cast<std::uint8_t>(1u << (k - 1)); v &= 0x7Fu; }
                syx[w++] = v;
            }
            syx[hdr] = msb;
        }
        const bool syxLoaded = modEng->loadDeepMindSysEx(syx.data(), syx.size());
        float syxCutoff = 0.0f, syxSync = 0.0f, syxBal = 0.0f, syxModSrc = 0.0f, syxModDep = 0.0f;
        modEng->getParamByKey("cutoffHz", syxCutoff);
        modEng->getParamByKey("oscSync", syxSync);
        modEng->getParamByKey("portaOscBal", syxBal);
        modEng->getParamByKey("mod.0.source", syxModSrc);
        modEng->getParamByKey("mod.0.depth", syxModDep);
        const bool syxOk = syxLoaded
            && std::strcmp(modEng->getCurrentPresetName(), "DM12TestPatch") == 0
            && syxCutoff > 550.0f && syxCutoff < 750.0f
            && std::fabs(syxSync - 1.0f) < 0.01f
            && std::fabs(syxBal + 40.0f) < 0.01f
            && std::fabs(syxModSrc - 7.0f) < 0.01f
            && std::fabs(syxModDep + 64.0f) < 0.01f;

        std::string hexJson = "{\"typeId\":\"abyssmind_synth\",\"dm12SyxHex\":\"";
        static constexpr char kHex[] = "0123456789abcdef";
        for (std::uint8_t b : raw) { hexJson += kHex[(b >> 4) & 0xF]; hexJson += kHex[b & 0xF]; }
        hexJson += "\"}";
        const bool hexDeserOk = modEng->deserializeStateJson(hexJson);
        float hexSync = 0.0f, hexBal = 0.0f;
        modEng->getParamByKey("oscSync", hexSync);
        modEng->getParamByKey("portaOscBal", hexBal);
        check(maxDiff > 0.005f && modOk && syxOk && hexDeserOk && std::fabs(hexSync - 1.0f) < 0.01f && std::fabs(hexBal + 40.0f) < 0.01f,
              "T6: BBD chorus, modMatrix, full DM12 SysEx + dm12SyxHex JSON roundtrip");

        const bool deepSet = modEng->setParamByKey("oscSync", 1.0f)
            && modEng->setParamByKey("vcfVoicingMode", 1.0f)
            && modEng->setParamByKey("env3Attack", 0.25f)
            && modEng->setParamByKey("lfo2Rate", 4.5f)
            && modEng->setParamByKey("portaMode", 3.0f)
            && modEng->setParamByKey("vcaMode", 1.0f)
            && modEng->setParamByKey("osc1PmMode", 1.0f)
            && modEng->setParamByKey("osc1PmSource", 4.0f)
            && modEng->setParamByKey("lfo1ArpSync", 1.0f)
            && modEng->setParamByKey("portaOscBal", -32.0f);
        float dSync = 0.0f, dVoice = 0.0f, dEnv3A = 0.0f, dLfo2R = 0.0f, dPortaM = 0.0f;
        float dVcaM = 0.0f, dPmM = 0.0f, dPmS = 0.0f, dArpS = 0.0f, dBal = 0.0f;
        const bool deepGet = modEng->getParamByKey("oscSync", dSync)
            && modEng->getParamByKey("vcfVoicingMode", dVoice)
            && modEng->getParamByKey("env3Attack", dEnv3A)
            && modEng->getParamByKey("lfo2Rate", dLfo2R)
            && modEng->getParamByKey("portaMode", dPortaM)
            && modEng->getParamByKey("vcaMode", dVcaM)
            && modEng->getParamByKey("osc1PmMode", dPmM)
            && modEng->getParamByKey("osc1PmSource", dPmS)
            && modEng->getParamByKey("lfo1ArpSync", dArpS)
            && modEng->getParamByKey("portaOscBal", dBal);
        const bool deepOk = deepSet && deepGet
            && std::fabs(dSync - 1.0f) < 0.01f
            && std::fabs(dVoice - 1.0f) < 0.01f
            && std::fabs(dEnv3A - 0.25f) < 0.01f
            && std::fabs(dLfo2R - 4.5f) < 0.01f
            && std::fabs(dPortaM - 3.0f) < 0.01f
            && std::fabs(dVcaM - 1.0f) < 0.01f
            && std::fabs(dPmM - 1.0f) < 0.01f
            && std::fabs(dPmS - 4.0f) < 0.01f
            && std::fabs(dArpS - 1.0f) < 0.01f
            && std::fabs(dBal + 32.0f) < 0.01f;
        check(deepOk, "T7: Deep SynthVoiceParams roundtrip via setParamByKey/getParamByKey");
    }

    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path tmpDir = fs::temp_directory_path(ec) / "abdmcx_lib_syx_test";
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);

        abdmcx::McxLibraryService lib;
        const std::array<std::uint8_t, 8> dmHdr  { 0xF0, 0x00, 0x20, 0x32, 0x20, 0x00, 0x02, 0xF7 };
        const std::array<std::uint8_t, 6> d50Hdr { 0xF0, 0x41, 0x00, 0x14, 0x12, 0xF7 };
        const std::array<std::uint8_t, 6> cmHdr  { 0xF0, 0x41, 0x10, 0x16, 0x12, 0xF7 };
        const std::array<std::uint8_t, 6> jvHdr  { 0xF0, 0x41, 0x10, 0x46, 0x12, 0xF7 };

        const bool s1 = lib.saveBankFile(tmpDir.string(), "abyssmind_synth", "DMTest.syx", dmHdr.data(), dmHdr.size());
        const bool s2 = lib.saveBankFile(tmpDir.string(), "la50_synth", "D50Test.syx", d50Hdr.data(), d50Hdr.size());
        const bool s3 = lib.saveBankFile(tmpDir.string(), "cm32_synth", "CM32Test.syx", cmHdr.data(), cmHdr.size());
        const bool s4 = lib.saveBankFile(tmpDir.string(), "jv880_synth", "JVTest.syx", jvHdr.data(), jvHdr.size());
        const bool sClamp = lib.saveBankFile(tmpDir.string(), "abyssmind_synth", "../../Escape.syx", dmHdr.data(), dmHdr.size());

        bool foundDm = false, foundD50 = false, foundCm = false, foundJv = false, clampedInside = false;
        std::vector<std::uint8_t> readBack;
        for (const auto& it : lib.getItems())
        {
            if (it.name == "DMTest" && it.engineKind == "abyssmind_synth") foundDm = lib.readCatalogBankBytes(it.id, readBack) && readBack.size() == dmHdr.size();
            if (it.name == "D50Test" && it.engineKind == "la50_synth") foundD50 = true;
            if (it.name == "CM32Test" && it.engineKind == "cm32_synth") foundCm = true;
            if (it.name == "JVTest" && it.engineKind == "jv880_synth") foundJv = true;
            if (it.name == "Escape" && fs::exists(tmpDir / "Banks" / "AbyssMind" / "Escape.syx", ec)) clampedInside = true;
        }
        const bool noRootEscape = !fs::exists(tmpDir / "Escape.syx", ec);
        fs::remove_all(tmpDir, ec);
        check(s1 && s2 && s3 && s4 && sClamp && foundDm && foundD50 && foundCm && foundJv && clampedInside && noRootEscape,
              "T8: McxLibraryService saves, scans recursively and classifies SysEx banks for all engines safely");
    }
    abdmcx::test::runAbyssMindFxAndSeqTests(check);
    std::printf("AbyssMind Tests: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
