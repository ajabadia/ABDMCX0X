#include "PluginProcessor.h"
#include "../Core/McxFactoryBank.h"
#include "../Core/McxParamRouter.h"
#include "../State/McxApvtsApplier.h"
#include "McxPatternJsonAdapter.h"

#include <algorithm>
#include <filesystem>
#include <string_view>

namespace abdmcx
{

void McxAudioProcessor::hydrateSharedContracts()
{
#ifdef ABDSHARED_CONTRACTS_DIR
    const juce::File contractsDir(ABDSHARED_CONTRACTS_DIR);
    if (contractsDir.isDirectory()) { hardwareBridge_.loadContractsDirectory(contractsDir.getFullPathName().toStdString()); return; }
#endif
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    if (const auto sib = exeDir.getChildFile("Contracts"); sib.isDirectory())
        hardwareBridge_.loadContractsDirectory(sib.getFullPathName().toStdString());
}

void McxAudioProcessor::enqueueUiNoteOn(int partIdx, int midiNote, float velocity)
{
    uiCommandQueue_.push({ McxUiCommand::Type::PartNoteOn, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), static_cast<std::uint8_t>(std::clamp(midiNote, 0, 127)), 0, -1, std::clamp(velocity, 0.01f, 1.0f) });
}
void McxAudioProcessor::enqueueUiNoteOff(int partIdx, int midiNote)
{
    uiCommandQueue_.push({ McxUiCommand::Type::PartNoteOff, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), static_cast<std::uint8_t>(std::clamp(midiNote, 0, 127)), 0, -1, 0.0f });
}
void McxAudioProcessor::enqueueUiAllNotesOff() { uiCommandQueue_.push({ McxUiCommand::Type::AllNotesOff, 0, 0, 0, -1, 0.0f }); }
void McxAudioProcessor::enqueuePartRoute(int partIdx, int routeMode, int midiChannel, int midiPort, int kind)
{
    uiCommandQueue_.push({ McxUiCommand::Type::SetPartRoute, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), static_cast<std::uint8_t>(std::clamp(routeMode, 0, 2)), static_cast<std::uint8_t>(std::clamp(midiChannel, 0, 16)), static_cast<std::int16_t>(midiPort), static_cast<float>(kind) });
}
void McxAudioProcessor::applyWebParam(int partIdx, int paramId, float value)
{
    if (partIdx >= 0 && partIdx < McxEngine::kNumParts) focusedPartIndex_.store(static_cast<uint32_t>(partIdx), std::memory_order_relaxed);
    uiCommandQueue_.push({ McxUiCommand::Type::SetPartParam, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), 0, 0, static_cast<std::int16_t>(paramId), value });
}
void McxAudioProcessor::setMasterVolumeLinear(float linearGain) { uiCommandQueue_.push({ McxUiCommand::Type::SetMasterVolume, 0, 0, 0, -1, linearGain }); }
void McxAudioProcessor::setTempoBpm(double bpm) { uiCommandQueue_.push({ McxUiCommand::Type::SetTempoBpm, 0, 0, 0, -1, static_cast<float>(bpm) }); }
void McxAudioProcessor::setSendBusMute(int busIdx, bool muted) { uiCommandQueue_.push({ McxUiCommand::Type::SetSendBusMute, 0, static_cast<std::uint8_t>(std::clamp(busIdx, 0, 3)), 0, -1, muted ? 1.0f : 0.0f }); }
void McxAudioProcessor::setLiveZeroLatency(bool enabled) { hardwareBridge_.getLatencyCompensator().setLiveZeroLatency(enabled); syncHostLatencyReport(); }
void McxAudioProcessor::enqueueTransportPlay(bool playing, bool resetToZero) { uiCommandQueue_.push({ McxUiCommand::Type::SetTransportPlay, 0, static_cast<std::uint8_t>(playing ? 1 : 0), static_cast<std::uint8_t>(resetToZero ? 1 : 0), -1, 0.0f }); }
void McxAudioProcessor::enqueueSequencerBars(int bars) { uiCommandQueue_.push({ McxUiCommand::Type::SetSequencerBars, 0, 0, 0, static_cast<std::int16_t>(std::clamp(bars, 1, 32)), 0.0f }); }
void McxAudioProcessor::enqueueSequencerGroove(int partIdx, int mode, int algorithm, int resolution, float swing50to75)
{
    uiCommandQueue_.push({ McxUiCommand::Type::SetSequencerGroove, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), static_cast<std::uint8_t>(mode), static_cast<std::uint8_t>(algorithm), static_cast<std::int16_t>(partIdx < 0 ? -1 : partIdx), swing50to75, static_cast<std::uint8_t>(resolution) });
}
void McxAudioProcessor::uploadPartPattern(int partIdx, const juce::DynamicObject& obj) { applyPatternDtoToEngine(engine_, partIdx, obj); }
void McxAudioProcessor::enqueuePartEngineType(int partIdx, int typeIndex) { uiCommandQueue_.push({ McxUiCommand::Type::SetPartEngineType, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), 0, 0, static_cast<std::int16_t>(typeIndex), 0.0f }); }
void McxAudioProcessor::enqueueLoadFactoryPreset(int partIdx, int presetIndex) { uiCommandQueue_.push({ McxUiCommand::Type::LoadPartFactoryPreset, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), 0, 0, static_cast<std::int16_t>(presetIndex), 0.0f }); }
void McxAudioProcessor::enqueuePartEngineParam(int partIdx, std::string_view key, float value) { uiCommandQueue_.push(McxUiCommand::makeEngineParamByKey(partIdx, key, value)); }
void McxAudioProcessor::markEngineStateDirty(int partIdx) noexcept { pendingEngineStateMask_.fetch_or(1ull << std::clamp(partIdx, 0, McxEngine::kNumParts - 1), std::memory_order_release); }
void McxAudioProcessor::setPartMidiDevice(int partIdx, bool isOutput, int portIndex, const std::string& deviceName)
{
    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    {
        const juce::ScopedLock sl(engineMutex_);
        auto& p = engine_.part(clampedPart);
        if (isOutput) { p.midiPortIndex = static_cast<std::uint8_t>(std::clamp(portIndex, 0, 31)); p.setMidiOutDeviceName(deviceName); }
        else { p.midiInPortIndex = static_cast<std::int16_t>(std::clamp(portIndex, -1, 31)); p.setMidiInDeviceName(deviceName); }
    }
    if (isOutput && portIndex >= 1) (void)nativeMidiRouter_.ensureOutputOpenByPortIndex(portIndex);
    else if (!isOutput && portIndex >= 1) (void)nativeMidiRouter_.ensureInputOpenByPortIndex(portIndex);
}
void McxAudioProcessor::flushPendingUiCommandsLocked() noexcept
{
    drainCommandQueue(uiCommandQueue_, engine_, [this](std::uint32_t idx, float v) noexcept { applyApvtsIndexToEngine(idx, v); }, &pendingEngineStateMask_);
}
void McxAudioProcessor::syncHostLatencyReport() { setLatencySamples(static_cast<int>(hardwareBridge_.getLatencyCompensator().getEffectiveDelaySamples())); }
void McxAudioProcessor::resetToFactory() { const juce::ScopedLock sl(engineMutex_); engine_.reset(); McxFactoryBank::applyFactoryDefaults(engine_); markSessionStateDirty(); }
void McxAudioProcessor::enqueueResetToFactory(int partIdx)
{
    uiCommandQueue_.push({ McxUiCommand::Type::ResetToFactory, static_cast<std::uint8_t>(std::clamp(partIdx, 0, McxEngine::kNumParts - 1)), 0, 0, -1, 0.0f });
    markSongStateDirty(); markSessionStateDirty();
}

