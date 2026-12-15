#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../Core/McxFactoryBank.h"
#include "McxBusLayoutHelpers.h"
#include "McxDawStateHelpers.h"
#include "McxHostTransportSync.h"
#include "McxProcessorStateHelpers.h"
#include "SynthEngines/AkaiS56/AkaiS56BankLoader.h"
#include "SynthEngines/AkaiS950/AkaiS950BankLoader.h"
#include "SynthEngines/AkaiS3K/AkaiS3KBankLoader.h"
#include "SynthEngines/AkaiZ48/AkaiZ48BankLoader.h"
#include "SynthEngines/Eos/EmuEosBankLoader.h"
#include "SynthEngines/Emulator1/Emulator1BankLoader.h"
#include "SynthEngines/AkaiS950/AkaiS950ProgramLoader.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace abdmcx {

namespace {
struct TryLockGuard {
    const juce::CriticalSection& lock;
    bool locked;
    explicit TryLockGuard(const juce::CriticalSection& l) noexcept : lock(l), locked(l.tryEnter()) {}
    ~TryLockGuard() noexcept { if (locked) lock.exit(); }
};
} // namespace

juce::AudioProcessor::BusesProperties McxAudioProcessor::createBusesProperties()
{
    auto props = BusesProperties().withOutput("Main Output", juce::AudioChannelSet::stereo(), true);
    for (int bus = 2; bus <= 16; ++bus)
        props = props.withOutput("Out " + juce::String(bus), juce::AudioChannelSet::stereo(), false);
    return props;
}

McxAudioProcessor::McxAudioProcessor()
    : AudioProcessor(createBusesProperties()),
      apvts_(*this, nullptr, "Parameters", createMcxParameterLayout()),
      hardwareBridge_(engine_) {
    McxFactoryBank::applyFactoryDefaults(engine_);
    settings_.loadFromDisk();
    updateSystemSettings(settings_);
    hydrateSharedContracts();

    for (const auto& desc : kParameterDescriptors) apvts_.addParameterListener(desc.id, this);
}

McxAudioProcessor::~McxAudioProcessor() {
    for (const auto& desc : kParameterDescriptors) apvts_.removeParameterListener(desc.id, this);
}

bool McxAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return isMcxBusesLayoutSupported(layouts);
}

void McxAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const double sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    currentSampleRate_.store(sr, std::memory_order_release);
    const auto block = static_cast<std::size_t>(std::max(64, samplesPerBlock));
    auxStemL_.assign(16u * block, 0.0f);
    auxStemR_.assign(16u * block, 0.0f);
    engine_.prepare(sr);
    hardwareBridge_.prepare(sr);
    uiCommandQueue_.clear();
    syncHostLatencyReport();
}

void McxAudioProcessor::releaseResources() {
    engine_.reset();
}

void McxAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int i = getTotalNumInputChannels(); i < totalOut; ++i) buffer.clear(i, 0, numSamples);

    const TryLockGuard rtLock(engineMutex_);
    if (!rtLock.locked) {
        buffer.clear();
        midiMessages.clear();
        return;
    }

    // Drain lock-free UI/WebView commands on audio thread (exact partIdx, zero allocations)
    drainCommandQueue(uiCommandQueue_, engine_, [this](std::uint32_t idx, float v) noexcept {
        applyApvtsIndexToEngine(idx, v);
    }, &pendingEngineStateMask_);

    syncHostPlayHeadToEngine(getPlayHead(), engine_);

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();
        const int ch1to16 = std::clamp(msg.getChannel(), 1, 16);
        if (msg.isNoteOn()) {
            engine_.routeMidiPortChannelNoteOn(0, ch1to16, msg.getNoteNumber(), msg.getFloatVelocity(), metadata.samplePosition);
        } else if (msg.isNoteOff()) {
            engine_.routeMidiPortChannelNoteOff(0, ch1to16, msg.getNoteNumber(), metadata.samplePosition);
        } else if (msg.isController()) {
            engine_.routeMidiPortChannelCc(0, ch1to16, msg.getControllerNumber(), msg.getControllerValue());
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            engine_.allNotesOff();
        }
        hardwareBridge_.processInboundMidiBuffer(
            msg.getRawData(), static_cast<std::size_t>(msg.getRawDataSize()), false, 0);
    }
    midiMessages.clear();

    nativeMidiRouter_.drainInboundToEngine(engine_, hardwareBridge_);

    float* left = buffer.getWritePointer(0);
    float* right = totalOut > 1 ? buffer.getWritePointer(1) : left;
    const auto auxMask = enabledAuxPartMask(*this);
    const bool stemsReady = auxStemL_.size() >= 16u * static_cast<std::size_t>(numSamples)
        && auxStemR_.size() >= 16u * static_cast<std::size_t>(numSamples);
    if (auxMask != 0ull && stemsReady) {
        clearPartStems(auxStemL_, auxStemR_, auxMask, numSamples);
        engine_.processAudio(left, right, numSamples, auxStemL_.data(), auxStemR_.data(), auxMask);
        copyAuxStemsToBuses(*this, buffer, auxStemL_, auxStemR_, auxMask, numSamples);
    } else {
        engine_.processAudio(left, right, numSamples);
    }
    hardwareBridge_.advanceBlock(numSamples);
    hardwareBridge_.getLatencyCompensator().process(left, right, numSamples);

    float peakL = 0.0f, peakR = 0.0f;
    for (int i = 0; i < numSamples; ++i) {
        peakL = std::max(peakL, std::abs(left[i]));
        peakR = std::max(peakR, std::abs(right[i]));
    }
    lastPeakL_.store(peakL, std::memory_order_relaxed);
    lastPeakR_.store(peakR, std::memory_order_relaxed);
    lastActiveVoices_.store(engine_.getActiveVoiceCount(), std::memory_order_relaxed);

    const auto pPeaks = engine_.getPartPeaks();
    const auto pMidiPeaks = engine_.getPartMidiPeaks();
    for (std::size_t p = 0; p < static_cast<std::size_t>(McxEngine::kNumParts); ++p) {
        lastPartPeaks_[p].store(pPeaks[p], std::memory_order_relaxed);
        lastPartMidiPeaks_[p].store(pMidiPeaks[p], std::memory_order_relaxed);
    }

    const int writeIdx = 1 - scopeReadBufferIndex_.load(std::memory_order_relaxed);
    auto& dst = scopeBuffers_[static_cast<std::size_t>(writeIdx)];
    const int copyN = std::min(numSamples, 128);
    for (int i = 0; i < copyN; ++i) dst[static_cast<std::size_t>(i)] = left[i];
    for (int i = copyN; i < 128; ++i) dst[static_cast<std::size_t>(i)] = 0.0f;
    scopeReadBufferIndex_.store(writeIdx, std::memory_order_release);

    McxMidiOutMessage outMsg{};
    while (hardwareBridge_.getOutboundQueue().pop(outMsg)) {
        if (outMsg.length > 0 && outMsg.length <= sizeof(outMsg.bytes)) {
            const int samplePos = std::clamp(outMsg.sampleOffset, 0, std::max(0, numSamples - 1));
            const bool isRealtime = (outMsg.length == 1 && outMsg.bytes[0] >= 0xF8u);
            if (outMsg.portIndex == 0 || isRealtime)
                midiMessages.addEvent(juce::MidiMessage(outMsg.bytes, static_cast<int>(outMsg.length)), samplePos);
            if (outMsg.portIndex >= 1 || isRealtime)
                nativeMidiRouter_.enqueueOutbound(outMsg);
        }
    }
}

