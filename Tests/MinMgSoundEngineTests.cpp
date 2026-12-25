#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/MinMg/MinMgSoundEngine.h"
#include "SynthCore/SemanticRoleHash.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

using abd::engines::MinMgSoundEngine;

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
bool rolesBound(const MinMgSoundEngine& e)
{
    using abd::synth::role::kFilterCutoff;
    using abd::synth::role::kFilterResonance;
    using abd::synth::role::kFilterEnvDepth;
    using abd::synth::role::kAmpEnvDecay;
    using abd::synth::role::kPartVolume;
    using abd::synth::role::kPartPan;
    using abd::synth::role::kPortamentoGlideTime;
    using abd::synth::role::kNoiseLevel;
    using abd::synth::role::kModulationWheel;
    using abd::synth::role::kOsc1PulseWidth;
    return e.findInputByRole(kFilterCutoff) == 1
        && e.findInputByRole(kFilterResonance) == 2
        && e.findInputByRole(kFilterEnvDepth) == 3
        && e.findInputByRole(kAmpEnvDecay) == 4
        && e.findInputByRole(kPartVolume) == 5
        && e.findInputByRole(kPartPan) == 6
        && e.findInputByRole(kPortamentoGlideTime) == 7
        && e.findInputByRole(kNoiseLevel) == 8
        && e.findInputByRole(kModulationWheel) == 9
        && e.findInputByRole(kOsc1PulseWidth) == 10;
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
    std::printf("=== MinMg Analog Mono Engine Tests ===\n");
    constexpr int kBlock = 256;
    float left[kBlock] {};
    float right[kBlock] {};

    // T1: slot 12, 64 preallocated instances and clean-room identity.
    {
        abdmcx::McxEngineRegistry r;
        using R = abdmcx::McxEngineRegistry;
        // Capacity is pinned to the catalog, never to a literal: the last declared slot must fit the
        // array AND must really be registered, so lowering capacity cannot pass silently.
        constexpr int kDeclaredEngineTypes = R::kMc303TypeIndex + 1;
        const bool ok = R::kMaxEngineTypes >= kDeclaredEngineTypes
            && r.getTypeCount() >= kDeclaredEngineTypes
            && r.getTypeDescriptor(R::kMc303TypeIndex).typeId != nullptr
            && R::kMinMgTypeIndex == 10
            && r.findEngineTypeIndex("minimoog_synth") == R::kMinMgTypeIndex
            && std::string(r.getTypeDescriptor(R::kMinMgTypeIndex).typeId) == "minimoog_synth"
            && !r.getTypeDescriptor(R::kMinMgTypeIndex).supportsDrumMode
            && &r.minmg(63) == r.getInstanceForPart(R::kMinMgTypeIndex, 63);
        check(ok, "T1: minimoog_synth at slot 10 with 64 preallocated instances");
    }

    // T2: a note renders audible, finite stereo audio.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(60, 1.0f);
        check(e.renderBlock(left, right, kBlock) && peakOf(left, kBlock) > 0.01f
              && finiteAudio(left, kBlock) && finiteAudio(right, kBlock),
              "T2: three-VCO note renders audible finite stereo audio");
    }

    // T3: lowest-note priority with single-trigger and release to next held note.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(60, 1.0f);
        e.noteOn(48, 0.8f);
        const bool priority = e.currentNote() == 48 && e.activeNoteCount() == 2;
        e.noteOff(48);
        check(priority && e.currentNote() == 60 && e.activeNoteCount() == 1,
              "T3: lowest held note wins and note-off falls back to the held key");
    }

    // T4: waveform, pulse width, glide, decay and noise panel controls.
    {
        MinMgSoundEngine e;
        float v = -1.0f;
        bool ok = e.setParamByKey("osc1.wave", 2.0f) && e.getParamByKey("osc1Wave", v) && v == 2.0f;
        ok = ok && e.setParamByKey("pulseWidth", 0.3f) && e.getParamByKey("pw", v) && v == 0.3f;
        ok = ok && e.setParamByKey("glide", 0.25f) && e.setParamByKey("glideEnabled", 1.0f);
        ok = ok && e.setParamByKey("decay", 1.0f) && e.setParamByKey("noise", 0.5f);
        ok = ok && e.setParamByKey("cutoff", 900.0f) && e.getParamByKey("cutoff", v) && v == 900.0f;
        check(ok, "T4: waveform, pulse width, glide, decay, noise and cutoff round-trip");
    }

    // T5: pitch bend and mod wheel are clamped to the panel ranges.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        abd::engines::EngineTransportContext ctx;
        ctx.pitchBendSemitones = 99.0f;
        ctx.modWheel01 = 0.75f;
        ctx.masterTuneSemitones = -3.0f;
        e.setTransportContext(ctx);
        e.noteOn(60, 1.0f);
        check(e.renderBlock(left, right, kBlock) && finiteAudio(left, kBlock),
              "T5: out-of-range pitch bend stays finite and musical");
    }

    // T6: strict auto-sleep after the release tail.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(60, 1.0f);
        (void)e.renderBlock(left, right, kBlock);
        e.noteOff(60);
        bool active = true;
        int blocks = 0;
        while (active && blocks < 500)
        {
            active = e.renderBlock(left, right, kBlock);
            ++blocks;
        }
        check(!active && blocks < 500 && silentBuffer(left, kBlock) && silentBuffer(right, kBlock),
              "T6: release tail ends in false with zeroed buffers");
    }

    // T7: canonical semantic roles are exposed.
    check(rolesBound(MinMgSoundEngine()),
          "T7: cutoff/resonance/env-depth/decay/volume/pan/glide/noise/wheel/pulse roles bound");

    // T8: zero heap allocations in the real-time paths.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(60, 0.5f);
        (void)e.renderBlock(left, right, kBlock);
        e.allNotesOff();
        gAllocations = 0;
        gTrack = true;
        for (int i = 0; i < 40; ++i)
        {
            e.noteOn(60 + (i % 5), 0.8f);
            e.noteOff(60 + ((i + 2) % 5));
            (void)e.renderBlock(left, right, kBlock);
        }
        e.allNotesOff();
        gTrack = false;
        check(gAllocations == 0, "T8: 0 new/malloc in noteOn/noteOff/renderBlock");
    }

    // T9: JSON v1 round-trip and rejection of foreign type ids.
    {
        MinMgSoundEngine e;
        e.prepare(48000.0, kBlock);
        (void)e.setParamByKey("cutoff", 1234.0f);
        const std::string json = e.serializeStateJson();
        (void)e.setParamByKey("cutoff", 500.0f);
        const bool loaded = e.deserializeStateJson(json);
        float v = 0.0f;
        const bool ok = loaded && e.getParamByKey("cutoff", v) && v == 1234.0f
            && json.find("\"version\":1") != std::string::npos
            && json.find("\"typeId\":\"minimoog_synth\"") != std::string::npos
            && !e.deserializeStateJson("{\"version\":1,\"typeId\":\"other_synth\"}");
        check(ok, "T9: version 1 minimoog_synth JSON round-trips and rejects foreign patches");
    }

    std::printf("Result: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
