#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/TrDrums/Tr808SoundEngine.h"
#include "SynthCore/SemanticRoleHash.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

using abd::engines::Tr808SoundEngine;
using abd::synth::role::kAmpEnvDecay;
using abd::synth::role::kFilterCutoff;
using abd::synth::role::kPartPan;
using abd::synth::role::kPartVolume;

namespace
{
int gPassed = 0;
int gFailed = 0;
std::size_t gAllocations = 0;
bool gTrackAllocations = false;

void check(bool condition, const char* message)
{
    if (condition) { ++gPassed; std::printf("  [PASS] %s\n", message); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", message); }
}

bool finiteAudio(const float* buffer, int count)
{
    return std::all_of(buffer, buffer + count, [](float v) { return std::isfinite(v); });
}

float peakOf(const float* buffer, int count)
{
    float peak = 0.0f;
    for (int i = 0; i < count; ++i) peak = std::max(peak, std::fabs(buffer[i]));
    return peak;
}

bool identical(const float* a, const float* b, int count)
{
    for (int i = 0; i < count; ++i) if (a[i] != b[i]) return false;
    return true;
}
} // namespace

// Global counter proves noteOn/noteOff/renderBlock never allocate on the audio thread.
void* operator new(std::size_t size)
{
    if (gTrackAllocations) ++gAllocations;
    if (void* ptr = std::malloc(size == 0 ? 1 : size)) return ptr;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

int main()
{
    std::printf("=== TR-808 Procedural Engine Tests (Phase 1) ===\n");
    constexpr int kBlock = 256;
    float left[kBlock] {};
    float right[kBlock] {};

    // T1: registry capacity and the reserved type index 9.
    {
        using R = abdmcx::McxEngineRegistry;
        abdmcx::McxEngineRegistry registry;
        const auto desc = registry.getTypeDescriptor(R::kTr808TypeIndex);
        // Capacity is pinned to the catalog, never to a literal: the last declared slot must fit the
        // array AND must really be registered, so lowering capacity cannot pass silently.
        constexpr int kDeclaredEngineTypes = R::kMc303TypeIndex + 1;
        bool ok = R::kMaxEngineTypes >= kDeclaredEngineTypes
            && registry.getTypeCount() >= kDeclaredEngineTypes
            && registry.getTypeDescriptor(R::kMc303TypeIndex).typeId != nullptr
            && R::kTr808TypeIndex == 50
            && registry.findEngineTypeIndex("tr808_synth") == R::kTr808TypeIndex
            && desc.typeId != nullptr && std::strcmp(desc.typeId, "tr808_synth") == 0
            && desc.supportsDrumMode && !desc.supportsBankArchives
            && &registry.tr808(63) == registry.getInstanceForPart(R::kTr808TypeIndex, 63);
        check(ok, "T1: capacity holds every declared catalog slot; TR-808 at index 50 with 64 instances");
    }

    // T2: GM 36 Bass Drum produces finite, audible stereo audio.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        engine.noteOn(36, 1.0f, 0.0f);
        const bool active = engine.renderBlock(left, right, kBlock);
        const float peak = peakOf(left, kBlock);
        check(active && peak > 0.01f && peak <= 1.0f && finiteAudio(left, kBlock)
              && finiteAudio(right, kBlock), "T2: GM 36 triggers an audible finite bass drum");
    }

    // T3: GM 38 Snare Drum mixes tonal body with deterministic filtered noise.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        engine.noteOn(38, 1.0f, 0.0f);
        const bool active = engine.renderBlock(left, right, kBlock);
        check(active && peakOf(left, kBlock) > 0.01f && finiteAudio(left, kBlock),
              "T3: GM 38 triggers an audible finite snare drum");
    }

