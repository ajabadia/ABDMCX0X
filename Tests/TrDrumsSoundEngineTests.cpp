#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/TrDrums/Tr808SoundEngine.h"
#include "SynthEngines/TrDrums/Tr909SoundEngine.h"
#include "SynthEngines/TrDrums/TrDigitalSoundEngine.h"
#include "SynthCore/SemanticRoleHash.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

using abd::engines::Tr808SoundEngine;
using abd::engines::Tr909SoundEngine;
using abd::engines::TrDigitalSoundEngine;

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
bool rolesBound(const abd::engines::ISoundEngine& e)
{
    return e.findInputByRole(abd::synth::role::kFilterCutoff) == 1
        && e.findInputByRole(abd::synth::role::kAmpEnvDecay) == 2
        && e.findInputByRole(abd::synth::role::kPartVolume) == 3
        && e.findInputByRole(abd::synth::role::kPartPan) == 4;
}
} // namespace

// Global counter proves the three real-time paths never allocate.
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
    std::printf("=== TR Series Sound Engine Tests (808 / 909 / Digital) ===\n");
    constexpr int kBlock = 256;
    float left[kBlock] {};
    float right[kBlock] {};

    // T1: registry slots, identities, drum mode and 64 preallocated instances.
    {
        abdmcx::McxEngineRegistry r;
        using R = abdmcx::McxEngineRegistry;
        // Capacity is pinned to the catalog, never to a literal: the last declared slot must fit the
        // array AND must really be registered, so lowering capacity cannot pass silently.
        constexpr int kDeclaredEngineTypes = R::kMc303TypeIndex + 1;
        const bool ok = R::kMaxEngineTypes >= kDeclaredEngineTypes
            && r.getTypeCount() >= kDeclaredEngineTypes
            && r.getTypeDescriptor(R::kMc303TypeIndex).typeId != nullptr
            && R::kTr808TypeIndex == 50
            && R::kTr909TypeIndex == 51 && R::kTrDigitalTypeIndex == 52
            && r.findEngineTypeIndex("tr808_synth") == R::kTr808TypeIndex
            && r.findEngineTypeIndex("tr909_synth") == R::kTr909TypeIndex
            && r.findEngineTypeIndex("tr_digital_synth") == R::kTrDigitalTypeIndex
            && std::strcmp(r.getTypeDescriptor(R::kTr909TypeIndex).typeId, "tr909_synth") == 0
            && std::strcmp(r.getTypeDescriptor(R::kTrDigitalTypeIndex).typeId, "tr_digital_synth") == 0
            && r.getTypeDescriptor(R::kTr909TypeIndex).supportsDrumMode
            && r.getTypeDescriptor(R::kTrDigitalTypeIndex).supportsDrumMode
            && &r.tr909(63) == r.getInstanceForPart(R::kTr909TypeIndex, 63)
            && &r.trDigital(63) == r.getInstanceForPart(R::kTrDigitalTypeIndex, 63);
        check(ok, "T1: capacity holds every declared catalog slot; 808/909/Digital at 50/51/52 with 64 instances each");
    }

    // T2: TR-808 and TR-909 bass drums are audible and finite.
    {
        Tr808SoundEngine e808;
        Tr909SoundEngine e909;
        e808.prepare(48000.0, kBlock);
        e909.prepare(48000.0, kBlock);
        e808.noteOn(36, 1.0f);
        e909.noteOn(36, 1.0f);
        const bool a = e808.renderBlock(left, right, kBlock);
        const float p808 = peakOf(left, kBlock);
        std::fill_n(left, kBlock, 0.0f);
        const bool b = e909.renderBlock(left, right, kBlock);
        const float p909 = peakOf(left, kBlock);
        check(a && b && p808 > 0.01f && p909 > 0.01f
              && finiteAudio(left, kBlock) && finiteAudio(right, kBlock),
              "T2: GM36 renders audible finite BD on 808 and punchy 909");
    }

    // T3: TR-909 snare mixes tone, noise and the initial click.
    {
        Tr909SoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(38, 1.0f, 0.2f);
        check(e.renderBlock(left, right, kBlock) && peakOf(left, kBlock) > 0.01f
              && finiteAudio(left, kBlock), "T3: GM38 renders audible punchy 909 snare");
    }

    // T4: machine selector and 626-only per-pad tuning with +/- 7 semitones clamp.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        float value = -99.0f;
        bool ok = e.getParamByKey("machineModel", value) && value == 0.0f && e.isAccentMachine();
        ok = ok && e.setParamByKey("machine", 3.0f) && e.isAccentMachine() == false;
        ok = ok && e.getParamByKey("machineModel", value) && value == 3.0f;
        ok = ok && e.setParamByKey("padTune0", 5.0f) && e.getParamByKey("pad0.tune", value) && value == 5.0f;
        ok = ok && e.setParamByKey("padTune0", 99.0f) && e.getParamByKey("padTune0", value) && value == 7.0f;
        ok = ok && e.setParamByKey("machine", 0.0f) && e.isAccentMachine()
               && e.getParamByKey("padTune0", value) && value == 0.0f;
        check(ok, "T4: machineModel 0..3, accent mode and 626 per-pad tuning clamp");
    }

    // T5: accent (707) and continuous velocity (626) produce different levels.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.setParamByKey("machine", 0.0f);
        e.noteOn(36, 0.5f, 0.0f);
        (void)e.renderBlock(left, right, kBlock);
        const float soft = peakOf(left, kBlock);
        e.allNotesOff();
        e.noteOn(36, 0.5f, 1.0f);
        (void)e.renderBlock(left, right, kBlock);
        const float accented = peakOf(left, kBlock);
        e.allNotesOff();
        e.setParamByKey("machine", 3.0f);
        e.noteOn(36, 0.25f, 0.0f);
        (void)e.renderBlock(left, right, kBlock);
        const float lowVel = peakOf(left, kBlock);
        e.allNotesOff();
        e.noteOn(36, 1.0f, 0.0f);
        (void)e.renderBlock(left, right, kBlock);
        const float highVel = peakOf(left, kBlock);
        check(accented > soft && highVel > lowVel,
              "T5: 707 accent boosts level and 626 velocity scales continuously");
    }

    // T6: open/closed hi-hat share a mute group.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.noteOn(46, 1.0f);
        const bool openActive = e.activeVoiceCount() == 1;
        e.noteOn(42, 1.0f);
        check(openActive && e.activeVoiceCount() == 1,
              "T6: triggering closed hat cancels the ringing open hat voice");
    }

    // T7: strict auto-sleep of all three engines.
    {
        bool ok = true;
        for (int engine = 0; engine < 3; ++engine)
        {
            Tr808SoundEngine a; Tr909SoundEngine b; TrDigitalSoundEngine c;
            a.prepare(48000.0, kBlock); b.prepare(48000.0, kBlock); c.prepare(48000.0, kBlock);
            a.noteOn(36, 1.0f); b.noteOn(38, 1.0f); c.noteOn(42, 1.0f);
            bool active = true;
            int blocks = 0;
            while (active && blocks < 500)
            {
                if (engine == 0) active = a.renderBlock(left, right, kBlock);
                else if (engine == 1) active = b.renderBlock(left, right, kBlock);
                else active = c.renderBlock(left, right, kBlock);
                ++blocks;
            }
            ok = ok && !active && blocks < 500 && silentBuffer(left, kBlock) && silentBuffer(right, kBlock);
        }
        check(ok, "T7: all engines return false and zero buffers below -96 dB");
    }

    // T8: canonical semantic roles are exposed by every engine.
    check(rolesBound(Tr808SoundEngine()) && rolesBound(Tr909SoundEngine())
          && rolesBound(TrDigitalSoundEngine()),
          "T8: kFilterCutoff/kAmpEnvDecay/kPartVolume/kPartPan bound in all engines");

    // T9: zero heap allocations in noteOn/noteOff/renderBlock of all engines.
    {
        Tr808SoundEngine a; Tr909SoundEngine b; TrDigitalSoundEngine c;
        a.prepare(48000.0, kBlock); b.prepare(48000.0, kBlock); c.prepare(48000.0, kBlock);
        a.noteOn(36, 0.5f); b.noteOn(36, 0.5f); c.noteOn(36, 0.5f);
        (void)a.renderBlock(left, right, kBlock);
        (void)b.renderBlock(left, right, kBlock);
        (void)c.renderBlock(left, right, kBlock);
        a.allNotesOff(); b.allNotesOff(); c.allNotesOff();
        gAllocations = 0;
        gTrack = true;
        for (int i = 0; i < 40; ++i)
        {
            a.noteOn(36, 0.8f); a.noteOn(38, 0.7f); a.noteOff(36);
            b.noteOn(36, 0.8f); b.noteOn(38, 0.7f); b.noteOff(38);
            c.noteOn(42, 0.8f); c.noteOn(46, 0.6f); c.noteOff(42);
            (void)a.renderBlock(left, right, kBlock);
            (void)b.renderBlock(left, right, kBlock);
            (void)c.renderBlock(left, right, kBlock);
        }
        a.allNotesOff(); b.allNotesOff(); c.allNotesOff();
        gTrack = false;
        check(gAllocations == 0, "T9: 0 new/malloc in the real-time paths of all engines");
    }

    // T10: JSON v1 with the right typeId round-trips and rejects foreign patches.
    {
        bool ok = true;
        Tr808SoundEngine a; Tr909SoundEngine b; TrDigitalSoundEngine c;
        a.prepare(48000.0, kBlock); b.prepare(48000.0, kBlock); c.prepare(48000.0, kBlock);
        (void)a.setParamByKey("bdTune", 3.5f);
        (void)b.setParamByKey("punch", 0.25f);
        (void)c.setParamByKey("machine", 2.0f);
        (void)c.setParamByKey("padTune7", -4.0f);
        const std::string ja = a.serializeStateJson();
        const std::string jb = b.serializeStateJson();
        const std::string jc = c.serializeStateJson();
        ok = ok && ja.find("\"version\":1") != std::string::npos
               && jb.find("\"typeId\":\"tr909_synth\"") != std::string::npos
               && jc.find("\"typeId\":\"tr_digital_synth\"") != std::string::npos;
        Tr808SoundEngine ra; Tr909SoundEngine rb; TrDigitalSoundEngine rc;
        ok = ok && ra.deserializeStateJson(ja) && rb.deserializeStateJson(jb) && rc.deserializeStateJson(jc);
        float v = 0.0f;
        ok = ok && ra.getParamByKey("bdTune", v) && v == 3.5f;
        ok = ok && rb.getParamByKey("punch", v) && v == 0.25f;
        ok = ok && rc.getParamByKey("padTune7", v) && v == -4.0f;
        ok = ok && !rc.deserializeStateJson("{\"version\":1,\"typeId\":\"other\"}");
        check(ok, "T10: version 1 / typeId JSON round-trips for all three engines");
    }

    std::printf("TR Drums Tests: %d passed, %d failed\n", gPassed, gFailed);
    return gFailed > 0 ? 1 : 0;
}
