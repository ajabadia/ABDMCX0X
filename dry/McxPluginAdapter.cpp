// McxPluginAdapter.cpp — Ciclo de vida, MIDI, parámetros, audio y estado DAW para ABDMCX0X (JUCE-free).
#include "McxPluginAdapter.h"
#include "McxDryBridgeCommon.h"
#include "McxDryStateCodec.h"
#include "State/McxApvtsApplier.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace abdmcx {

McxPluginEngine::McxPluginEngine()
{
    const auto workingDir = resolveWorkingDir();
    writeDryDiagLog("init", "workingDir=" + workingDir);
    settings_.workingDirectory = workingDir;
    libraryService_.scanWorkingDir(settings_.workingDirectory);
    writeDryDiagLog("init", "items=" + std::to_string(libraryService_.getItems().size()));
    engine_.prepare(48000.0);
    for (std::size_t i = 0; i < abdmcx::kNumParameters; ++i)
        paramValues_[i] = abdmcx::kParameterDescriptors[i].defaultValue;
}

void McxPluginEngine::prepare(double sampleRate, int /*maxBlockSize*/) noexcept
{
    sampleRate_ = sampleRate > 100.0 ? sampleRate : 48000.0;
    engine_.prepare(sampleRate_);
}

void McxPluginEngine::reset() noexcept { engine_.reset(); }
const char* McxPluginEngine::getEngineTypeId() const noexcept { return "abdmcx0x"; }
const char* McxPluginEngine::getEngineDisplayName() const noexcept { return "ABDMCX0X"; }

const abd::engines::EngineControlInputDescriptor* McxPluginEngine::getControlInputDescriptors(
    std::size_t& outCount) const noexcept
{
    outCount = 0;
    return nullptr;
}

void McxPluginEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept
{
    if (ctx.bpm > 10.0) engine_.setMasterTempoBpm(static_cast<float>(ctx.bpm));
}

void McxPluginEngine::noteOn(int midiNote, float velocity01, float /*accent*/) noexcept
{
    engine_.routeMidiChannelNoteOn(1, std::clamp(midiNote, 0, 127), std::clamp(velocity01, 0.0f, 1.0f));
}

void McxPluginEngine::noteOff(int midiNote) noexcept
{
    engine_.routeMidiChannelNoteOff(1, std::clamp(midiNote, 0, 127));
}

void McxPluginEngine::allNotesOff() noexcept { engine_.allNotesOff(); }

void McxPluginEngine::setSustainPedal(bool down) noexcept
{
    for (int i = 0; i < McxEngine::kNumParts; ++i) engine_.setPartSustainPedal(i, down);
}

void McxPluginEngine::handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept
{
    if (!data || size == 0 || size > 3) return;
    const uint8_t st = data[0] & 0xF0;
    const int ch = static_cast<int>((data[0] & 0x0F) + 1);
    if (st == 0x80 || (st == 0x90 && size >= 3 && data[2] == 0))
        engine_.routeMidiChannelNoteOff(ch, data[1]);
    else if (st == 0x90 && size >= 3)
        engine_.routeMidiChannelNoteOn(ch, data[1], data[2] / 127.0f);
}

bool McxPluginEngine::renderBlock(float* outL, float* outR, int numSamples) noexcept
{
    if (!outL || numSamples <= 0) return true;
    float* right = outR ? outR : outL;

    UiMidiMsg msg {};
    while (midiQueue_.pop(msg))
    {
        const int ch = std::clamp(msg.part, 0, McxEngine::kNumParts - 1) + 1;
        if (msg.type == 0) engine_.routeMidiChannelNoteOn(ch, std::clamp(msg.note, 0, 127), msg.velocity);
        else if (msg.type == 1) engine_.routeMidiChannelNoteOff(ch, std::clamp(msg.note, 0, 127));
        else if (msg.type == 2) engine_.allNotesOff();
        else if (msg.type == 3) engine_.setMasterVolume(msg.velocity);
    }

    engine_.processAudio(outL, right, numSamples);
    float pkL = 0.0f, pkR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        pkL = std::max(pkL, std::abs(outL[i]));
        pkR = std::max(pkR, std::abs(right[i]));
    }
    lastPeakL_.store(pkL, std::memory_order_relaxed);
    lastPeakR_.store(pkR, std::memory_order_relaxed);
    const int voices = engine_.getActiveVoiceCount();
    lastActiveVoices_.store(voices, std::memory_order_relaxed);
    return voices > 0;
}

std::size_t McxPluginEngine::getParamCount() const noexcept { return abdmcx::kNumParameters; }

const abd::plugin::ParamDescriptor* McxPluginEngine::getParamDescriptors() const noexcept
{
    static const auto descs = [] {
        std::array<abd::plugin::ParamDescriptor, abdmcx::kNumParameters> arr {};
        for (std::size_t i = 0; i < abdmcx::kNumParameters; ++i)
        {
            const auto& src = abdmcx::kParameterDescriptors[i];
            arr[i] = { static_cast<std::uint32_t>(i), src.id, src.name, src.group,
                       src.minValue, src.maxValue, src.defaultValue, abd::plugin::kParamAutomatable };
        }
        return arr;
    }();
    return descs.data();
}

float McxPluginEngine::getParamByIndex(std::uint32_t index) const noexcept
{
    return index < abdmcx::kNumParameters ? paramValues_[index] : 0.0f;
}

void McxPluginEngine::setParamByIndex(std::uint32_t index, float value) noexcept
{
    if (index >= abdmcx::kNumParameters) return;
    paramValues_[index] = value;
    abdmcx::applyApvtsParamIndex(engine_, focusedPartIndex_, index, value);
}

bool McxPluginEngine::setParamByKey(std::string_view key, float value) noexcept
{
    for (std::uint32_t i = 0; i < abdmcx::kNumParameters; ++i)
    {
        const char* k = abdmcx::kParameterDescriptors[i].id;
        if (k && key == k) { setParamByIndex(i, value); return true; }
    }
    return false;
}

bool McxPluginEngine::getParamByKey(std::string_view key, float& outValue) const noexcept
{
    for (std::uint32_t i = 0; i < abdmcx::kNumParameters; ++i)
    {
        const char* k = abdmcx::kParameterDescriptors[i].id;
        if (k && key == k) { outValue = getParamByIndex(i); return true; }
    }
    return false;
}

std::string McxPluginEngine::serializeStateJson() const
{
    return serializeMcxDryStateJson(engine_, hardwareBridge_, paramValues_, abdmcx::kNumParameters);
}

bool McxPluginEngine::deserializeStateJson(std::string_view jsonText)
{
    return deserializeMcxDryStateJson(
        jsonText, engine_, hardwareBridge_, paramValues_, abdmcx::kNumParameters, focusedPartIndex_);
}

} // namespace abdmcx

namespace abd::plugin {

const PluginDescriptor& getPluginDescriptor()
{
    static const PluginDescriptor desc {
        "com.abdsynths.abdmcx0x", "ABDMCX0X", "ABD Synths", "https://abdsynths.com",
        "1.0.0", "ABDMCX0X Multi-Engine Groovebox Workstation", 'MCX0',
        1280, 800, true, true, 0 };
    return desc;
}

std::unique_ptr<IPluginEngine> createPluginEngine()
{
    return std::make_unique<abdmcx::McxPluginEngine>();
}

} // namespace abd::plugin
