#include "McxEngineRegistry.h"

#include <algorithm>
#include <string_view>

namespace abdmcx
{

namespace
{
constexpr abd::engines::EngineControlInputDescriptor kNullControlInputs[] = {
    { 1, "cutoff_offset",    "Filter Cutoff",    abd::synth::role::kFilterCutoff,    -1.0f, 1.0f, 1.0f },
    { 2, "resonance_offset", "Filter Resonance", abd::synth::role::kFilterResonance, -1.0f, 1.0f, 1.0f },
    { 3, "attack_offset",    "Amp Attack",       abd::synth::role::kAmpEnvAttack,     -1.0f, 1.0f, 1.0f },
    { 4, "decay_offset",     "Amp Decay",        abd::synth::role::kAmpEnvDecay,      -1.0f, 1.0f, 1.0f },
    { 5, "sustain_offset",   "Amp Sustain",      abd::synth::role::kAmpEnvSustain,    -1.0f, 1.0f, 1.0f },
    { 6, "release_offset",   "Amp Release",      abd::synth::role::kAmpEnvRelease,    -1.0f, 1.0f, 1.0f },
    { 7, "lfo1_depth",       "Vibrato Depth",    abd::synth::role::kLfo1Depth,        -1.0f, 1.0f, 1.0f },
};
} // namespace

void McxNullSoundEngine::prepare(double sampleRate, int /*maxBlockSize*/) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 44100.0;
    reset();
}

void McxNullSoundEngine::reset() noexcept
{
    activeNotes_ = 0;
    controlInputs_.fill(0.0f);
}

abd::engines::EngineDescriptor McxNullSoundEngine::getDescriptor() const noexcept
{
    return { getEngineTypeId(), getEngineDisplayName(), true, false, McxEngineRegistry::kNumParts };
}

const abd::engines::EngineControlInputDescriptor* McxNullSoundEngine::getControlInputDescriptors(std::size_t& outCount) const noexcept
{
    outCount = sizeof(kNullControlInputs) / sizeof(kNullControlInputs[0]);
    return kNullControlInputs;
}

void McxNullSoundEngine::setControlInputs(const float* valuesByDestId, std::size_t arraySize) noexcept
{
    if (valuesByDestId == nullptr)
        return;
    const std::size_t limit = std::min(arraySize, kControlSlotCount);
    for (std::size_t i = 0; i < limit; ++i)
        controlInputs_[i] = std::clamp(valuesByDestId[i], -1.0f, 1.0f);
}

void McxNullSoundEngine::clearControlInputs() noexcept { controlInputs_.fill(0.0f); }
void McxNullSoundEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept { transportCtx_ = ctx; }
void McxNullSoundEngine::noteOn(int /*midiNote*/, float /*velocity01*/, float /*accent01*/) noexcept { ++activeNotes_; }
void McxNullSoundEngine::noteOff(int /*midiNote*/) noexcept { activeNotes_ = std::max(0, activeNotes_ - 1); }
void McxNullSoundEngine::allNotesOff() noexcept { activeNotes_ = 0; }
bool McxNullSoundEngine::renderBlock(float* /*outL*/, float* /*outR*/, int /*numSamples*/) noexcept { return false; }