    // T4: strict auto-sleep once every voice falls below -96 dB.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        engine.noteOn(36, 1.0f, 0.0f);
        engine.noteOn(38, 1.0f, 0.0f);
        bool active = true;
        int blocks = 0;
        while (active && blocks < 400)
        {
            active = engine.renderBlock(left, right, kBlock);
            ++blocks;
        }
        const bool silent = peakOf(left, kBlock) == 0.0f && peakOf(right, kBlock) == 0.0f;
        check(!active && blocks < 400 && silent, "T4: renderBlock returns false and zeroes buffers at rest");
    }

    // T5: zero dynamic allocations across noteOn, noteOff and renderBlock.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        engine.noteOn(36, 1.0f, 0.0f); // warm up lazy math plumbing before counting
        (void)engine.renderBlock(left, right, kBlock);
        engine.allNotesOff();

        gAllocations = 0;
        gTrackAllocations = true;
        for (int i = 0; i < 50; ++i)
        {
            engine.noteOn(36, 0.8f, 0.2f);
            engine.noteOn(38, 0.7f, 0.0f);
            engine.noteOff(36);
            (void)engine.renderBlock(left, right, kBlock);
        }
        engine.allNotesOff();
        gTrackAllocations = false;
        check(gAllocations == 0, "T5: 0 heap allocations in the real-time path");
    }

    // T6: deterministic Xorshift32 seeding gives bit-identical renders.
    {
        Tr808SoundEngine a;
        Tr808SoundEngine b;
        a.prepare(48000.0, kBlock);
        b.prepare(48000.0, kBlock);
        float leftB[kBlock] {};
        float rightB[kBlock] {};
        a.noteOn(38, 1.0f, 0.0f);
        b.noteOn(38, 1.0f, 0.0f);
        (void)a.renderBlock(left, right, kBlock);
        (void)b.renderBlock(leftB, rightB, kBlock);
        check(identical(left, leftB, kBlock) && identical(right, rightB, kBlock),
              "T6: identical triggers render bit-identical samples");
    }

    // T7: canonical semantic roles are exposed and modulation reaches the DSP.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        bool ok = engine.findInputByRole(kFilterCutoff) == 1
            && engine.findInputByRole(kAmpEnvDecay) == 2
            && engine.findInputByRole(kPartVolume) == 3
            && engine.findInputByRole(kPartPan) == 4;
        float baseline[kBlock] {};
        engine.noteOn(36, 1.0f, 0.0f);
        (void)engine.renderBlock(baseline, right, kBlock);
        engine.allNotesOff();

        float controls[5] {};
        controls[3] = -1.0f; // PartVolume offset -> minimum master gain
        engine.setControlInputs(controls, 5);
        engine.noteOn(36, 1.0f, 0.0f);
        (void)engine.renderBlock(left, right, kBlock);
        ok = ok && peakOf(left, kBlock) < peakOf(baseline, kBlock) * 0.5f;
        check(ok, "T7: four canonical roles bound; PartVolume modulation attenuates output");
    }

    // T8: JSON state round-trip, version/typeId and hostile input rejection.
    {
        Tr808SoundEngine engine;
        engine.prepare(48000.0, kBlock);
        (void)engine.setParamByKey("bdTune", 3.5f);
        (void)engine.setParamByKey("snappy", 0.25f);
        const std::string json = engine.serializeStateJson();
        bool ok = json.find("\"version\":1") != std::string::npos
            && json.find("\"typeId\":\"tr808_synth\"") != std::string::npos;

        Tr808SoundEngine restored;
        restored.prepare(48000.0, kBlock);
        ok = ok && restored.deserializeStateJson(json);
        float value = 0.0f;
        ok = ok && restored.getParamByKey("bdTune", value) && value == 3.5f;
        ok = ok && restored.getParamByKey("snappy", value) && value == 0.25f;
        ok = ok && !restored.deserializeStateJson("{\"version\":1,\"typeId\":\"other\"}");
        check(ok, "T8: version 1 / tr808_synth JSON round-trips and rejects foreign patches");
    }

    std::printf("TR-808 Tests: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed > 0 ? 1 : 0;
}
