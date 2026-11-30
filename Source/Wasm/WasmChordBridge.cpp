#include "WasmBridge.h"
#include "WasmInternal.h"
#include "../Sequencer/McxChordEngine.h"

#include <algorithm>

namespace
{
abdmcx::McxChordEngine gChordEngine {};
abdmcx::McxChordMemory gChordMemory {};

template <typename Enum>
[[nodiscard]] Enum boundedEnum(int value, int last) noexcept
{
    return static_cast<Enum>(std::clamp(value, 0, last));
}

[[nodiscard]] abdmcx::McxScaleType scaleFrom(int value) noexcept
{
    return boundedEnum<abdmcx::McxScaleType>(value, static_cast<int>(abdmcx::McxScaleType::Count) - 1);
}
[[nodiscard]] abdmcx::McxChordQuality qualityFrom(int value) noexcept
{
    return boundedEnum<abdmcx::McxChordQuality>(value, static_cast<int>(abdmcx::McxChordQuality::Count) - 1);
}
[[nodiscard]] abdmcx::McxChordVoicing voicingFrom(int value) noexcept
{
    return boundedEnum<abdmcx::McxChordVoicing>(value, static_cast<int>(abdmcx::McxChordVoicing::Count) - 1);
}
[[nodiscard]] abdmcx::McxStrumDirection directionFrom(int value) noexcept
{
    return boundedEnum<abdmcx::McxStrumDirection>(value, static_cast<int>(abdmcx::McxStrumDirection::Count) - 1);
}
} // namespace

extern "C"
{

void generateChordNotes(uint8_t rootMidiNote, int scaleType, int degree, int voicing, int inversion,
                        uint8_t* outNotes, int* outCount)
{
    if (outCount != nullptr) *outCount = 0;
    if (outNotes == nullptr || outCount == nullptr) return;

    const auto notes = abdmcx::McxChordEngine::generateChordNotes(
        rootMidiNote, scaleFrom(scaleType), static_cast<uint8_t>(std::clamp(degree, 1, 32)),
        voicingFrom(voicing), static_cast<int8_t>(std::clamp(inversion, 0, 2)));
    for (uint8_t i = 0; i < notes.count; ++i)
        outNotes[i] = notes.notes[i];
    *outCount = static_cast<int>(notes.count);
}

void strumChord(uint8_t rootMidiNote, int scaleType, int degree, int voicing, int inversion,
                int strumSpeedMs, int direction, float humanizeMs,
                uint8_t* outNotes, int32_t* outDelayTicks, int* outCount)
{
    if (outCount != nullptr) *outCount = 0;
    if (outNotes == nullptr || outDelayTicks == nullptr || outCount == nullptr) return;

    const auto notes = abdmcx::McxChordEngine::generateChordNotes(
        rootMidiNote, scaleFrom(scaleType), static_cast<uint8_t>(std::clamp(degree, 1, 32)),
        voicingFrom(voicing), static_cast<int8_t>(std::clamp(inversion, 0, 2)));
    abdmcx::McxStrumConfig cfg {};
    cfg.direction = directionFrom(direction);
    cfg.spacingMs = static_cast<float>(std::clamp(strumSpeedMs, 0, 2000));
    cfg.humanizeMs = std::clamp(humanizeMs, 0.0f, 50.0f);
    cfg.velocitySpread = 0.08f;
    cfg.bpm = abdmcx::wasm_internal::engine().getMasterTempoBpm();
    cfg.seed = 0x9E3779B9u;

    const auto sequence = gChordEngine.strum(notes, cfg, 100);
    for (uint8_t i = 0; i < sequence.count; ++i)
    {
        outNotes[i] = sequence.events[i].note;
        outDelayTicks[i] = sequence.events[i].delayTicks;
    }
    *outCount = static_cast<int>(sequence.count);
}

void setChordMemorySlot(int slotIdx, uint8_t rootMidiNote, int chordType, int voicing, int inversion)
{
    if (slotIdx < 0 || slotIdx >= static_cast<int>(abdmcx::kMcxChordMemorySlots)) return;
    abdmcx::McxChordDefinition def {};
    def.rootMidiNote = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(rootMidiNote), 0, 127));
    def.quality = qualityFrom(chordType);
    def.voicing = voicingFrom(voicing);
    def.inversion = static_cast<int8_t>(std::clamp(inversion, 0, 2));
    const auto notes = abdmcx::McxChordEngine::generateChordNotes(
        def.rootMidiNote, def.quality, def.voicing, def.inversion);
    (void)gChordMemory.store(static_cast<uint8_t>(slotIdx), def, &notes);
}

void getChordMemorySlot(int slotIdx, uint8_t* outRoot, int* outType, int* outVoicing, int* outInversion)
{
    if (outRoot != nullptr) *outRoot = 0u;
    if (outType != nullptr) *outType = 0;
    if (outVoicing != nullptr) *outVoicing = 0;
    if (outInversion != nullptr) *outInversion = 0;
    if (slotIdx < 0 || slotIdx >= static_cast<int>(abdmcx::kMcxChordMemorySlots)) return;
    const auto* slot = gChordMemory.get(static_cast<uint8_t>(slotIdx));
    if (slot == nullptr) return;
    if (outRoot != nullptr) *outRoot = slot->definition.rootMidiNote;
    if (outType != nullptr) *outType = static_cast<int>(slot->definition.quality);
    if (outVoicing != nullptr) *outVoicing = static_cast<int>(slot->definition.voicing);
    if (outInversion != nullptr) *outInversion = slot->definition.inversion;
}

void setHostSync(int enabled) noexcept
{
    abdmcx::wasm_internal::engine().setHostSyncEnabled(enabled != 0);
}

void setMasterTempo(float bpm) noexcept
{
    abdmcx::wasm_internal::engine().setMasterTempoBpm(bpm);
}

} // extern "C"
