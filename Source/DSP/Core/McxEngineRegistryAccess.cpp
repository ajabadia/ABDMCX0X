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

template <typename EngineT, typename InitFn>
EngineT& ensureSlot(std::array<std::unique_ptr<EngineT>, McxEngineRegistry::kNumParts>& arr,
                    abd::engines::ISoundEngine*& slotPtr,
                    int partIdx,
                    bool prepared,
                    double sampleRate,
                    int maxBlockSize,
                    InitFn&& initFn) noexcept
{
    const int clamped = std::clamp(partIdx, 0, McxEngineRegistry::kNumParts - 1);
    auto& up = arr[static_cast<std::size_t>(clamped)];
    if (up == nullptr)
    {
        up = std::make_unique<EngineT>();
        initFn(*up, clamped);
        slotPtr = up.get();
        if (prepared)
            up->prepare(sampleRate, maxBlockSize);
    }
    return *up;
}
} // namespace

void McxNullSoundEngine::prepare(double sampleRate, int /*maxBlockSize*/) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 44100.0;
    reset();
}

void McxNullSoundEngine::reset() noexcept { activeNotes_ = 0; controlInputs_.fill(0.0f); }
abd::engines::EngineDescriptor McxNullSoundEngine::getDescriptor() const noexcept { return { getEngineTypeId(), getEngineDisplayName(), true, false, McxEngineRegistry::kNumParts }; }
const abd::engines::EngineControlInputDescriptor* McxNullSoundEngine::getControlInputDescriptors(std::size_t& outCount) const noexcept { outCount = sizeof(kNullControlInputs) / sizeof(kNullControlInputs[0]); return kNullControlInputs; }
void McxNullSoundEngine::setControlInputs(const float* valuesByDestId, std::size_t arraySize) noexcept
{
    if (valuesByDestId == nullptr) return;
    const std::size_t limit = std::min(arraySize, kControlSlotCount);
    for (std::size_t i = 0; i < limit; ++i) controlInputs_[i] = std::clamp(valuesByDestId[i], -1.0f, 1.0f);
}
void McxNullSoundEngine::clearControlInputs() noexcept { controlInputs_.fill(0.0f); }
void McxNullSoundEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept { transportCtx_ = ctx; }
void McxNullSoundEngine::noteOn(int /*midiNote*/, float /*velocity01*/, float /*accent01*/) noexcept { ++activeNotes_; }
void McxNullSoundEngine::noteOff(int /*midiNote*/) noexcept { activeNotes_ = std::max(0, activeNotes_ - 1); }
void McxNullSoundEngine::allNotesOff() noexcept { activeNotes_ = 0; }
bool McxNullSoundEngine::renderBlock(float* /*outL*/, float* /*outR*/, int /*numSamples*/) noexcept { return false; }
float McxNullSoundEngine::getControlInputValue(std::size_t destId) const noexcept { return (destId < kControlSlotCount) ? controlInputs_[destId] : 0.0f; }

int McxEngineRegistry::registerEngineType(const abd::engines::EngineDescriptor& desc,
                                          abd::engines::ISoundEngine* const* partInstances,
                                          int instanceCount,
                                          int requestedIndex) noexcept
{
    if (desc.typeId == nullptr || desc.typeId[0] == '\0' || findEngineTypeIndex(desc.typeId) >= 0)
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

    int slotIdx = requestedIndex;
    if (slotIdx < 0)
    {
        for (int i = 0; i < kMaxEngineTypes; ++i)
        {
            if (!types_[static_cast<std::size_t>(i)].occupied) { slotIdx = i; break; }
        }
        if (slotIdx < 0) return -1;
    }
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

std::size_t McxEngineRegistry::getMaterializedInstanceCount() const noexcept
{
    std::size_t total = 0;
    for (int t = 0; t < typeCount_; ++t)
    {
        if (!types_[static_cast<std::size_t>(t)].occupied)
            continue;
        for (const auto* s : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (s != nullptr) ++total;
        }
    }
    return total;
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
    return (typeIndex >= 0 && typeIndex < typeCount_) ? types_[static_cast<std::size_t>(typeIndex)].descriptor : abd::engines::EngineDescriptor {};
}

abd::engines::ISoundEngine* McxEngineRegistry::peekInstanceForPart(int typeIndex, int partIdx) const noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_ || partIdx < 0 || partIdx >= kNumParts)
        return nullptr;
    return types_[static_cast<std::size_t>(typeIndex)].partSlots[static_cast<std::size_t>(partIdx)];
}

