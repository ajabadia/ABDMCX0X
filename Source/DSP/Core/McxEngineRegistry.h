#pragma once

#include "McxTypes.h"
#include "SynthEngines/ISoundEngine.h"
#include "SynthEngines/AkaiS56/AkaiS56SoundEngine.h"
#include "SynthEngines/AkaiS950/AkaiS950SoundEngine.h"
#include "SynthEngines/AkaiS3K/AkaiS3KSoundEngine.h"
#include "SynthEngines/AkaiZ48/AkaiZ48SoundEngine.h"
#include "SynthEngines/RolandS7xx/RolandS7xxSoundEngine.h"
#include "SynthEngines/Emax/EmaxSoundEngine.h"
#include "SynthEngines/Eos/EmuEosSoundEngine.h"
#include "SynthEngines/Emulator1/Emulator1SoundEngine.h"
#include "SynthEngines/LinearArithmetic/La50SoundEngine.h"
#include "SynthEngines/Mcs48/Mcs48SoundEngine.h"
#include "SynthEngines/StructuredRompler/RomplerVoicePool.h"
#include "SynthEngines/StructuredRompler/RomplerWavePool.h"
#include "SynthEngines/StructuredRompler/StructuredRomplerEngine.h"
#include "SynthEngines/Tb303/Tb303SoundEngine.h"
#include "SynthEngines/TrDrums/Tr808SoundEngine.h"
#include "SynthEngines/TrDrums/Tr909SoundEngine.h"
#include "SynthEngines/TrDrums/TrDigitalSoundEngine.h"
#include "SynthEngines/MinMg/MinMgSoundEngine.h"
#include "SynthEngines/MikroVius/MikroViusSoundEngine.h"
#include "SynthEngines/Mc303/Mc303SoundEngine.h"
#include "SynthEngines/AbyssMind/AbyssMindSoundEngine.h"
#include "SynthEngines/Pro008/Pro008SoundEngine.h"
#include "SynthEngines/Sys1m/Sys1mSoundEngine.h"
#include "SynthEngines/Sys8/Sys8SoundEngine.h"
#include "SynthEngines/Matrix6k/Matrix6kSoundEngine.h"

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace abdmcx
{

/**
 * @brief Lightweight silent ISoundEngine slot representing external-only MIDI / placeholder tracks.
 * Publishes canonical semantic control inputs so TrackModRouter binds cleanly without audio CPU cost.
 */
class McxNullSoundEngine final : public abd::engines::ISoundEngine
{
public:
    static constexpr std::size_t kControlSlotCount = 8;

    void prepare(double sampleRate, int maxBlockSize) noexcept override;
    void reset() noexcept override;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override { return "external_midi"; }
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override { return "External MIDI / Silent Slot"; }
    [[nodiscard]] bool supportsDrumMode() const noexcept override { return true; }
    [[nodiscard]] abd::engines::EngineDescriptor getDescriptor() const noexcept override;

    [[nodiscard]] const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(std::size_t& outCount) const noexcept override;
    void setControlInputs(const float* valuesByDestId, std::size_t arraySize) noexcept override;
    void clearControlInputs() noexcept override;

    void setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept override;

    void noteOn(int midiNote, float velocity01, float accent01 = 0.0f) noexcept override;
    void noteOff(int midiNote) noexcept override;
    void allNotesOff() noexcept override;

    [[nodiscard]] bool renderBlock(float* outL, float* outR, int numSamples) noexcept override;

    [[nodiscard]] float getControlInputValue(std::size_t destId) const noexcept;
    [[nodiscard]] int getActiveNoteCount() const noexcept { return activeNotes_; }
    [[nodiscard]] double getSampleRate() const noexcept { return sampleRate_; }

private:
    double sampleRate_ { 44100.0 };
    int activeNotes_ { 0 };
    abd::engines::EngineTransportContext transportCtx_ {};
    std::array<float, kControlSlotCount> controlInputs_ {};
};

/**
 * @brief Multi-engine registry and pool host for the 64-part Groovebox.
 *
 * Pre-allocates the shared RomplerVoicePool, shared RomplerWavePool, and the 64 default
 * StructuredRomplerEngine instances upfront; the remaining 26 engine types are materialized
 * lazily per (typeIndex, partIdx) on demand (UI/loader/prewarmPartEngine) so startup stays fast.
 * Thread contract: processAudio(), incoming MIDI and switching between already-materialized
 * engines perform 0 heap allocations; first-time materialization is non-RT (prewarm if needed).
 */
class McxEngineRegistry
{
public:
    static constexpr int kNumParts = 64;
    static constexpr int kMaxEngineTypes = 64;

    // 00-09: Core & System
    static constexpr int kRomplerTypeIndex      = 0;
    static constexpr int kExternalMidiTypeIndex = 1;

    // 10-19: Analog & VA
    static constexpr int kMinMgTypeIndex        = 10;
    static constexpr int kPro008TypeIndex       = 11;
    static constexpr int kTb303TypeIndex        = 12;
    static constexpr int kAbyssMindTypeIndex    = 13;
    static constexpr int kMikroViusTypeIndex    = 14;
    static constexpr int kMcs48TypeIndex        = 15;
    static constexpr int kSys1mTypeIndex        = 16;
    static constexpr int kSys8TypeIndex         = 17;
    static constexpr int kMatrix6kTypeIndex     = 18;

    // 20-29: LA / Hybrid
    static constexpr int kLa50TypeIndex         = 20;
    static constexpr int kD110TypeIndex         = 21;
    static constexpr int kCm32TypeIndex         = 22;
    static constexpr int kD70TypeIndex          = 23;

    // 30-39: Romplers PCM
    static constexpr int kU220TypeIndex         = 30;
    static constexpr int kJv880TypeIndex        = 31;

    // 40-49: Samplers
    static constexpr int kEmulator1TypeIndex    = 40;
    static constexpr int kEmaxTypeIndex         = 41;
    static constexpr int kEosTypeIndex          = 42;
    static constexpr int kAkaiS950TypeIndex     = 43;
    static constexpr int kAkaiS3KTypeIndex      = 44;
    static constexpr int kAkaiS56TypeIndex      = 45;
    static constexpr int kAkaiZ48TypeIndex      = 46;
    static constexpr int kRolandS7xxTypeIndex   = 47;

    // 50-59: Drums & Groove
    static constexpr int kTr808TypeIndex        = 50;
    static constexpr int kTr909TypeIndex        = 51;
    static constexpr int kTrDigitalTypeIndex    = 52;
    static constexpr int kMc303TypeIndex        = 53;

    McxEngineRegistry() noexcept;
    ~McxEngineRegistry() noexcept;

    McxEngineRegistry(const McxEngineRegistry&) = delete;
    McxEngineRegistry& operator=(const McxEngineRegistry&) = delete;
    McxEngineRegistry(McxEngineRegistry&&) = delete;
    McxEngineRegistry& operator=(McxEngineRegistry&&) = delete;

    void prepare(double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;

    int registerEngineType(const abd::engines::EngineDescriptor& desc,
                           abd::engines::ISoundEngine* const* partInstances,
                           int instanceCount,
                           int requestedIndex = -1) noexcept;
    bool registerPartInstance(int typeIndex, int partIdx, abd::engines::ISoundEngine* instance) noexcept;

    [[nodiscard]] int getTypeCount() const noexcept { return typeCount_; }
    [[nodiscard]] std::size_t getMaterializedInstanceCount() const noexcept;
    [[nodiscard]] int findEngineTypeIndex(const char* typeId) const noexcept;
    [[nodiscard]] abd::engines::EngineDescriptor getTypeDescriptor(int typeIndex) const noexcept;
    [[nodiscard]] abd::engines::ISoundEngine* peekInstanceForPart(int typeIndex, int partIdx) const noexcept;
    [[nodiscard]] abd::engines::ISoundEngine* getInstanceForPart(int typeIndex, int partIdx) noexcept;
    [[nodiscard]] const abd::engines::ISoundEngine* getInstanceForPart(int typeIndex, int partIdx) const noexcept;
    [[nodiscard]] int findTypeIndexForInstance(const abd::engines::ISoundEngine* ptr) const noexcept;

    [[nodiscard]] abd::rompler::RomplerVoicePool& romplerPool() noexcept { return romplerPool_; }
    [[nodiscard]] const abd::rompler::RomplerVoicePool& romplerPool() const noexcept { return romplerPool_; }
    [[nodiscard]] abd::rompler::RomplerWavePool& wavePool() noexcept { return wavePool_; }
    [[nodiscard]] const abd::rompler::RomplerWavePool& wavePool() const noexcept { return wavePool_; }

    [[nodiscard]] abd::rompler::StructuredRomplerEngine& rompler(int partIdx) noexcept;
    [[nodiscard]] const abd::rompler::StructuredRomplerEngine& rompler(int partIdx) const noexcept;
    [[nodiscard]] abd::engines::La50SoundEngine& la50(int partIdx) noexcept;
    [[nodiscard]] abd::engines::La50SoundEngine& cm32(int partIdx) noexcept;
    [[nodiscard]] abd::engines::La50SoundEngine& d110(int partIdx) noexcept;
    [[nodiscard]] abd::rompler::StructuredRomplerEngine& u220(int partIdx) noexcept;
    [[nodiscard]] abd::rompler::StructuredRomplerEngine& d70(int partIdx) noexcept;
    [[nodiscard]] abd::rompler::StructuredRomplerEngine& jv880(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Tb303SoundEngine& tb303(int partIdx) noexcept;
    [[nodiscard]] abd::emax::EmaxSoundEngine& emax(int partIdx) noexcept;
    [[nodiscard]] abd::eos::EmuEosSoundEngine& eos(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Tr808SoundEngine& tr808(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Tr909SoundEngine& tr909(int partIdx) noexcept;
    [[nodiscard]] abd::engines::TrDigitalSoundEngine& trDigital(int partIdx) noexcept;
    [[nodiscard]] abd::engines::MinMgSoundEngine& minmg(int partIdx) noexcept;
    [[nodiscard]] abd::synth::akai_s56::AkaiS56SoundEngine& akaiS56(int partIdx) noexcept;
    [[nodiscard]] abd::synth::akai_s950::AkaiS950SoundEngine& akaiS950(int partIdx) noexcept;
    [[nodiscard]] abd::synth::akai_s3k::AkaiS3KSoundEngine& akaiS3k(int partIdx) noexcept;
    [[nodiscard]] abd::synth::akai_z48::AkaiZ48SoundEngine& akaiZ48(int partIdx) noexcept;
    [[nodiscard]] abd::synth::roland_s7xx::RolandS7xxSoundEngine& rolandS7xx(int partIdx) noexcept;
    [[nodiscard]] abd::engines::AbyssMindSoundEngine& abyssMind(int partIdx) noexcept;
    [[nodiscard]] abd::engines::MikroViusSoundEngine& mikroVius(int partIdx) noexcept;
    [[nodiscard]] abd::synth::mc303::Mc303SoundEngine& mc303(int partIdx) noexcept;
    [[nodiscard]] abd::emulator1::Emulator1SoundEngine& emulator1(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Pro008SoundEngine& pro008(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Sys1mSoundEngine& sys1m(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Sys8SoundEngine& sys8(int partIdx) noexcept;
    [[nodiscard]] abd::engines::Matrix6kSoundEngine& matrix6k(int partIdx) noexcept;
    [[nodiscard]] std::size_t collectUnusedWaves() noexcept;

private:
    struct RegisteredType
    {
        abd::engines::EngineDescriptor descriptor {};
        std::array<abd::engines::ISoundEngine*, kNumParts> partSlots {};
        bool occupied { false };
    };

    abd::engines::ISoundEngine* materializeBuiltinPart(int typeIndex, int partIdx) noexcept;

    // Destruction order dependency: pools MUST outlive all engines.
    abd::rompler::RomplerVoicePool romplerPool_ {};
    abd::rompler::RomplerWavePool wavePool_ {};
    std::vector<abd::rompler::StructuredRomplerEngine> romplerEngines_;
    std::array<std::unique_ptr<abd::rompler::StructuredRomplerEngine>, kNumParts> jv880Engines_ {};
    std::array<std::unique_ptr<McxNullSoundEngine>, kNumParts> externalMidiEngines_ {};
    std::array<std::unique_ptr<abd::engines::Mcs48SoundEngine>, kNumParts> mcs48Engines_ {};
    std::array<std::unique_ptr<abd::engines::La50SoundEngine>, kNumParts> la50Engines_ {};
    std::array<std::unique_ptr<abd::engines::La50SoundEngine>, kNumParts> cm32Engines_ {};
    std::array<std::unique_ptr<abd::engines::La50SoundEngine>, kNumParts> d110Engines_ {};
    std::array<std::unique_ptr<abd::rompler::StructuredRomplerEngine>, kNumParts> u220Engines_ {};
    std::array<std::unique_ptr<abd::rompler::StructuredRomplerEngine>, kNumParts> d70Engines_ {};
    std::array<std::unique_ptr<abd::engines::Tb303SoundEngine>, kNumParts> tb303Engines_ {};
    std::array<std::unique_ptr<abd::emax::EmaxSoundEngine>, kNumParts> emaxEngines_ {};
    std::array<std::unique_ptr<abd::eos::EmuEosSoundEngine>, kNumParts> eosEngines_ {};
    std::array<std::unique_ptr<abd::engines::Tr808SoundEngine>, kNumParts> tr808Engines_ {};
    std::array<std::unique_ptr<abd::engines::Tr909SoundEngine>, kNumParts> tr909Engines_ {};
    std::array<std::unique_ptr<abd::engines::TrDigitalSoundEngine>, kNumParts> trDigitalEngines_ {};
    std::array<std::unique_ptr<abd::engines::MinMgSoundEngine>, kNumParts> minmgEngines_ {};
    std::array<std::unique_ptr<abd::synth::akai_s56::AkaiS56SoundEngine>, kNumParts> akaiS56Engines_ {};
    std::array<std::unique_ptr<abd::synth::akai_s950::AkaiS950SoundEngine>, kNumParts> akaiS950Engines_ {};
    std::array<std::unique_ptr<abd::synth::akai_s3k::AkaiS3KSoundEngine>, kNumParts> akaiS3kEngines_ {};
    std::array<std::unique_ptr<abd::synth::akai_z48::AkaiZ48SoundEngine>, kNumParts> akaiZ48Engines_ {};
    std::array<std::unique_ptr<abd::synth::roland_s7xx::RolandS7xxSoundEngine>, kNumParts> rolandS7xxEngines_ {};
    std::array<std::unique_ptr<abd::engines::AbyssMindSoundEngine>, kNumParts> abyssMindEngines_ {};
    std::array<std::unique_ptr<abd::engines::MikroViusSoundEngine>, kNumParts> mikroViusEngines_ {};
    std::array<std::unique_ptr<abd::synth::mc303::Mc303SoundEngine>, kNumParts> mc303Engines_ {};
    std::array<std::unique_ptr<abd::emulator1::Emulator1SoundEngine>, kNumParts> emulator1Engines_ {};
    std::array<std::unique_ptr<abd::engines::Pro008SoundEngine>, kNumParts> pro008Engines_ {};
    std::array<std::unique_ptr<abd::engines::Sys1mSoundEngine>, kNumParts> sys1mEngines_ {};
    std::array<std::unique_ptr<abd::engines::Sys8SoundEngine>, kNumParts> sys8Engines_ {};
    std::array<std::unique_ptr<abd::engines::Matrix6kSoundEngine>, kNumParts> matrix6kEngines_ {};
    std::array<RegisteredType, kMaxEngineTypes> types_ {};
    int typeCount_ { 0 };
    bool prepared_ { false };
    double preparedSampleRate_ { 44100.0 };
    int preparedMaxBlockSize_ { 64 };
};

} // namespace abdmcx