float McxNullSoundEngine::getControlInputValue(std::size_t destId) const noexcept
{
    return (destId < kControlSlotCount) ? controlInputs_[destId] : 0.0f;
}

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
      pro008Engines_(static_cast<std::size_t>(kNumParts)), d110Engines_(static_cast<std::size_t>(kNumParts)), u220Engines_(static_cast<std::size_t>(kNumParts)), d70Engines_(static_cast<std::size_t>(kNumParts))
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
    std::array<abd::engines::ISoundEngine*, kNumParts> trDigitalPtrs {}, minmgPtrs {}, akaiS56Ptrs {}, akaiS950Ptrs {}, akaiS3kPtrs {}, akaiZ48Ptrs {}, rolandS7xxPtrs {}, abyssMindPtrs {}, mikroViusPtrs {}, mc303Ptrs {}, emulator1Ptrs {}, pro008Ptrs {}, d110Ptrs {}, u220Ptrs {}, d70Ptrs {};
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
    }
    registerEngineType(romplerEngines_[0].getDescriptor(), romplerPtrs.data(), kNumParts);
    registerEngineType(externalMidiEngines_[0].getDescriptor(), extPtrs.data(), kNumParts);
    registerEngineType(mcs48Engines_[0].getDescriptor(), mcs48Ptrs.data(), kNumParts);
    registerEngineType(la50Engines_[0].getDescriptor(), la50Ptrs.data(), kNumParts);
    registerEngineType(cm32Engines_[0].getDescriptor(), cm32Ptrs.data(), kNumParts);
    registerEngineType(jv880Engines_[0].getDescriptor(), jv880Ptrs.data(), kNumParts);
    registerEngineType(tb303Engines_[0].getDescriptor(), tb303Ptrs.data(), kNumParts);
    registerEngineType(emaxEngines_[0].getDescriptor(), emaxPtrs.data(), kNumParts);
    registerEngineType(abyssMindEngines_[0].getDescriptor(), abyssMindPtrs.data(), kNumParts, kAbyssMindTypeIndex);
    registerEngineType(tr808Engines_[0].getDescriptor(), tr808Ptrs.data(), kNumParts, kTr808TypeIndex);
    registerEngineType(tr909Engines_[0].getDescriptor(), tr909Ptrs.data(), kNumParts, kTr909TypeIndex);
    registerEngineType(trDigitalEngines_[0].getDescriptor(), trDigitalPtrs.data(), kNumParts, kTrDigitalTypeIndex);
    registerEngineType(minmgEngines_[0].getDescriptor(), minmgPtrs.data(), kNumParts, kMinMgTypeIndex);
    registerEngineType(akaiS56Engines_[0].getDescriptor(), akaiS56Ptrs.data(), kNumParts, kAkaiS56TypeIndex);
    registerEngineType(akaiS950Engines_[0].getDescriptor(), akaiS950Ptrs.data(), kNumParts, kAkaiS950TypeIndex);
    registerEngineType(akaiS3kEngines_[0].getDescriptor(), akaiS3kPtrs.data(), kNumParts, kAkaiS3KTypeIndex);
    registerEngineType(akaiZ48Engines_[0].getDescriptor(), akaiZ48Ptrs.data(), kNumParts, kAkaiZ48TypeIndex);
    // Explicit slot after the fixed Akai indices preserves every existing catalog index.
    registerEngineType(eosEngines_[0].getDescriptor(), eosPtrs.data(), kNumParts, kEosTypeIndex);
    registerEngineType(rolandS7xxEngines_[0].getDescriptor(), rolandS7xxPtrs.data(), kNumParts, kRolandS7xxTypeIndex);
    registerEngineType(mikroViusEngines_[0].getDescriptor(), mikroViusPtrs.data(), kNumParts, kMikroViusTypeIndex);
    registerEngineType(mc303Engines_[0].getDescriptor(), mc303Ptrs.data(), kNumParts, kMc303TypeIndex);
    registerEngineType(emulator1Engines_[0].getDescriptor(), emulator1Ptrs.data(), kNumParts, kEmulator1TypeIndex);
    registerEngineType(pro008Engines_[0].getDescriptor(), pro008Ptrs.data(), kNumParts, kPro008TypeIndex);
    registerEngineType(d110Engines_[0].getDescriptor(), d110Ptrs.data(), kNumParts, kD110TypeIndex);
    registerEngineType(u220Engines_[0].getDescriptor(), u220Ptrs.data(), kNumParts, kU220TypeIndex);
    registerEngineType(d70Engines_[0].getDescriptor(), d70Ptrs.data(), kNumParts, kD70TypeIndex);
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
    for (auto& e : emaxEngines_)
    {
        e.releaseActiveWaves();
        e.attachWavePool(nullptr);
    }
    for (auto& e : eosEngines_)
    {
        e.releaseActiveWaves();
        e.attachWavePool(nullptr);
    }
    for (auto& e : emulator1Engines_)
    {
        e.releaseActiveWaves();
        e.attachWavePool(nullptr);
    }
    for (auto& a : akaiS56Engines_)
    {
        a.releaseActiveWaves();
        a.attachWavePool(nullptr);
    }
    for (auto& a : akaiS950Engines_)
    {
        a.releaseActiveWaves();
        a.attachWavePool(nullptr);
    }
    for (auto& a : akaiS3kEngines_)
    {
        a.releaseActiveWaves();
        a.attachWavePool(nullptr);
    }
    for (auto& z : akaiZ48Engines_)
    {
        z.releaseActiveWaves();
        z.attachWavePool(nullptr);
    }
    for (auto& r : rolandS7xxEngines_)
    {
        r.releaseActiveWaves();
        r.attachWavePool(nullptr);
    }
    wavePool_.clear();
}

void McxEngineRegistry::prepare(double sampleRate, int maxBlockSize) noexcept
{
    romplerPool_.prepare(sampleRate);
    for (int t = 0; t < typeCount_; ++t)
    {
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
        for (auto* inst : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (inst != nullptr)
                inst->reset();
        }
    }
}