abd::engines::ISoundEngine* McxEngineRegistry::getInstanceForPart(int typeIndex, int partIdx) noexcept
{
    if (auto* existing = peekInstanceForPart(typeIndex, partIdx))
        return existing;
    return materializeBuiltinPart(typeIndex, partIdx);
}

const abd::engines::ISoundEngine* McxEngineRegistry::getInstanceForPart(int typeIndex, int partIdx) const noexcept
{
    return peekInstanceForPart(typeIndex, partIdx);
}

int McxEngineRegistry::findTypeIndexForInstance(const abd::engines::ISoundEngine* ptr) const noexcept
{
    if (ptr == nullptr) return -1;
    for (int t = 0; t < typeCount_; ++t)
    {
        for (const auto* s : types_[static_cast<std::size_t>(t)].partSlots)
        {
            if (s == ptr) return t;
        }
    }
    return -1;
}

abd::engines::ISoundEngine* McxEngineRegistry::materializeBuiltinPart(int typeIndex, int partIdx) noexcept
{
    if (typeIndex < 0 || typeIndex >= typeCount_ || partIdx < 0 || partIdx >= kNumParts)
        return nullptr;
    auto& slot = types_[static_cast<std::size_t>(typeIndex)].partSlots[static_cast<std::size_t>(partIdx)];
    switch (typeIndex)
    {
        case kRomplerTypeIndex:      return &rompler(partIdx);
        case kExternalMidiTypeIndex: return &ensureSlot(externalMidiEngines_, slot, partIdx, prepared_, preparedSampleRate_, preparedMaxBlockSize_, [](auto&, int) noexcept {});
        case kMinMgTypeIndex:        return &minmg(partIdx);
        case kPro008TypeIndex:       return &pro008(partIdx);
        case kTb303TypeIndex:        return &tb303(partIdx);
        case kAbyssMindTypeIndex:    return &abyssMind(partIdx);
        case kMikroViusTypeIndex:    return &mikroVius(partIdx);
        case kMcs48TypeIndex:        return &ensureSlot(mcs48Engines_, slot, partIdx, prepared_, preparedSampleRate_, preparedMaxBlockSize_, [](auto&, int) noexcept {});
        case kSys1mTypeIndex:        return &sys1m(partIdx);
        case kSys8TypeIndex:         return &sys8(partIdx);
        case kMatrix6kTypeIndex:     return &matrix6k(partIdx);
        case kLa50TypeIndex:         return &la50(partIdx);
        case kD110TypeIndex:         return &d110(partIdx);
        case kCm32TypeIndex:         return &cm32(partIdx);
        case kD70TypeIndex:          return &d70(partIdx);
        case kU220TypeIndex:         return &u220(partIdx);
        case kJv880TypeIndex:        return &jv880(partIdx);
        case kEmulator1TypeIndex:    return &emulator1(partIdx);
        case kEmaxTypeIndex:         return &emax(partIdx);
        case kEosTypeIndex:          return &eos(partIdx);
        case kAkaiS950TypeIndex:     return &akaiS950(partIdx);
        case kAkaiS3KTypeIndex:      return &akaiS3k(partIdx);
        case kAkaiS56TypeIndex:      return &akaiS56(partIdx);
        case kAkaiZ48TypeIndex:      return &akaiZ48(partIdx);
        case kRolandS7xxTypeIndex:   return &rolandS7xx(partIdx);
        case kTr808TypeIndex:        return &tr808(partIdx);
        case kTr909TypeIndex:        return &tr909(partIdx);
        case kTrDigitalTypeIndex:    return &trDigital(partIdx);
        case kMc303TypeIndex:        return &mc303(partIdx);
        default:                     return nullptr;
    }
}

#define MCX_SLOT(typeIdx) types_[static_cast<std::size_t>(typeIdx)].partSlots[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]
#define MCX_DEF_LAZY(Name, EngineT, Arr, TypeIdx, InitBody) \
    EngineT& McxEngineRegistry::Name(int partIdx) noexcept { \
        return ensureSlot(Arr, MCX_SLOT(TypeIdx), partIdx, prepared_, preparedSampleRate_, preparedMaxBlockSize_, \
                          [this](EngineT& e, int i) noexcept { InitBody }); \
    }

