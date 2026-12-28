#include "Core/McxBankManagerBridge.h"
#include "DSP/Core/McxEngine.h"
#include "DSP/Core/McxEngineRegistry.h"
#include "Hardware/McxHardwareBridge.h"
#include "DspCore/DspMoogLadder.h"
#include "DspEffects/DspVirusSaturation.h"
#include "SynthEngines/MikroVius/MikroViusSoundEngine.h"
#include "SynthEngines/MikroVius/MikroViusSysEx.h"
#include "SynthCore/GrooveArpeggiator.h"
#include "SynthCore/SemanticRoleHash.h"
#include "SynthCore/VirusArpPatterns.h"
#include "SynthCore/VirusSpectralWavetables.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <new>
#include <string>
#include <vector>

using abd::engines::MikroViusSoundEngine;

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

bool rolesBound(const MikroViusSoundEngine& e)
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
    std::printf("=== ABDMikroVius VA SoundEngine Tests ===\n");
    constexpr int kBlock = 256;
    std::vector<float> outL(kBlock, 0.0f);
    std::vector<float> outR(kBlock, 0.0f);

    MikroViusSoundEngine engine;
    engine.prepare(44100.0, kBlock);

    // 1. Descriptor & semantic control roles
    const auto desc = engine.getDescriptor();
    check(std::string(desc.typeId) == "mikrovius_synth", "typeId == mikrovius_synth");
    check(std::string(desc.displayName) == "ABDMikroVius VA", "displayName == ABDMikroVius VA");
    check(!desc.supportsDrumMode, "supportsDrumMode is false");
    check(rolesBound(engine), "all 12 semantic control input roles bound cleanly");

    // 2. Idle auto-sleep
    std::fill(outL.begin(), outL.end(), 0.0f);
    std::fill(outR.begin(), outR.end(), 0.0f);
    const bool idleRender = engine.renderBlock(outL.data(), outR.data(), kBlock);
    check(!idleRender && silentBuffer(outL.data(), kBlock) && silentBuffer(outR.data(), kBlock),
          "idle renderBlock returns false (0% CPU auto-sleep)");

    // 3. All 8 factory presets produce finite, non-silent stereo audio and auto-sleep after noteOff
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
        // Drain release + FX tail (long ambient pads/shimmer have ~7s release + tail)
        bool returnedToSleep = false;
        for (int b = 0; b < 4000; ++b)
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

    // 4. Zero heap allocations during RT audio thread calls across multiple block sizes
    engine.reset();
    engine.loadFactoryPreset(1); // HyperSaw Lead (unison + chorus + reverb)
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
    for (int sz : { 64, 128, 256, 333 })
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

    // 5. Configurable polyphony & unison
    engine.reset();
    engine.loadFactoryPreset(0);
    engine.setMaxVoices(4);
    check(engine.maxVoices() == 4, "setMaxVoices(4) updates configurable polyphony");
    for (int n = 48; n < 56; ++n)
        engine.noteOn(n, 0.8f);
    check(engine.core().activeVoiceCount() == 4, "polyphony capped at 4 voices when maxVoices==4");
    engine.reset();
    engine.setMaxVoices(16);
    engine.loadFactoryPreset(1); // 4-voice unison
    engine.noteOn(60, 0.9f);
    check(engine.core().activeVoiceCount() == 4, "4-voice unison spawns 4 voices cleanly");

    // 6. Param key access & JSON round-trip
    check(engine.setParamByKey("cutoff1", 77.0f), "setParamByKey(cutoff1) succeeds");
    float readCut = 0.0f;
    check(engine.getParamByKey("cutoff1", readCut) && std::fabs(readCut - 77.0f) < 0.01f,
          "getParamByKey(cutoff1) matches");
    check(engine.setParamByKey("shimmer_amount", 91.0f), "setParamByKey(shimmer_amount) succeeds");
    const std::string savedJson = engine.serializeStateJson();
    MikroViusSoundEngine restored;
    restored.prepare(44100.0, kBlock);
    check(restored.deserializeStateJson(savedJson), "deserializeStateJson succeeds");
    float restoredCut = 0.0f;
    float restoredShim = 0.0f;
    check(restored.getParamByKey("cutoff1", restoredCut) && std::fabs(restoredCut - 77.0f) < 0.01f
          && restored.getParamByKey("shimmer_amount", restoredShim) && std::fabs(restoredShim - 91.0f) < 0.01f,
          "JSON state round-trip preserves bytes and shimmer");
    check(savedJson.find("\"virusSyxHex\"") != std::string::npos,
          "serializeStateJson emits virusSyxHex payload");

    // 6b. virusSyxHex-only JSON deserialization
    const auto hexPos = savedJson.find("\"virusSyxHex\":\"");
    std::string hexOnlyJson;
    if (hexPos != std::string::npos)
    {
        const auto hexValStart = hexPos + 15;
        const auto hexValEnd = savedJson.find('"', hexValStart);
        hexOnlyJson = "{\"typeId\":\"mikrovius_synth\",\"presetName\":\"HexOnly\",\"virusSyxHex\":\""
                    + savedJson.substr(hexValStart, hexValEnd - hexValStart) + "\"}";
    }
    MikroViusSoundEngine hexRestored;
    hexRestored.prepare(44100.0, kBlock);
    float hexCut = 0.0f;
    check(!hexOnlyJson.empty() && hexRestored.deserializeStateJson(hexOnlyJson)
          && hexRestored.getParamByKey("cutoff1", hexCut) && std::fabs(hexCut - 77.0f) < 0.01f,
          "deserializeStateJson accepts virusSyxHex-only payload");

    // 7. Access Virus SysEx single-patch & bank round-trip
    auto syxSingle = abd::mikrovius::serializeSysExSingle(engine.patch(), 0x10, 0x01, 0x05);
    check(syxSingle.size() == abd::mikrovius::kVirusSysExSingleSize, "SysEx single patch is 267 bytes");
    abd::mikrovius::MikroViusPatch parsedSingle {};
    check(abd::mikrovius::parseSysExSingle(syxSingle.data(), syxSingle.size(), parsedSingle, true),
          "SysEx single patch parses with strict checksum");
    check(parsedSingle.bytes[abd::mikrovius::param::kCutoff1] == 77,
          "SysEx single round-trip preserves cutoff1 byte");

    std::vector<std::uint8_t> bankBlob;
    bankBlob.insert(bankBlob.end(), syxSingle.begin(), syxSingle.end());
    auto syx2 = abd::mikrovius::serializeSysExSingle(abd::mikrovius::getFactoryPreset(3), 0x10, 0x01, 0x06);
    bankBlob.insert(bankBlob.end(), syx2.begin(), syx2.end());
    std::vector<abd::mikrovius::MikroViusPatch> bankPatches;
    const std::size_t parsedCount = abd::mikrovius::parseSysExBank(bankBlob.data(), bankBlob.size(), bankPatches, true);
    check(parsedCount == 2 && bankPatches.size() == 2, "SysEx bank parser extracts 2 patches");
    check(restored.loadSysExPatch(syx2.data(), syx2.size(), true), "loadSysExPatch updates engine patch");

    // 8. McxEngineRegistry integration at kMikroViusTypeIndex == 14
    abdmcx::McxEngineRegistry registry;
    registry.prepare(44100.0, kBlock);
    const int idx = registry.findEngineTypeIndex("mikrovius_synth");
    check(idx == abdmcx::McxEngineRegistry::kMikroViusTypeIndex && idx == 14,
          "McxEngineRegistry registers mikrovius_synth at index 14");
    bool all64Valid = true;
    for (int part = 0; part < abdmcx::McxEngineRegistry::kNumParts; ++part)
    {
        auto* inst = registry.getInstanceForPart(idx, part);
        if (inst == nullptr || std::string(inst->getEngineTypeId()) != "mikrovius_synth")
        {
            all64Valid = false;
            break;
        }
    }
    check(all64Valid, "McxEngineRegistry provides valid mikrovius_synth instances for all 64 parts");

    // 9. Project / DAW state serialization round-trip via McxBankManagerBridge
    {
        auto srcEng = std::make_unique<abdmcx::McxEngine>();
        abdmcx::McxHardwareBridge srcHw(*srcEng);
        srcEng->prepare(44100.0);
        (void)srcEng->selectPartEngineType(2, abdmcx::McxEngineRegistry::kMikroViusTypeIndex);
        (void)srcEng->setPartEngineParamByKey(2, "cutoff1", 88.0f);
        (void)srcEng->setPartEngineParamByKey(2, "shimmer_amount", 67.0f);
        const std::string projJson = abdmcx::McxBankManagerBridge::serializeToJson(*srcEng, srcHw, "MikroViusProj");

        auto dstEng = std::make_unique<abdmcx::McxEngine>();
        abdmcx::McxHardwareBridge dstHw(*dstEng);
        dstEng->prepare(44100.0);
        const bool okProj = abdmcx::McxBankManagerBridge::deserializeFromJson(*dstEng, dstHw, projJson);
        float dstCut = 0.0f;
        float dstShim = 0.0f;
        const bool gotCut = dstEng->getPartEngineParamByKey(2, "cutoff1", dstCut);
        const bool gotShim = dstEng->getPartEngineParamByKey(2, "shimmer_amount", dstShim);
        check(okProj
              && dstEng->getPartEngineTypeIndex(2) == abdmcx::McxEngineRegistry::kMikroViusTypeIndex
              && gotCut && std::fabs(dstCut - 88.0f) < 0.01f
              && gotShim && std::fabs(dstShim - 67.0f) < 0.01f,
              "McxBankManagerBridge project JSON preserves mikrovius_synth part and patch state");
    }

    // 10. Extracted Access Virus C 6v6 ROM factory bank (.syx) strict checksum + RT render
    {
        const char* bankPath = "D:/desarrollos/ABDSynths/_RESOURCES/access/ExtractedBanks/VirusC_6v6/VirusC_Bank_C.syx";
        std::ifstream ifs(bankPath, std::ios::binary | std::ios::ate);
        const bool opened = ifs.is_open();
        std::vector<std::uint8_t> raw;
        if (opened)
        {
            const auto sz = static_cast<std::size_t>(ifs.tellg());
            ifs.seekg(0);
            raw.resize(sz);
            ifs.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(sz));
        }

        std::vector<abd::mikrovius::MikroViusPatch> patches;
        const std::size_t parsed = opened
            ? abd::mikrovius::parseSysExBank(raw.data(), raw.size(), patches, true)
            : 0;
        const std::string p0Name = (!patches.empty()) ? patches[0].getName() : std::string{};

        float romPeak = 0.0f;
        bool romFinite = false;
        gAllocations = 0;
        if (!patches.empty())
        {
            MikroViusSoundEngine romEng;
            romEng.prepare(44100.0, 256);
            romEng.core().loadPatch(patches[0]);

            std::vector<float> outL(512, 0.0f);
            std::vector<float> outR(512, 0.0f);
            gTrack = true;
            romEng.noteOn(60, 0.9f);
            (void)romEng.renderBlock(outL.data(), outR.data(), 512);
            romEng.noteOff(60);
            gTrack = false;

            romPeak = std::max(peakOf(outL.data(), 512), peakOf(outR.data(), 512));
            romFinite = finiteAudio(outL.data(), 512) && finiteAudio(outR.data(), 512);
        }

        if (!opened)
        {
            std::printf("  [SKIP] VirusC_Bank_C.syx not present on this machine (local-only bank)\n");
        }
        else
        {
            check(opened && parsed == 128 && p0Name == "AutoBendBC" && romFinite && romPeak > 1e-4f && gAllocations == 0,
                  "Extracted VirusC_Bank_C.syx loads 128 strict-checksum patches and renders 0-alloc audio");
        }
    }

    // 11. ROM-extracted ABDShared VirusSpectralWavetables & DspVirusSaturation canonical contracts
    {
        bool wavesValid = true;
        for (int wi = 0; wi < abd::synth::VirusSpectralWavetables::kWaveCount; ++wi)
        {
            double sum = 0.0;
            double sumSq = 0.0;
            for (int i = 0; i < abd::synth::VirusSpectralWavetables::kSamples; ++i)
            {
                const float ph = static_cast<float>(i) / static_cast<float>(abd::synth::VirusSpectralWavetables::kSamples);
                const float s = abd::synth::VirusSpectralWavetables::sampleLinear(wi, ph);
                if (!std::isfinite(s) || std::fabs(s) > 1.01f)
                    wavesValid = false;
                sum += static_cast<double>(s);
                sumSq += static_cast<double>(s) * static_cast<double>(s);
            }
            const double dc = std::fabs(sum / static_cast<double>(abd::synth::VirusSpectralWavetables::kSamples));
            const double rms = std::sqrt(sumSq / static_cast<double>(abd::synth::VirusSpectralWavetables::kSamples));
            if (dc >= 0.02 || rms <= 0.05)
                wavesValid = false;
        }
        const float wave0Quarter = std::fabs(abd::synth::VirusSpectralWavetables::sampleLinear(0, 0.25f));
        check(wavesValid && wave0Quarter > 0.95f,
              "VirusSpectralWavetables validates all 64 ROM waves (finite, low DC, non-zero RMS, sine wave0)");

        bool satValid = true;
        for (int c = 0; c < 4; ++c)
        {
            const auto curve = static_cast<abd::dsp::DspVirusSaturation::Curve>(c);
            const float z = abd::dsp::DspVirusSaturation::processSample(0.0f, curve);
            const float hiP = abd::dsp::DspVirusSaturation::processSample(4.0f, curve);
            const float hiN = abd::dsp::DspVirusSaturation::processSample(-4.0f, curve);
            const float pos = abd::dsp::DspVirusSaturation::processSample(0.8f, curve, 1.5f);
            const float neg = abd::dsp::DspVirusSaturation::processSample(-0.8f, curve, 1.5f);
            if (std::fabs(z) >= 1e-5f || !std::isfinite(hiP) || !std::isfinite(hiN)
                || std::fabs(hiP) > 2.0f || std::fabs(hiN) > 2.0f || std::fabs(pos + neg) <= 0.02f)
                satValid = false;
        }
        check(satValid,
              "DspVirusSaturation validates all 4 ROM curves (zero-crossing, bounded drive, asymmetry)");
    }

    // 12. 64 ROM VirusArpPatterns in GrooveArpeggiator, Analog 1P-4P MoogLadderVCF & 12 saturation modes
    {
        bool allPatLoaded = true;
        for (int p = 0; p < abd::synth::VirusArpPatterns::kPatternCount; ++p)
        {
            const auto v = abd::synth::VirusArpPatterns::getPattern(p);
            if (v.steps == nullptr || v.stepCount <= 0 || v.totalSixteenths <= 0)
                allPatLoaded = false;
        }

        abd::synth::GrooveArpeggiator arp;
        arp.prepare(44100.0);
        arp.setEnabled(true);
        arp.setTempoBPM(120.0f);
        arp.loadVirusPattern(53); // 64-step Virus C pattern
        const int len53 = arp.getPatternLength();
        arp.loadVirusPattern(0);

        int emittedNotes = 0;
        arp.noteOn(60, 0.9f);
        arp.noteOn(64, 0.9f);
        gAllocations = 0;
        gTrack = true;
        arp.generate(4096, [&](const abd::synth::Arpeggiator::NoteEvent& ev) noexcept {
            if (ev.isNoteOn)
                ++emittedNotes;
        });
        gTrack = false;
        check(allPatLoaded && len53 == 64 && emittedNotes > 0 && gAllocations == 0,
              "VirusArpPatterns loads all 64 ROM patterns into GrooveArpeggiator with 0 RT allocations");

        // Analog 1P..4P distinct slopes & stable 4P self-oscillation at resonance = 1.0
        bool ladderValid = true;
        std::array<float, 4> poleRms {};
        for (int pm = 0; pm < 4; ++pm)
        {
            abd::dsp::MoogLadderVCF l;
            l.prepare(44100.0);
            l.setPoleMode(pm);
            l.setSubMode(0);
            l.setCutoff(900.0f);
            l.setResonance(0.75f);
            double e = 0.0;
            for (int n = 0; n < 512; ++n)
            {
                const float in = (n % 32 < 16) ? 0.5f : -0.5f;
                const float y = l.process(in);
                if (!std::isfinite(y))
                    ladderValid = false;
                e += static_cast<double>(y) * static_cast<double>(y);
            }
            poleRms[static_cast<std::size_t>(pm)] = static_cast<float>(std::sqrt(e / 512.0));
        }

        abd::dsp::MoogLadderVCF oscLadder;
        oscLadder.prepare(44100.0);
        oscLadder.setPoleMode(0);
        oscLadder.setSubMode(0);
        oscLadder.setCutoff(1000.0f);
        oscLadder.setResonance(1.0f);
        float oscTailPeak = 0.0f;
        for (int n = 0; n < 4096; ++n)
        {
            const float in = (n == 0) ? 0.25f : 0.0f;
            const float y = oscLadder.process(in);
            if (!std::isfinite(y) || std::fabs(y) > 4.0f)
                ladderValid = false;
            if (n >= 2048)
                oscTailPeak = std::max(oscTailPeak, std::fabs(y));
        }
        const bool slopesDiffer = std::fabs(poleRms[2] - poleRms[0]) > 0.01f
                               && std::fabs(poleRms[1] - poleRms[3]) > 0.005f;
        check(ladderValid && slopesDiffer && oscTailPeak > 0.02f && oscTailPeak < 2.0f,
              "MoogLadderVCF Analog 1P-4P slopes differ and 4P self-oscillates stably at resonance=1.0");

        // All 12 saturation modes finite and non-trivial
        bool modesValid = true;
        abd::dsp::DspVirusSaturation::State st;
        for (int m = 0; m <= 11; ++m)
        {
            st.reset();
            float pk = 0.0f;
            for (int n = 0; n < 64; ++n)
            {
                const float x = 0.7f * std::sin(0.25f * static_cast<float>(n));
                const float y = abd::dsp::DspVirusSaturation::processModeSample(
                    x, static_cast<abd::dsp::DspVirusSaturation::Mode>(m), 1.8f, st, false);
                if (!std::isfinite(y) || std::fabs(y) > 2.5f)
                    modesValid = false;
                pk = std::max(pk, std::fabs(y));
            }
            if (pk < 0.05f)
                modesValid = false;
        }
        check(modesValid,
              "DspVirusSaturation processes all 12 Virus modes safely with non-trivial output");
    }

    // 13. Integrated Arpeggiator + Punch/AnalogBoost/ModDelay/MasterSat/Vocoder RT verification
    {
        MikroViusSoundEngine arpEng;
        arpEng.prepare(44100.0, 256);
        (void)arpEng.setParamByKey("arp_mode", 1.0f);
        (void)arpEng.setParamByKey("arp_pattern", 0.0f);
        (void)arpEng.setParamByKey("arp_octaves", 1.0f);

        std::vector<float> outL(512, 0.0f);
        std::vector<float> outR(512, 0.0f);
        float arpPeak = 0.0f;
        bool arpFinite = true;
        gAllocations = 0;
        gTrack = true;
        arpEng.noteOn(60, 0.9f);
        arpEng.noteOn(64, 0.9f);
        arpEng.noteOn(67, 0.9f);
        for (int b = 0; b < 16; ++b)
        {
            if (arpEng.renderBlock(outL.data(), outR.data(), 512))
            {
                arpPeak = std::max(arpPeak, std::max(peakOf(outL.data(), 512), peakOf(outR.data(), 512)));
                arpFinite = arpFinite && finiteAudio(outL.data(), 512) && finiteAudio(outR.data(), 512);
            }
        }
        arpEng.allNotesOff();
        gTrack = false;
        check(arpFinite && arpPeak > 1e-4f && gAllocations == 0,
              "MikroViusCore integrates GrooveArpeggiator with 64 ROM patterns at 0 RT allocations");

        MikroViusSoundEngine fxEng;
        fxEng.prepare(44100.0, 256);
        (void)fxEng.setParamByKey("analog_boost", 100.0f);
        (void)fxEng.setParamByKey("analog_boost_tune", 32.0f);
        (void)fxEng.setParamByKey("punch", 110.0f);
        (void)fxEng.setParamByKey("fx_mode", 1.0f);
        (void)fxEng.setParamByKey("fx_send", 90.0f);
        (void)fxEng.setParamByKey("delay_depth", 80.0f);
        (void)fxEng.setParamByKey("dist_type", 6.0f);
        (void)fxEng.setParamByKey("dist_intensity", 90.0f);
        (void)fxEng.setParamByKey("vocoder_mode", 1.0f);

        float fxPeak = 0.0f;
        bool fxFinite = true;
        gAllocations = 0;
        gTrack = true;
        fxEng.noteOn(48, 1.0f);
        for (int b = 0; b < 4; ++b)
        {
            (void)fxEng.renderBlock(outL.data(), outR.data(), 256);
            fxPeak = std::max(fxPeak, std::max(peakOf(outL.data(), 256), peakOf(outR.data(), 256)));
            fxFinite = fxFinite && finiteAudio(outL.data(), 256) && finiteAudio(outR.data(), 256);
        }
        fxEng.noteOff(48);
        gTrack = false;
        check(fxFinite && fxPeak > 1e-4f && gAllocations == 0,
              "AnalogBoost + Punch + ModDelay + ShaperDist + 32-band Vocoder render valid 0-alloc audio");
    }

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