int McxEngineRegistry::registerEngineType(const abd::engines::EngineDescriptor& desc,
                                          abd::engines::ISoundEngine* const* partInstances,
                                          int instanceCount,
                                          int requestedIndex) noexcept
{
    if (desc.typeId == nullptr || desc.typeId[0] == '\0')
        return -1;
    if (findEngineTypeIndex(desc.typeId) >= 0)
        return -1;
    if (requestedIndex >= 0)
    {
        if (requestedIndex >= kMaxEngineTypes || types_[static_cast<std::size_t>(requestedIndex)].occupied)
            return -1;
    }
    else if (typeCount_ >= kMaxEngineTypes)
    {
        return -1;
    }

    const int slotIdx = (requestedIndex >= 0) ? requestedIndex : typeCount_++;
    if (requestedIndex >= 0)
        typeCount_ = std::max(typeCount_, slotIdx + 1);
    auto& entry = types_[static_cast<std::size_t>(slotIdx)];
    entry.descriptor = desc;
    entry.partSlots.fill(nullptr);
    entry.occupied = true;

    if (partInstances != nullptr)
    {
        const int count = std::min(instanceCount, kNumParts);
        for (int i = 0; i < count; ++i)
            entry.partSlots[static_cast<std::size_t>(i)] = partInstances[i];
    }
    return slotIdx;
}

bool McxEngineRegistry::registerPartInstance(int typeIndex, int partIdx, abd::engines::ISoundEngine* instance) noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_ || partIdx < 0 || partIdx >= kNumParts)
        return false;
    types_[static_cast<std::size_t>(typeIndex)].partSlots[static_cast<std::size_t>(partIdx)] = instance;
    return true;
}

int McxEngineRegistry::findEngineTypeIndex(const char* typeId) const noexcept
{
    if (typeId == nullptr || typeId[0] == '\0')
        return -1;
    const std::string_view target(typeId);
    for (int t = 0; t < typeCount_; ++t)
    {
        const char* id = types_[static_cast<std::size_t>(t)].descriptor.typeId;
        if (id != nullptr && std::string_view(id) == target)
            return t;
    }
    return -1;
}

abd::engines::EngineDescriptor McxEngineRegistry::getTypeDescriptor(int typeIndex) const noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_)
        return {};
    return types_[static_cast<std::size_t>(typeIndex)].descriptor;
}

abd::engines::ISoundEngine* McxEngineRegistry::getInstanceForPart(int typeIndex, int partIdx) noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_ || partIdx < 0 || partIdx >= kNumParts)
        return nullptr;
    return types_[static_cast<std::size_t>(typeIndex)].partSlots[static_cast<std::size_t>(partIdx)];
}

const abd::engines::ISoundEngine* McxEngineRegistry::getInstanceForPart(int typeIndex, int partIdx) const noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_ || partIdx < 0 || partIdx >= kNumParts)
        return nullptr;
    return types_[static_cast<std::size_t>(typeIndex)].partSlots[static_cast<std::size_t>(partIdx)];
}

int McxEngineRegistry::findTypeIndexForInstance(const abd::engines::ISoundEngine* ptr) const noexcept
{
    if (ptr == nullptr)
        return -1;
    for (int t = 0; t < typeCount_; ++t)
    {
        for (const auto* s : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (s == ptr)
                return t;
        }
    }
    return -1;
}

