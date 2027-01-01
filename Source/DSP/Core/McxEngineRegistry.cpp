#include "McxEngineRegistry.h"

#include <algorithm>

namespace abdmcx
{

namespace
{
template <typename EngineT, typename ConfigFn>
abd::engines::EngineDescriptor makeStaticDescriptor(ConfigFn&& cfg) noexcept
{
    auto probe = std::make_unique<EngineT>();
    cfg(*probe);
    return probe->getDescriptor();
}

template <typename EngineT>
abd::engines::EngineDescriptor makeDefaultDescriptor() noexcept
{
    return makeStaticDescriptor<EngineT>([](EngineT&) noexcept {});
}

template <typename ArrayT>
void releaseWaveEngines(ArrayT& arr) noexcept
{
    for (auto& ptr : arr)
    {
        if (ptr != nullptr)
        {
            ptr->releaseActiveWaves();
            ptr->attachWavePool(nullptr);
        }
    }
}

template <typename ArrayT>
void releaseRomplerFamily(ArrayT& arr) noexcept
{
    for (auto& ptr : arr)
    {
        if (ptr != nullptr)
        {
            ptr->releaseActiveWaves();
            ptr->attachWavePool(nullptr);
            ptr->attachVoicePool(nullptr, 0);
        }
    }
}
} // namespace

McxEngineRegistry::McxEngineRegistry() noexcept
    : romplerEngines_(static_cast<std::size_t>(kNumParts))
{
    std::array<abd::engines::ISoundEngine*, kNumParts> romplerPtrs {};
    for (int i = 0; i < kNumParts; ++i)
    {
        auto& rompler = romplerEngines_[static_cast<std::size_t>(i)];
        rompler.attachVoicePool(&romplerPool_, i);
        rompler.attachWavePool(&wavePool_);
        rompler.patch().level = 1.0f;
        rompler.patch().pan = 0.0f;
        romplerPtrs[static_cast<std::size_t>(i)] = &rompler;
    }

    // 00-09: Core & System (only default rompler materialized upfront)
    registerEngineType(romplerEngines_[0].getDescriptor(), romplerPtrs.data(), kNumParts, kRomplerTypeIndex);
    static const auto dExt = makeDefaultDescriptor<McxNullSoundEngine>();
    registerEngineType(dExt, nullptr, 0, kExternalMidiTypeIndex);

    // 10-19: Analog & VA (lazy)
    static const auto dMinMg     = makeDefaultDescriptor<abd::engines::MinMgSoundEngine>();
    static const auto dPro008    = makeDefaultDescriptor<abd::engines::Pro008SoundEngine>();
    static const auto dTb303     = makeDefaultDescriptor<abd::engines::Tb303SoundEngine>();
    static const auto dAbyss     = makeDefaultDescriptor<abd::engines::AbyssMindSoundEngine>();
    static const auto dMikroVius = makeDefaultDescriptor<abd::engines::MikroViusSoundEngine>();
    static const auto dMcs48     = makeDefaultDescriptor<abd::engines::Mcs48SoundEngine>();
    static const auto dSys1m     = makeDefaultDescriptor<abd::engines::Sys1mSoundEngine>();
    static const auto dSys8      = makeDefaultDescriptor<abd::engines::Sys8SoundEngine>();
    static const auto dMatrix6k  = makeDefaultDescriptor<abd::engines::Matrix6kSoundEngine>();
    registerEngineType(dMinMg, nullptr, 0, kMinMgTypeIndex);
    registerEngineType(dPro008, nullptr, 0, kPro008TypeIndex);
    registerEngineType(dTb303, nullptr, 0, kTb303TypeIndex);
    registerEngineType(dAbyss, nullptr, 0, kAbyssMindTypeIndex);
    registerEngineType(dMikroVius, nullptr, 0, kMikroViusTypeIndex);
    registerEngineType(dMcs48, nullptr, 0, kMcs48TypeIndex);
    registerEngineType(dSys1m, nullptr, 0, kSys1mTypeIndex);
    registerEngineType(dSys8, nullptr, 0, kSys8TypeIndex);
    registerEngineType(dMatrix6k, nullptr, 0, kMatrix6kTypeIndex);

    // 20-29: LA / Hybrid (lazy)
    static const auto dLa50 = makeDefaultDescriptor<abd::engines::La50SoundEngine>();
    static const auto dD110 = makeStaticDescriptor<abd::engines::La50SoundEngine>([](auto& e) noexcept { e.configureAsD110(); });
    static const auto dCm32 = makeStaticDescriptor<abd::engines::La50SoundEngine>([](auto& e) noexcept { e.configureAsCm32(); });
    static const auto dD70  = makeStaticDescriptor<abd::rompler::StructuredRomplerEngine>([](auto& e) noexcept { e.configureAsD70(); });
    registerEngineType(dLa50, nullptr, 0, kLa50TypeIndex);
    registerEngineType(dD110, nullptr, 0, kD110TypeIndex);
    registerEngineType(dCm32, nullptr, 0, kCm32TypeIndex);
    registerEngineType(dD70, nullptr, 0, kD70TypeIndex);

    // 30-39: Romplers PCM (lazy)
    static const auto dU220  = makeStaticDescriptor<abd::rompler::StructuredRomplerEngine>([](auto& e) noexcept { e.configureAsU220(); });
    static const auto dJv880 = makeStaticDescriptor<abd::rompler::StructuredRomplerEngine>([](auto& e) noexcept { e.configureAsJv880(); });
    registerEngineType(dU220, nullptr, 0, kU220TypeIndex);
    registerEngineType(dJv880, nullptr, 0, kJv880TypeIndex);

    // 40-49: Samplers (lazy)
    static const auto dEmu1 = makeDefaultDescriptor<abd::emulator1::Emulator1SoundEngine>();
    static const auto dEmax = makeDefaultDescriptor<abd::emax::EmaxSoundEngine>();
    static const auto dEos  = makeDefaultDescriptor<abd::eos::EmuEosSoundEngine>();
    static const auto dS950 = makeDefaultDescriptor<abd::synth::akai_s950::AkaiS950SoundEngine>();
    static const auto dS3k  = makeDefaultDescriptor<abd::synth::akai_s3k::AkaiS3KSoundEngine>();
    static const auto dS56  = makeDefaultDescriptor<abd::synth::akai_s56::AkaiS56SoundEngine>();
    static const auto dZ48  = makeDefaultDescriptor<abd::synth::akai_z48::AkaiZ48SoundEngine>();
    static const auto dS7xx = makeDefaultDescriptor<abd::synth::roland_s7xx::RolandS7xxSoundEngine>();
    registerEngineType(dEmu1, nullptr, 0, kEmulator1TypeIndex);
    registerEngineType(dEmax, nullptr, 0, kEmaxTypeIndex);
    registerEngineType(dEos, nullptr, 0, kEosTypeIndex);
    registerEngineType(dS950, nullptr, 0, kAkaiS950TypeIndex);
    registerEngineType(dS3k, nullptr, 0, kAkaiS3KTypeIndex);
    registerEngineType(dS56, nullptr, 0, kAkaiS56TypeIndex);
    registerEngineType(dZ48, nullptr, 0, kAkaiZ48TypeIndex);
    registerEngineType(dS7xx, nullptr, 0, kRolandS7xxTypeIndex);

    // 50-59: Drums & Groove (lazy)
    static const auto d808   = makeDefaultDescriptor<abd::engines::Tr808SoundEngine>();
    static const auto d909   = makeDefaultDescriptor<abd::engines::Tr909SoundEngine>();
    static const auto dTrd   = makeDefaultDescriptor<abd::engines::TrDigitalSoundEngine>();
    static const auto dMc303 = makeDefaultDescriptor<abd::synth::mc303::Mc303SoundEngine>();
    registerEngineType(d808, nullptr, 0, kTr808TypeIndex);
    registerEngineType(d909, nullptr, 0, kTr909TypeIndex);
    registerEngineType(dTrd, nullptr, 0, kTrDigitalTypeIndex);
    registerEngineType(dMc303, nullptr, 0, kMc303TypeIndex);
}

McxEngineRegistry::~McxEngineRegistry() noexcept
{
    for (auto& la : la50Engines_) if (la != nullptr) la->attachWavePool(nullptr);
    for (auto& cm : cm32Engines_) if (cm != nullptr) cm->attachWavePool(nullptr);
    for (auto& d1 : d110Engines_) if (d1 != nullptr) d1->attachWavePool(nullptr);
    releaseRomplerFamily(jv880Engines_);
    releaseRomplerFamily(u220Engines_);
    releaseRomplerFamily(d70Engines_);
    for (auto& r : romplerEngines_)
    {
        r.releaseActiveWaves();
        r.attachWavePool(nullptr);
        r.attachVoicePool(nullptr, 0);
    }
    releaseWaveEngines(emaxEngines_);
    releaseWaveEngines(eosEngines_);
    releaseWaveEngines(emulator1Engines_);
    releaseWaveEngines(akaiS56Engines_);
    releaseWaveEngines(akaiS950Engines_);
    releaseWaveEngines(akaiS3kEngines_);
    releaseWaveEngines(akaiZ48Engines_);
    releaseWaveEngines(rolandS7xxEngines_);
    wavePool_.clear();
}

void McxEngineRegistry::prepare(double sampleRate, int maxBlockSize) noexcept
{
    prepared_ = true;
    preparedSampleRate_ = sampleRate;
    preparedMaxBlockSize_ = maxBlockSize;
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