void McxAudioProcessor::rescanMidiLearnProfiles()
{
    std::string factoryDir;
#ifdef MCX_MIDILEARN_DIR
    const juce::File compiledDir(MCX_MIDILEARN_DIR);
    if (compiledDir.isDirectory()) factoryDir = compiledDir.getFullPathName().toStdString();
#endif
    if (factoryDir.empty())
    {
        const auto sib = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getChildFile("MidiLearn");
        if (sib.isDirectory()) factoryDir = sib.getFullPathName().toStdString();
    }
    const std::string workingMl = settings_.workingDirectory.empty()
        ? std::string() : (std::filesystem::path(settings_.workingDirectory) / "MidiLearn").string();
    (void)midiLearnLibrary_.scanDirectories(workingMl, factoryDir, true);
}

void McxAudioProcessor::updateSystemSettings(const McxSystemSettings& next)
{
    settings_ = next;
    settings_.maxPolyphony = std::clamp(settings_.maxPolyphony, 8, 64);
    settings_.masterTuneHz = std::clamp(settings_.masterTuneHz, 415.0f, 466.0f);
    settings_.standaloneBpm = std::clamp(settings_.standaloneBpm, 40.0f, 240.0f);
    if (!settings_.workingDirectory.empty()) { McxSystemSettings::ensureWorkingDirScaffold(settings_.workingDirectory); libraryService_.scanWorkingDir(settings_.workingDirectory); }
    rescanMidiLearnProfiles();
    {
        const juce::ScopedLock sl(engineMutex_);
        engine_.setMaxPolyphony(settings_.maxPolyphony);
        engine_.setMasterTuneHz(settings_.masterTuneHz);
        engine_.setMasterTempoBpm(settings_.standaloneBpm);
    }
    settings_.saveToDisk();
}

void McxAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    const std::string_view idView(parameterID.toRawUTF8());
    std::int16_t foundIdx = -1;
    for (const auto& d : kParameterDescriptors)
        if (idView == d.id) { foundIdx = static_cast<std::int16_t>(d.index); break; }
    if (foundIdx < 0) return;
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm != nullptr && mm->isThisTheMessageThread())
        uiCommandQueue_.push({ McxUiCommand::Type::SetApvtsParam, 0, 0, 0, foundIdx, newValue });
    else
        applyApvtsIndexToEngine(static_cast<std::uint32_t>(foundIdx), newValue);
}

void McxAudioProcessor::applyApvtsIndexToEngine(std::uint32_t paramIdx, float value) noexcept
{
    applyApvtsParamIndex(engine_, focusedPartIndex_, paramIdx, value);
}

} // namespace abdmcx