std::size_t McxAudioProcessor::collectUnusedWaves() noexcept { const juce::ScopedLock sl(engineMutex_); return engine_.collectUnusedWaves(); }
int McxAudioProcessor::mountBankFromMemory(const std::uint8_t* data, std::size_t sizeBytes, const std::string& bankId) { return multiBankManager_.mountBankFromMemory(data, sizeBytes, bankId, true, &engine_.wavePool()); }
int McxAudioProcessor::mountBankFromFile(const std::string& filePath) { return multiBankManager_.mountBankFromFile(filePath, {}, &engine_.wavePool()); }
bool McxAudioProcessor::loadIndexedBankTone(int bankSlot, int toneIdx, int partIdx) { const juce::ScopedLock sl(engineMutex_); const bool ok = multiBankManager_.loadToneToPart(bankSlot, toneIdx, engine_, partIdx); if (ok) markEngineStateDirty(partIdx); return ok; }
bool McxAudioProcessor::loadIndexedBankKit(int bankSlot, int kitIdx, int partIdx) { const juce::ScopedLock sl(engineMutex_); const bool ok = multiBankManager_.loadDrumKitToPart(bankSlot, kitIdx, engine_, partIdx); if (ok) markEngineStateDirty(partIdx); return ok; }
bool McxAudioProcessor::assignIndexedBankWave(int bankSlot, int waveIdx, bool isDrumSlot, int targetIdx, int partIdx) { const juce::ScopedLock sl(engineMutex_); const bool ok = multiBankManager_.assignWaveToPart(bankSlot, waveIdx, isDrumSlot, targetIdx, engine_, partIdx); if (ok) markEngineStateDirty(partIdx); return ok; }

bool McxAudioProcessor::loadBankFromMemory(const std::uint8_t* data, std::size_t sizeBytes) {
    const int slot = mountBankFromMemory(data, sizeBytes);
    const auto* bank = multiBankManager_.getBank(slot);
    if (bank == nullptr) return false;
    const juce::ScopedLock sl(engineMutex_);
    engine_.allNotesOff();

    // Un banco convertido desde .AKP o desde disco S950 trae su propio bloque
    // data-only: no debe aplanarse como un tone de rompler genérico. Se carga en
    // la parte enfocada sin crear un McxRackEngineType nuevo.
    if (abd::synth::akai_s950::AkaiS950BankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "akai_s950_synth");
        (void)multiBankManager_.loadAkaiS950ProgramToPart(slot, engine_, part);
        markEngineStateDirty(part);
        markSessionStateDirty();
        return true;
    }
    if (abd::synth::akai_s3k::AkaiS3KBankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "akai_s3k_synth");
        (void)multiBankManager_.loadAkaiS3KProgramToPart(slot, engine_, part);
        markEngineStateDirty(part);
        markSessionStateDirty();
        return true;
    }
    if (abd::synth::akai_z48::AkaiZ48BankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "akai_z48_synth");
        (void)multiBankManager_.loadAkaiZ48ProgramToPart(slot, engine_, part);
        markEngineStateDirty(part);
        markSessionStateDirty();
        return true;
    }
    if (abd::emulator1::Emulator1BankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "emulator1_synth");
        const bool ok = multiBankManager_.loadEmulator1ProgramToPart(slot, engine_, part);
        if (ok) { markEngineStateDirty(part); markSessionStateDirty(); }
        return ok;
    }
    if (abd::eos::EmuEosBankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "eos_synth");
        const bool ok = multiBankManager_.loadEosProgramToPart(slot, engine_, part);
        if (ok) { markEngineStateDirty(part); markSessionStateDirty(); }
        return ok;
    }
    if (abd::synth::akai_s56::AkaiS56BankLoader::hasBlock(*bank)) {
        const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
        (void)engine_.selectPartEngineById(part, "akai_s56_synth");
        (void)multiBankManager_.loadAkaiProgramToPart(slot, engine_, part);
        markEngineStateDirty(part);
        markSessionStateDirty();
        return true;
    }

    if (bank->getDrumKitCount() > 0) (void)loadIndexedBankKit(slot, 0, 9);
    const int toneCount = bank->getToneCount();
    const int activeInitial = std::min(16, McxEngine::kNumParts);
    for (int i = 0; i < activeInitial; ++i)
        if (i != 9 && i < toneCount) (void)loadIndexedBankTone(slot, i, i);
    pendingEngineStateMask_.store(0xFFFFull, std::memory_order_release);
    markSessionStateDirty();
    return true;
}

