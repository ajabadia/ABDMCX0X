#pragma once
// McxPluginAdapter.h — abd::plugin::IPluginEngine adapter para ABDMCX0X (100 % JUCE-free).
// Límite < 200 líneas.
#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/SpscQueue.h"

#include "DSP/Core/McxEngine.h"
#include "Core/McxLibraryService.h"
#include "Core/McxMultiBankManager.h"
#include "Core/McxSystemSettings.h"
#include "Hardware/McxHardwareBridge.h"
#include "State/ParameterRegistry.gen.h"
#include "McxDryEngineBankBridge.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace abdmcx {

class McxPluginEngine final : public abd::plugin::IPluginEngine
{
public:
    McxPluginEngine();
    ~McxPluginEngine() override = default;

    void prepare(double sampleRate, int maxBlockSize) noexcept override;
    void reset() noexcept override;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override;
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override;
    [[nodiscard]] bool supportsDrumMode() const noexcept override { return false; }

    [[nodiscard]] const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(
        std::size_t& outCount) const noexcept override;
    void setControlInputs(const float*, std::size_t) noexcept override {}
    void clearControlInputs() noexcept override {}
    void setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept override;

    void noteOn(int midiNote, float velocity01, float accent = 0.0f) noexcept override;
    void noteOff(int midiNote) noexcept override;
    void allNotesOff() noexcept override;
    void setSustainPedal(bool down) noexcept override;
    void handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept override;

    [[nodiscard]] bool renderBlock(float* outL, float* outR, int numSamples) noexcept override;

    [[nodiscard]] std::size_t getParamCount() const noexcept override;
    [[nodiscard]] const abd::plugin::ParamDescriptor* getParamDescriptors() const noexcept override;
    [[nodiscard]] float getParamByIndex(std::uint32_t index) const noexcept override;
    void setParamByIndex(std::uint32_t index, float value) noexcept override;

    [[nodiscard]] bool setParamByKey(std::string_view key, float value) noexcept override;
    [[nodiscard]] bool getParamByKey(std::string_view key, float& outValue) const noexcept override;

    [[nodiscard]] std::string serializeStateJson() const override;
    bool deserializeStateJson(std::string_view jsonText) override;

    [[nodiscard]] std::uint32_t getLatencySamples() const noexcept override { return 0; }
    [[nodiscard]] std::uint32_t getTailSamples() const noexcept override { return 0; }

    std::string handleCustomBridgeCall(std::string_view method, std::string_view argsJson) override;
    [[nodiscard]] std::string getTelemetryJson() const override;

private:
    McxEngine engine_;
    McxHardwareBridge hardwareBridge_ { engine_ };
    McxLibraryService libraryService_;
    McxMultiBankManager bankManager_;
    McxSystemSettings settings_;
    double sampleRate_ { 48000.0 };
    std::atomic<std::uint32_t> focusedPartIndex_ { 0 };
    float paramValues_[abdmcx::kNumParameters] {};
    abd::plugin::SpscQueue<UiMidiMsg, 256> midiQueue_;
    std::atomic<int> lastActiveVoices_ { 0 };
    std::atomic<float> lastPeakL_ { 0.0f }, lastPeakR_ { 0.0f };
    std::array<std::atomic<float>, McxEngine::kNumParts> lastPartPeaks_ {}, lastPartMidiPeaks_ {};
};

} // namespace abdmcx