abd::rompler::StructuredRomplerEngine& McxEngineRegistry::rompler(int partIdx) noexcept { return romplerEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::rompler::StructuredRomplerEngine& McxEngineRegistry::rompler(int partIdx) const noexcept { return romplerEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::La50SoundEngine& McxEngineRegistry::la50(int partIdx) noexcept { return la50Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::La50SoundEngine& McxEngineRegistry::la50(int partIdx) const noexcept { return la50Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::La50SoundEngine& McxEngineRegistry::cm32(int partIdx) noexcept { return cm32Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::La50SoundEngine& McxEngineRegistry::cm32(int partIdx) const noexcept { return cm32Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::La50SoundEngine& McxEngineRegistry::d110(int partIdx) noexcept { return d110Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::La50SoundEngine& McxEngineRegistry::d110(int partIdx) const noexcept { return d110Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::rompler::StructuredRomplerEngine& McxEngineRegistry::u220(int partIdx) noexcept { return u220Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::rompler::StructuredRomplerEngine& McxEngineRegistry::u220(int partIdx) const noexcept { return u220Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::rompler::StructuredRomplerEngine& McxEngineRegistry::d70(int partIdx) noexcept { return d70Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::rompler::StructuredRomplerEngine& McxEngineRegistry::d70(int partIdx) const noexcept { return d70Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::rompler::StructuredRomplerEngine& McxEngineRegistry::jv880(int partIdx) noexcept { return jv880Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::rompler::StructuredRomplerEngine& McxEngineRegistry::jv880(int partIdx) const noexcept { return jv880Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::Tb303SoundEngine& McxEngineRegistry::tb303(int partIdx) noexcept { return tb303Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::Tb303SoundEngine& McxEngineRegistry::tb303(int partIdx) const noexcept { return tb303Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::emax::EmaxSoundEngine& McxEngineRegistry::emax(int partIdx) noexcept { return emaxEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::emax::EmaxSoundEngine& McxEngineRegistry::emax(int partIdx) const noexcept { return emaxEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::eos::EmuEosSoundEngine& McxEngineRegistry::eos(int partIdx) noexcept { return eosEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::eos::EmuEosSoundEngine& McxEngineRegistry::eos(int partIdx) const noexcept { return eosEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::Tr808SoundEngine& McxEngineRegistry::tr808(int partIdx) noexcept { return tr808Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::Tr808SoundEngine& McxEngineRegistry::tr808(int partIdx) const noexcept { return tr808Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::Tr909SoundEngine& McxEngineRegistry::tr909(int partIdx) noexcept { return tr909Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::Tr909SoundEngine& McxEngineRegistry::tr909(int partIdx) const noexcept { return tr909Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::TrDigitalSoundEngine& McxEngineRegistry::trDigital(int partIdx) noexcept { return trDigitalEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::TrDigitalSoundEngine& McxEngineRegistry::trDigital(int partIdx) const noexcept { return trDigitalEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::MinMgSoundEngine& McxEngineRegistry::minmg(int partIdx) noexcept { return minmgEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::MinMgSoundEngine& McxEngineRegistry::minmg(int partIdx) const noexcept { return minmgEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::synth::akai_s56::AkaiS56SoundEngine& McxEngineRegistry::akaiS56(int partIdx) noexcept { return akaiS56Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::akai_s56::AkaiS56SoundEngine& McxEngineRegistry::akaiS56(int partIdx) const noexcept { return akaiS56Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::synth::akai_s950::AkaiS950SoundEngine& McxEngineRegistry::akaiS950(int partIdx) noexcept { return akaiS950Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::akai_s950::AkaiS950SoundEngine& McxEngineRegistry::akaiS950(int partIdx) const noexcept { return akaiS950Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }

abd::synth::akai_s3k::AkaiS3KSoundEngine& McxEngineRegistry::akaiS3k(int partIdx) noexcept { return akaiS3kEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::akai_s3k::AkaiS3KSoundEngine& McxEngineRegistry::akaiS3k(int partIdx) const noexcept { return akaiS3kEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::synth::akai_z48::AkaiZ48SoundEngine& McxEngineRegistry::akaiZ48(int partIdx) noexcept { return akaiZ48Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::akai_z48::AkaiZ48SoundEngine& McxEngineRegistry::akaiZ48(int partIdx) const noexcept { return akaiZ48Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::synth::roland_s7xx::RolandS7xxSoundEngine& McxEngineRegistry::rolandS7xx(int partIdx) noexcept { return rolandS7xxEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::roland_s7xx::RolandS7xxSoundEngine& McxEngineRegistry::rolandS7xx(int partIdx) const noexcept { return rolandS7xxEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::AbyssMindSoundEngine& McxEngineRegistry::abyssMind(int partIdx) noexcept { return abyssMindEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::AbyssMindSoundEngine& McxEngineRegistry::abyssMind(int partIdx) const noexcept { return abyssMindEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::MikroViusSoundEngine& McxEngineRegistry::mikroVius(int partIdx) noexcept { return mikroViusEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::MikroViusSoundEngine& McxEngineRegistry::mikroVius(int partIdx) const noexcept { return mikroViusEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::synth::mc303::Mc303SoundEngine& McxEngineRegistry::mc303(int partIdx) noexcept { return mc303Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::synth::mc303::Mc303SoundEngine& McxEngineRegistry::mc303(int partIdx) const noexcept { return mc303Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::emulator1::Emulator1SoundEngine& McxEngineRegistry::emulator1(int partIdx) noexcept { return emulator1Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::emulator1::Emulator1SoundEngine& McxEngineRegistry::emulator1(int partIdx) const noexcept { return emulator1Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
abd::engines::Pro008SoundEngine& McxEngineRegistry::pro008(int partIdx) noexcept { return pro008Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::Pro008SoundEngine& McxEngineRegistry::pro008(int partIdx) const noexcept { return pro008Engines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
std::size_t McxEngineRegistry::collectUnusedWaves() noexcept { return wavePool_.collectGarbage(&romplerPool_); }

} // namespace abdmcx