bool McxAudioProcessor::loadAkaiS950DiskFromMemory(const std::uint8_t* data, std::size_t sizeBytes) {
    if (data == nullptr || sizeBytes == 0)
        return false;

    abd::synth::S950Disk disk;
    disk.adopt(std::vector<std::uint8_t>(data, data + sizeBytes));
    const abd::synth::DiskEntry* program = nullptr;
    for (int i = 0; i < disk.entryCount(); ++i) {
        const auto& entry = disk.entry(i);
        if (entry.type == 'P' && entry.chainOk && disk.keygroupCount(entry) > 0) {
            program = &entry;
            break;
        }
    }
    if (program == nullptr)
        return false;

    const juce::ScopedLock sl(engineMutex_);
    engine_.allNotesOff();
    const int part = std::clamp(engine_.getFocusedPart(), 0, McxEngine::kNumParts - 1);
    (void)engine_.selectPartEngineById(part, "akai_s950_synth");

    abd::synth::akai_s950::AkaiS950ProgramLoadReport report {};
    const bool ok = abd::synth::akai_s950::AkaiS950ProgramLoader::load(
        disk, *program, engine_.engineRegistry().akaiS950(part), &engine_.wavePool(), {}, &report);
    if (!ok)
        return false;

    (void)engine_.collectUnusedWaves();
    markEngineStateDirty(part);
    markSessionStateDirty();
    return true;
}

McxTelemetrySnapshot McxAudioProcessor::readTelemetrySnapshot() const noexcept {
    const TryLockGuard telLock(engineMutex_);
    if (!telLock.locked) return McxTelemetrySnapshot {};
    const int readIdx = scopeReadBufferIndex_.load(std::memory_order_acquire);
    return captureEngineTelemetry(
        engine_, static_cast<int>(focusedPartIndex_.load(std::memory_order_relaxed)),
        currentSampleRate_.load(std::memory_order_acquire), lastPeakL_.load(std::memory_order_relaxed),
        lastPeakR_.load(std::memory_order_relaxed), lastActiveVoices_.load(std::memory_order_relaxed),
        scopeBuffers_[static_cast<std::size_t>(readIdx)], lastPartPeaks_, lastPartMidiPeaks_);
}

juce::AudioProcessorEditor* McxAudioProcessor::createEditor() { return new McxAudioProcessorEditor(*this); }

void McxAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    const juce::ScopedLock sl(engineMutex_);
    flushPendingUiCommandsLocked();
    McxDawStateBankPayload payload;
    if (isDawBankBundleMode()) {
        payload.mode = "portable";
        payload.portableBase64 = packPortableBundleBase64(engine_, payload.portableBindingsJson);
        if (payload.portableBase64.isEmpty()) payload = McxDawStateBankPayload {};
    }
    if (payload.mode != "portable") {
        payload.mode = "reference";
        payload.refsJson = buildBankRefsJson(multiBankManager_);
        payload.bindingsJson = buildPartBindingsJson(engine_);
    }
    auto root = serializeProcessorStateTree(apvts_, engine_, hardwareBridge_, payload);
    appendMcxDawChordClockState(root, chordMemory_, engine_.isHostSyncEnabled());
    if (auto xml = root.createXml()) copyXmlToBinary(*xml, destData);
}

void McxAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xmlState = getXmlFromBinary(data, sizeInBytes);
    if (!xmlState) return;
    auto tree = juce::ValueTree::fromXml(*xmlState);
    if (!tree.isValid()) return;
    if (tree.hasType(apvts_.state.getType()))
    {
        apvts_.replaceState(tree);
        const juce::ScopedLock sl(engineMutex_);
        restoreMcxDawChordClockState(tree, chordMemory_, engine_, settings_.standaloneBpm);
        return;
    }
    const auto payload = readDawStateBankPayload(tree);
    {
        const juce::ScopedLock sl(engineMutex_);
        if (deserializeProcessorStateTree(tree, apvts_, engine_, hardwareBridge_))
            syncHostLatencyReport();
        restoreMcxDawChordClockState(tree, chordMemory_, engine_, settings_.standaloneBpm);
        restoreDawStateBankPayload(multiBankManager_, engine_, payload);
        nativeMidiRouter_.reconcileEngineDeviceNames(engine_);
    }
    portableBankBundle_.store(payload.mode == "portable", std::memory_order_release);
    pendingEngineStateMask_.store(~0ull, std::memory_order_release);
    markSongStateDirty();
    markSessionStateDirty();
}

} // namespace abdmcx

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new abdmcx::McxAudioProcessor(); }
