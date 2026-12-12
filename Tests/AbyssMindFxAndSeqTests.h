#pragma once

#include "DSP/Core/McxEngineRegistry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace abdmcx::test
{

template <typename CheckFn>
inline void runAbyssMindFxAndSeqTests(CheckFn&& check)
{
    constexpr int kBlock = 256;

    // T9: Per-instance 4-slot AbyssMindFxRack alters signal, handles topologies (0/3/9) and Bypass (mode=2), and decodes DM12 FX bytes 165..222.
    {
        auto renderVariant = [&](int fxType, int routing, int mode) {
            auto eng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
            eng->prepare(48000.0, kBlock);
            eng->setParamByKey("chorusSend", 0.0f);
            eng->setParamByKey("fx.routing", static_cast<float>(routing));
            eng->setParamByKey("fx.mode", static_cast<float>(mode));
            if (fxType > 0)
            {
                eng->setParamByKey("fx.0.type", static_cast<float>(fxType));
                eng->setParamByKey("fx.0.bypass", 0.0f);
                eng->setParamByKey("fx.0.p1", 0.7f);
                eng->setParamByKey("fx.0.p2", 0.55f);
                eng->setParamByKey("fx.0.mix", 0.85f);
                eng->setParamByKey("fx.1.type", 13.0f); // Delay
                eng->setParamByKey("fx.1.bypass", 0.0f);
                eng->setParamByKey("fx.1.mix", 0.45f);
            }
            eng->noteOn(60, 0.9f);
            std::array<float, kBlock> L {}, R {};
            for (int b = 0; b < 6; ++b) (void)eng->renderBlock(L.data(), R.data(), kBlock);
            return L;
        };

        const auto dry = renderVariant(0, 0, 0);
        const auto ser = renderVariant(1, 0, 0);
        const auto par = renderVariant(1, 3, 0);
        const auto fb9 = renderVariant(1, 9, 0);
        const auto byp = renderVariant(1, 0, 2);

        float diffSerDry = 0.0f, diffBypDry = 0.0f, diffFbSer = 0.0f;
        bool finiteOk = true;
        for (int i = 0; i < kBlock; ++i)
        {
            finiteOk &= std::isfinite(ser[i]) && std::isfinite(par[i]) && std::isfinite(fb9[i]);
            diffSerDry = std::max(diffSerDry, std::fabs(ser[i] - dry[i]));
            diffBypDry = std::max(diffBypDry, std::fabs(byp[i] - dry[i]));
            diffFbSer = std::max(diffFbSer, std::fabs(fb9[i] - ser[i]));
        }

        std::array<std::uint8_t, 242> raw {};
        raw[165] = 6;   // ParallelPairsSeries
        raw[222] = 0;   // Insert mode
        raw[166] = 1;   // Hall reverb
        raw[167] = 180; // p1
        raw[168] = 120; // p2
        raw[218] = 120; // mix (~0.8)
        auto syxEng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        syxEng->prepare(48000.0, kBlock);
        const bool loaded = syxEng->loadDeepMindSysEx(raw.data(), raw.size());
        float rt = -1.0f, t0 = 0.0f, byp0 = 1.0f;
        syxEng->getParamByKey("fx.routing", rt);
        syxEng->getParamByKey("fx.0.type", t0);
        syxEng->getParamByKey("fx.0.bypass", byp0);

        check(finiteOk && diffSerDry > 0.005f && diffBypDry < 1e-5f && diffFbSer > 1e-4f
              && loaded && std::fabs(rt - 6.0f) < 0.01f && std::fabs(t0 - 1.0f) < 0.01f && byp0 < 0.5f,
              "T9: per-instance 4-slot AbyssMindFxRack topologies, bypass mode and DM12 FX bytes 165..222");
    }

    // T10: ControlSequencer modulates ModMatrix (kControlSequencer -> kFilterCutoff) and decodes DM12 bytes 117..154.
    {
        auto renderSeq = [&](bool enabled) {
            auto eng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
            eng->prepare(48000.0, kBlock);
            eng->setParamByKey("chorusSend", 0.0f);
            eng->setParamByKey("cutoffHz", 900.0f);
            eng->setParamByKey("mod.0.source", static_cast<float>(ABD::ModSource::kControlSequencer));
            eng->setParamByKey("mod.0.destination", static_cast<float>(ABD::ModDestination::kFilterCutoff));
            eng->setParamByKey("mod.0.depth", 110.0f);
            eng->setParamByKey("seqLength", 4.0f);
            eng->setParamByKey("seqClockDiv", 15.0f); // fast 1/24
            eng->setParamByKey("seqStep0", 120.0f);
            eng->setParamByKey("seqStep1", -120.0f);
            eng->setParamByKey("seqStep2", 120.0f);
            eng->setParamByKey("seqStep3", -120.0f);
            eng->setParamByKey("seqEnabled", enabled ? 1.0f : 0.0f);
            eng->noteOn(48, 0.9f);
            std::array<float, kBlock> L {}, R {};
            for (int b = 0; b < 8; ++b) (void)eng->renderBlock(L.data(), R.data(), kBlock);
            return L;
        };

        const auto offBuf = renderSeq(false);
        const auto onBuf = renderSeq(true);
        float seqDiff = 0.0f;
        for (int i = 0; i < kBlock; ++i)
            seqDiff = std::max(seqDiff, std::fabs(onBuf[i] - offBuf[i]));

        std::array<std::uint8_t, 242> raw {};
        raw[117] = 1;   // seqEnabled
        raw[118] = 10;  // 1/8
        raw[119] = 15;  // 16 steps
        raw[120] = 14;  // 64% swing
        raw[121] = 1;   // keySync
        raw[122] = 40;  // slew
        raw[123] = 228; // +100
        raw[124] = 28;  // -100
        auto syxEng = std::make_unique<abd::engines::AbyssMindSoundEngine>();
        syxEng->prepare(48000.0, kBlock);
        const bool syxOk = syxEng->loadDeepMindSysEx(raw.data(), raw.size());
        float sEn = 0.0f, sLen = 0.0f, sSw = 0.0f, st0 = 0.0f, st1 = 0.0f;
        syxEng->getParamByKey("seqEnabled", sEn);
        syxEng->getParamByKey("seqLength", sLen);
        syxEng->getParamByKey("seqSwing", sSw);
        syxEng->getParamByKey("seqStep0", st0);
        syxEng->getParamByKey("seqStep1", st1);

        check(seqDiff > 0.01f && syxOk && sEn > 0.5f && std::fabs(sLen - 16.0f) < 0.01f
              && std::fabs(sSw - 64.0f) < 0.01f && std::fabs(st0 - 100.0f) < 0.01f && std::fabs(st1 + 100.0f) < 0.01f,
              "T10: ControlSequencer DSP modulates ModMatrix and decodes DM12 seq bytes 117..154");
    }
}

} // namespace abdmcx::test
