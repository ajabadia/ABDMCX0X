#include "McxEngineRegistry.h"

#include <algorithm>

namespace abdmcx
{

McxEngineRegistry::McxEngineRegistry() noexcept
    : romplerEngines_(static_cast<std::size_t>(kNumParts)),
      jv880Engines_(static_cast<std::size_t>(kNumParts)),
      tb303Engines_(static_cast<std::size_t>(kNumParts)),
      emaxEngines_(static_cast<std::size_t>(kNumParts)),
      eosEngines_(static_cast<std::size_t>(kNumParts)),
      tr808Engines_(static_cast<std::size_t>(kNumParts)), tr909Engines_(static_cast<std::size_t>(kNumParts)),
      trDigitalEngines_(static_cast<std::size_t>(kNumParts)), minmgEngines_(static_cast<std::size_t>(kNumParts)),
      akaiS56Engines_(static_cast<std::size_t>(kNumParts)),
      akaiS950Engines_(static_cast<std::size_t>(kNumParts)),
      akaiS3kEngines_(static_cast<std::size_t>(kNumParts)),
      akaiZ48Engines_(static_cast<std::size_t>(kNumParts)),
      rolandS7xxEngines_(static_cast<std::size_t>(kNumParts)),
      abyssMindEngines_(static_cast<std::size_t>(kNumParts)),
      mikroViusEngines_(static_cast<std::size_t>(kNumParts)),
      mc303Engines_(static_cast<std::size_t>(kNumParts)),
      emulator1Engines_(static_cast<std::size_t>(kNumParts)),
      pro008Engines_(static_cast<std::size_t>(kNumParts)), sys1mEngines_(static_cast<std::size_t>(kNumParts)), d110Engines_(static_cast<std::size_t>(kNumParts)), u220Engines_(static_cast<std::size_t>(kNumParts)), d70Engines_(static_cast<std::size_t>(kNumParts))
{
    std::array<abd::engines::ISoundEngine*, kNumParts> romplerPtrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> extPtrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> mcs48Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> la50Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> cm32Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> jv880Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> tb303Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> emaxPtrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> eosPtrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> tr808Ptrs {}, tr909Ptrs {};
    std::array<abd::engines::ISoundEngine*, kNumParts> trDigitalPtrs {}, minmgPtrs {}, akaiS56Ptrs {}, akaiS950Ptrs {}, akaiS3kPtrs {}, akaiZ48Ptrs {}, rolandS7xxPtrs {}, abyssMindPtrs {}, mikroViusPtrs {}, mc303Ptrs {}, emulator1Ptrs {}, pro008Ptrs {}, sys1mPtrs {}, d110Ptrs {}, u220Ptrs {}, d70Ptrs {};
    for (int i = 0; i < kNumParts; ++i)
    {
        const auto idx = static_cast<std::size_t>(i);
        auto& rompler = romplerEngines_[idx];
        rompler.attachVoicePool(&romplerPool_, i);
        rompler.attachWavePool(&wavePool_);
        rompler.patch().level = 1.0f;
        rompler.patch().pan = 0.0f;
        romplerPtrs[idx] = &rompler;
        extPtrs[idx] = &externalMidiEngines_[idx];
        mcs48Ptrs[idx] = &mcs48Engines_[idx];
        la50Engines_[idx].setDeferKernelUntilActive(true);
        la50Engines_[idx].attachWavePool(&wavePool_);
        la50Ptrs[idx] = &la50Engines_[idx];
        cm32Engines_[idx].configureAsCm32(); cm32Engines_[idx].setDeferKernelUntilActive(true); cm32Engines_[idx].attachWavePool(&wavePool_); cm32Ptrs[idx] = &cm32Engines_[idx];
        d110Engines_[idx].configureAsD110(); d110Engines_[idx].setDeferKernelUntilActive(true); d110Engines_[idx].attachWavePool(&wavePool_); d110Ptrs[idx] = &d110Engines_[idx];
        auto& jv880 = jv880Engines_[idx]; jv880.attachVoicePool(&romplerPool_, i); jv880.attachWavePool(&wavePool_); jv880.configureAsJv880(); jv880Ptrs[idx] = &jv880;
        auto& u220 = u220Engines_[idx]; u220.attachVoicePool(&romplerPool_, i); u220.attachWavePool(&wavePool_); u220.configureAsU220(); u220Ptrs[idx] = &u220;
        auto& d70 = d70Engines_[idx]; d70.attachVoicePool(&romplerPool_, i); d70.attachWavePool(&wavePool_); d70.configureAsD70(); d70Ptrs[idx] = &d70;
        tb303Ptrs[idx] = &tb303Engines_[idx];
        auto& emax = emaxEngines_[idx];
        emax.attachWavePool(&wavePool_);
        emaxPtrs[idx] = &emax;
        auto& eos = eosEngines_[idx];
        eos.attachWavePool(&wavePool_);
        eosPtrs[idx] = &eos;
        tr808Ptrs[idx] = &tr808Engines_[idx]; tr909Ptrs[idx] = &tr909Engines_[idx];
        trDigitalPtrs[idx] = &trDigitalEngines_[idx]; minmgPtrs[idx] = &minmgEngines_[idx];
        auto& akai = akaiS56Engines_[idx];
        akai.attachWavePool(&wavePool_);
        akaiS56Ptrs[idx] = &akai;
        auto& s950 = akaiS950Engines_[idx];
        s950.attachWavePool(&wavePool_);
        akaiS950Ptrs[idx] = &s950;
        auto& s3k = akaiS3kEngines_[idx];
        s3k.attachWavePool(&wavePool_);
        akaiS3kPtrs[idx] = &s3k;
        auto& z48 = akaiZ48Engines_[idx];
        z48.attachWavePool(&wavePool_);
        akaiZ48Ptrs[idx] = &z48;
        auto& rs7 = rolandS7xxEngines_[idx];
        rs7.attachWavePool(&wavePool_);
        rolandS7xxPtrs[idx] = &rs7;
        abyssMindPtrs[idx] = &abyssMindEngines_[idx];
        mikroViusPtrs[idx] = &mikroViusEngines_[idx];
        mc303Ptrs[idx] = &mc303Engines_[idx];
        auto& emu1 = emulator1Engines_[idx];
        emu1.attachWavePool(&wavePool_);
        emulator1Ptrs[idx] = &emu1;
        pro008Ptrs[idx] = &pro008Engines_[idx];
        sys1mPtrs[idx] = &sys1mEngines_[idx];
    }
    // 00-09: Core & System
    registerEngineType(romplerEngines_[0].getDescriptor(), romplerPtrs.data(), kNumParts, kRomplerTypeIndex);
    registerEngineType(externalMidiEngines_[0].getDescriptor(), extPtrs.data(), kNumParts, kExternalMidiTypeIndex);
    // 10-19: Analog & VA
    registerEngineType(minmgEngines_[0].getDescriptor(), minmgPtrs.data(), kNumParts, kMinMgTypeIndex);
    registerEngineType(pro008Engines_[0].getDescriptor(), pro008Ptrs.data(), kNumParts, kPro008TypeIndex);
    registerEngineType(tb303Engines_[0].getDescriptor(), tb303Ptrs.data(), kNumParts, kTb303TypeIndex);
    registerEngineType(abyssMindEngines_[0].getDescriptor(), abyssMindPtrs.data(), kNumParts, kAbyssMindTypeIndex);
    registerEngineType(mikroViusEngines_[0].getDescriptor(), mikroViusPtrs.data(), kNumParts, kMikroViusTypeIndex);
    registerEngineType(mcs48Engines_[0].getDescriptor(), mcs48Ptrs.data(), kNumParts, kMcs48TypeIndex);
    registerEngineType(sys1mEngines_[0].getDescriptor(), sys1mPtrs.data(), kNumParts, kSys1mTypeIndex);
    // 20-29: LA / Hybrid
    registerEngineType(la50Engines_[0].getDescriptor(), la50Ptrs.data(), kNumParts, kLa50TypeIndex);
    registerEngineType(d110Engines_[0].getDescriptor(), d110Ptrs.data(), kNumParts, kD110TypeIndex);
    registerEngineType(cm32Engines_[0].getDescriptor(), cm32Ptrs.data(), kNumParts, kCm32TypeIndex);
    registerEngineType(d70Engines_[0].getDescriptor(), d70Ptrs.data(), kNumParts, kD70TypeIndex);
    // 30-39: Romplers PCM
    registerEngineType(u220Engines_[0].getDescriptor(), u220Ptrs.data(), kNumParts, kU220TypeIndex);
    registerEngineType(jv880Engines_[0].getDescriptor(), jv880Ptrs.data(), kNumParts, kJv880TypeIndex);
    // 40-49: Samplers
    registerEngineType(emulator1Engines_[0].getDescriptor(), emulator1Ptrs.data(), kNumParts, kEmulator1TypeIndex);
    registerEngineType(emaxEngines_[0].getDescriptor(), emaxPtrs.data(), kNumParts, kEmaxTypeIndex);
    registerEngineType(eosEngines_[0].getDescriptor(), eosPtrs.data(), kNumParts, kEosTypeIndex);
    registerEngineType(akaiS950Engines_[0].getDescriptor(), akaiS950Ptrs.data(), kNumParts, kAkaiS950TypeIndex);
    registerEngineType(akaiS3kEngines_[0].getDescriptor(), akaiS3kPtrs.data(), kNumParts, kAkaiS3KTypeIndex);
    registerEngineType(akaiS56Engines_[0].getDescriptor(), akaiS56Ptrs.data(), kNumParts, kAkaiS56TypeIndex);
    registerEngineType(akaiZ48Engines_[0].getDescriptor(), akaiZ48Ptrs.data(), kNumParts, kAkaiZ48TypeIndex);
    registerEngineType(rolandS7xxEngines_[0].getDescriptor(), rolandS7xxPtrs.data(), kNumParts, kRolandS7xxTypeIndex);
    // 50-59: Drums & Groove
    registerEngineType(tr808Engines_[0].getDescriptor(), tr808Ptrs.data(), kNumParts, kTr808TypeIndex);
    registerEngineType(tr909Engines_[0].getDescriptor(), tr909Ptrs.data(), kNumParts, kTr909TypeIndex);
    registerEngineType(trDigitalEngines_[0].getDescriptor(), trDigitalPtrs.data(), kNumParts, kTrDigitalTypeIndex);
    registerEngineType(mc303Engines_[0].getDescriptor(), mc303Ptrs.data(), kNumParts, kMc303TypeIndex);
}

McxEngineRegistry::~McxEngineRegistry() noexcept
{
    for (auto& la : la50Engines_) la.attachWavePool(nullptr);
    for (auto& cm : cm32Engines_) cm.attachWavePool(nullptr);
    for (auto& d1 : d110Engines_) d1.attachWavePool(nullptr);
    for (auto& jv : jv880Engines_) { jv.releaseActiveWaves(); jv.attachWavePool(nullptr); jv.attachVoicePool(nullptr, 0); }
    for (auto& u2 : u220Engines_) { u2.releaseActiveWaves(); u2.attachWavePool(nullptr); u2.attachVoicePool(nullptr, 0); }
    for (auto& d7 : d70Engines_) { d7.releaseActiveWaves(); d7.attachWavePool(nullptr); d7.attachVoicePool(nullptr, 0); }
    for (auto& r : romplerEngines_)
    {
        r.releaseActiveWaves();
        r.attachWavePool(nullptr);
        r.attachVoicePool(nullptr, 0);
    }
    for (auto& e : emaxEngines_) { e.releaseActiveWaves(); e.attachWavePool(nullptr); }
    for (auto& e : eosEngines_) { e.releaseActiveWaves(); e.attachWavePool(nullptr); }
    for (auto& e : emulator1Engines_) { e.releaseActiveWaves(); e.attachWavePool(nullptr); }
    for (auto& a : akaiS56Engines_) { a.releaseActiveWaves(); a.attachWavePool(nullptr); }
    for (auto& a : akaiS950Engines_) { a.releaseActiveWaves(); a.attachWavePool(nullptr); }
    for (auto& a : akaiS3kEngines_) { a.releaseActiveWaves(); a.attachWavePool(nullptr); }
    for (auto& z : akaiZ48Engines_) { z.releaseActiveWaves(); z.attachWavePool(nullptr); }
    for (auto& r : rolandS7xxEngines_) { r.releaseActiveWaves(); r.attachWavePool(nullptr); }
    wavePool_.clear();
}

void McxEngineRegistry::prepare(double sampleRate, int maxBlockSize) noexcept
{
    romplerPool_.prepare(sampleRate);
    for (int t = 0; t < typeCount_; ++t)
    {
        if (!types_[static_cast<std::size_t>(t)].occupied)
            continue;
        for (auto* inst : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (inst != nullptr)
                inst->prepare(sampleRate, maxBlockSize);
        }
    }
}

void McxEngineRegistry::reset() noexcept
{
    romplerPool_.reset();
    for (int t = 0; t < typeCount_; ++t)
    {
        if (!types_[static_cast<std::size_t>(t)].occupied)
            continue;
        for (auto* inst : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (inst != nullptr)
                inst->reset();
        }
    }
}

std::size_t McxEngineRegistry::collectUnusedWaves() noexcept { return wavePool_.collectGarbage(&romplerPool_); }

} // namespace abdmcx
