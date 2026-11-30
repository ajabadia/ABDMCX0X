#include "DSP/Core/McxEngineRegistry.h"
#include "SynthEngines/TrDrums/TrDigitalSoundEngine.h"
#include "SynthEngines/TrDrums/TrP4PcmGenerators.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

using abd::engines::TrDigitalSoundEngine;

namespace
{
int passed = 0;
int failed = 0;
std::size_t allocations = 0;
bool track = false;

void check(bool ok, const char* msg)
{
    if (ok) { ++passed; std::printf("  [PASS] %s\n", msg); }
    else { ++failed; std::printf("  [FAIL] %s\n", msg); }
}
float peak(const float* b, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; ++i) p = std::max(p, std::fabs(b[i]));
    return p;
}
bool finiteAll(const float* b, int n)
{
    return std::all_of(b, b + n, [](float v) { return std::isfinite(v); });
}
} // namespace

void* operator new(std::size_t size)
{
    if (track) ++allocations;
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
    std::printf("=== TR Digital P4 Tests (SP-12 / DMX / RZ-1) ===\n");
    constexpr int kBlock = 256;
    float left[kBlock] {};
    float right[kBlock] {};

    // T1: la ley de 12 bits es derivada, simetrica, acotada y con pasos de 1/2048.
    {
        const float q0 = abd::trdrums::quantizeP4TwelveBit(0.0f);
        const float qpos = abd::trdrums::quantizeP4TwelveBit(0.4f);
        const float qneg = abd::trdrums::quantizeP4TwelveBit(-0.4f);
        const float qsat = abd::trdrums::quantizeP4TwelveBit(9.0f);
        check(q0 == 0.0f && qpos > 0.0f && qneg < 0.0f && qsat == 1.0f
              && std::fabs(qpos + qneg) <= 1.0f / 2048.0f
              && std::fabs(qpos * 2048.0f - std::round(qpos * 2048.0f)) < 1e-4f,
              "T1: derived 12-bit law is symmetric, bounded and on the 1/2048 grid");
    }

    // T2: siete presets, los tres nuevos con identidad propia.
    {
        TrDigitalSoundEngine e;
        bool ok = e.getFactoryPresetCount() == 10;
        ok = ok && std::strcmp(e.getFactoryPresetName(4), "SP-12 Kit") == 0
               && std::strcmp(e.getFactoryPresetName(5), "DMX Kit") == 0
               && std::strcmp(e.getFactoryPresetName(6), "RZ-1 Kit") == 0
               && std::strcmp(e.getFactoryPresetName(7), "DX Kit") == 0
               && std::strcmp(e.getFactoryPresetName(8), "DR-550MKII Kit") == 0
               && std::strcmp(e.getFactoryPresetName(9), "DR-660 Kit") == 0;
        for (int i = 4; i <= 9; ++i) ok = ok && e.loadFactoryPreset(i) && e.isFactoryPresetDrumMode(i);
        ok = ok && !e.loadFactoryPreset(10);
        check(ok, "T2: 10 factory kits; P4 names/identity and out-of-range rejection");
    }

    // T3: los tres modelos P4 suenan, son finitos y no usan acento de 707.
    {
        bool ok = true;
        for (int model = 4; model <= 9; ++model)
        {
            TrDigitalSoundEngine e;
            e.prepare(48000.0, kBlock);
            ok = ok && e.setParamByKey("machineModel", static_cast<float>(model));
            ok = ok && !e.isAccentMachine();
            e.noteOn(36, 0.9f, 0.0f);
            const bool active = e.renderBlock(left, right, kBlock);
            ok = ok && active && peak(left, kBlock) > 0.005f
                   && finiteAll(left, kBlock) && finiteAll(right, kBlock);
        }
        check(ok, "T3: SP-12/DMX/RZ-1 render audible finite audio with continuous velocity");
    }

    // T4: afinacion por pad y mute group de chareles en los modelos P4.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.setParamByKey("machine", 6.0f);
        bool ok = e.setParamByKey("padTune3", 4.0f);
        float tune = 0.0f;
        ok = ok && e.getParamByKey("pad3.tune", tune) && tune == 4.0f;
        e.noteOn(46, 1.0f);
        const bool openActive = e.activeVoiceCount() == 1;
        e.noteOn(42, 1.0f);
        check(ok && openActive && e.activeVoiceCount() == 1,
              "T4: pad tuning persists and mute groups work");
    }

    // T5: cero asignaciones en noteOn/renderBlock de los tres modelos P4.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.setParamByKey("machine", 4.0f);
        e.noteOn(36, 0.5f);
        (void)e.renderBlock(left, right, kBlock);
        allocations = 0;
        track = true;
        for (int i = 0; i < 32; ++i)
        {
            e.setParamByKey("machine", static_cast<float>(4 + i % 3));
            e.noteOn(36 + i % 8, 0.8f);
            (void)e.renderBlock(left, right, kBlock);
        }
        track = false;
        check(allocations == 0, "T5: 0 new/malloc in P4 noteOn/renderBlock hot paths");
    }

    // T6: JSON v1 conserva el modelo P4 y sus afinaciones.
    {
        TrDigitalSoundEngine e;
        e.prepare(48000.0, kBlock);
        e.loadFactoryPreset(5);
        e.setParamByKey("padTune2", -3.0f);
        const std::string json = e.serializeStateJson();
        TrDigitalSoundEngine restored;
        bool ok = json.find("\"machineModel\":5") != std::string::npos
                  && restored.deserializeStateJson(json);
        float value = 0.0f;
        ok = ok && restored.getParamByKey("machineModel", value) && value == 5.0f;
        ok = ok && restored.getParamByKey("pad2.tune", value) && value == -3.0f;
        ok = ok && !restored.deserializeStateJson("{\"version\":1,\"typeId\":\"other\"}");
        check(ok, "T6: P4 model and pad tune round-trip in JSON v1");
    }

    std::printf("TR Drums P4 Tests: %d passed, %d failed\n", passed, failed);
    return failed > 0 ? 1 : 0;
}
