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

    int slotIdx = requestedIndex;
    if (slotIdx < 0)
    {
        for (int i = 0; i < kMaxEngineTypes; ++i)
        {
            if (!types_[static_cast<std::size_t>(i)].occupied)
            {
                slotIdx = i;
                break;
            }
        }
        if (slotIdx < 0)
            return -1;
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
abd::engines::Sys1mSoundEngine& McxEngineRegistry::sys1m(int partIdx) noexcept { return sys1mEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }
const abd::engines::Sys1mSoundEngine& McxEngineRegistry::sys1m(int partIdx) const noexcept { return sys1mEngines_[static_cast<std::size_t>(std::clamp(partIdx, 0, kNumParts - 1))]; }

} // namespace abdmcx