abd::rompler::StructuredRomplerEngine& McxEngineRegistry::rompler(int partIdx) noexcept { return romplerEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::rompler::StructuredRomplerEngine& McxEngineRegistry::rompler(int partIdx) const noexcept { return romplerEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }

MCX_DEF_LAZY(la50, abd::engines::La50SoundEngine, la50Engines_, kLa50TypeIndex, (void)i; e.setDeferKernelUntilActive(true); e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(cm32, abd::engines::La50SoundEngine, cm32Engines_, kCm32TypeIndex, (void)i; e.configureAsCm32(); e.setDeferKernelUntilActive(true); e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(d110, abd::engines::La50SoundEngine, d110Engines_, kD110TypeIndex, (void)i; e.configureAsD110(); e.setDeferKernelUntilActive(true); e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(u220, abd::rompler::StructuredRomplerEngine, u220Engines_, kU220TypeIndex, e.attachVoicePool(&romplerPool_, i); e.attachWavePool(&wavePool_); e.configureAsU220();)
MCX_DEF_LAZY(d70, abd::rompler::StructuredRomplerEngine, d70Engines_, kD70TypeIndex, e.attachVoicePool(&romplerPool_, i); e.attachWavePool(&wavePool_); e.configureAsD70();)
MCX_DEF_LAZY(jv880, abd::rompler::StructuredRomplerEngine, jv880Engines_, kJv880TypeIndex, e.attachVoicePool(&romplerPool_, i); e.attachWavePool(&wavePool_); e.configureAsJv880();)
MCX_DEF_LAZY(tb303, abd::engines::Tb303SoundEngine, tb303Engines_, kTb303TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(emax, abd::emax::EmaxSoundEngine, emaxEngines_, kEmaxTypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(eos, abd::eos::EmuEosSoundEngine, eosEngines_, kEosTypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(tr808, abd::engines::Tr808SoundEngine, tr808Engines_, kTr808TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(tr909, abd::engines::Tr909SoundEngine, tr909Engines_, kTr909TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(trDigital, abd::engines::TrDigitalSoundEngine, trDigitalEngines_, kTrDigitalTypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(minmg, abd::engines::MinMgSoundEngine, minmgEngines_, kMinMgTypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(akaiS56, abd::synth::akai_s56::AkaiS56SoundEngine, akaiS56Engines_, kAkaiS56TypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(akaiS950, abd::synth::akai_s950::AkaiS950SoundEngine, akaiS950Engines_, kAkaiS950TypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(akaiS3k, abd::synth::akai_s3k::AkaiS3KSoundEngine, akaiS3kEngines_, kAkaiS3KTypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(akaiZ48, abd::synth::akai_z48::AkaiZ48SoundEngine, akaiZ48Engines_, kAkaiZ48TypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(rolandS7xx, abd::synth::roland_s7xx::RolandS7xxSoundEngine, rolandS7xxEngines_, kRolandS7xxTypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(abyssMind, abd::engines::AbyssMindSoundEngine, abyssMindEngines_, kAbyssMindTypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(mikroVius, abd::engines::MikroViusSoundEngine, mikroViusEngines_, kMikroViusTypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(mc303, abd::synth::mc303::Mc303SoundEngine, mc303Engines_, kMc303TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(emulator1, abd::emulator1::Emulator1SoundEngine, emulator1Engines_, kEmulator1TypeIndex, (void)i; e.attachWavePool(&wavePool_);)
MCX_DEF_LAZY(pro008, abd::engines::Pro008SoundEngine, pro008Engines_, kPro008TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(sys1m, abd::engines::Sys1mSoundEngine, sys1mEngines_, kSys1mTypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(sys8, abd::engines::Sys8SoundEngine, sys8Engines_, kSys8TypeIndex, (void)e; (void)i;)
MCX_DEF_LAZY(matrix6k, abd::engines::Matrix6kSoundEngine, matrix6kEngines_, kMatrix6kTypeIndex, (void)e; (void)i;)

#undef MCX_DEF_LAZY
#undef MCX_SLOT

} // namespace abdmcx
