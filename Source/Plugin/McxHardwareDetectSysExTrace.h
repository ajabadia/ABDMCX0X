/* ABDMCX0X -- SysEx trace and MIDI input tap for the hardware-detect bridge: hex framing, the throttled
   onNativeTelemetry trace and the MidiInputCallback that forwards incoming SysEx. Split out of
   McxHardwareDetectBridgeHelpers.h on 2026-11-29 to pay its line-limit debt; that header includes this
   one, so the JS event handler keeps calling these helpers unchanged. See
   DOCS/AUDITORIA_LIMITES_LINEAS.md */

#pragma once

#include <WebView2Bridge/JuceWebView2Component.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace abdmcx
{
namespace hwdetect
{

[[nodiscard]] inline std::vector<std::uint8_t> parseHexFrame(const juce::String& hex)
{
    std::vector<std::uint8_t> bytes;
    std::uint8_t value = 0;
    int digits = 0;
    for (int i = 0; i < hex.length(); ++i)
    {
        const auto ch = hex[i];
        if (ch == '0' && i + 1 < hex.length() && (hex[i + 1] == 'x' || hex[i + 1] == 'X')) { ++i; continue; }
        const auto digit = juce::CharacterFunctions::getHexDigitValue(ch);
        if (digit < 0) { digits = 0; continue; }
        value = static_cast<std::uint8_t>((value << 4) | digit);
        if (++digits == 2) { bytes.push_back(value); value = 0; digits = 0; }
    }
    return bytes;
}

[[nodiscard]] inline juce::String toHexFrame(const std::uint8_t* bytes, std::size_t length)
{
    static constexpr char kDigits[] = "0123456789ABCDEF";
    juce::String out;
    for (std::size_t i = 0; i < length; ++i)
    {
        if (i > 0) out += ' ';
        out += kDigits[(bytes[i] >> 4) & 0x0f];
        out += kDigits[bytes[i] & 0x0f];
    }
    return out;
}

inline void emitSysExTrace(abd::webview2::JuceWebView2Component* web, const juce::String& direction,
                           int portIndex, const juce::String& bytesHex)
{
    if (web == nullptr || bytesHex.isEmpty()) return;
    static juce::Atomic<juce::int64> lastAtMs { 0 };
    static juce::Atomic<juce::int64> lastHash { 0 };
    juce::int64 hash = 1469598103934665603ll;
    for (int i = 0; i < bytesHex.length(); ++i)
        hash = (hash ^ static_cast<juce::int64>(bytesHex[i])) * 1099511628211ll;
    const auto now = juce::Time::currentTimeMillis();
    if (now - lastAtMs.get() < 120 && hash == lastHash.get()) return;
    lastAtMs.set(now);
    lastHash.set(hash);

    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("type", "midiSysExTrace");
    obj->setProperty("direction", direction);
    obj->setProperty("portIndex", portIndex);
    obj->setProperty("bytesHex", bytesHex.substring(0, 288)); // 96 bytes max
    web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(obj.get()));
}

class SysExMonitor final : public juce::MidiInputCallback
{
public:
    void open(abd::webview2::JuceWebView2Component* target)
    {
        close();
        web_.store(target);
        const auto devices = juce::MidiInput::getAvailableDevices();
        for (int i = 0; i < devices.size(); ++i)
        {
            auto input = juce::MidiInput::openDevice(devices[i].identifier, this);
            if (input == nullptr) continue;
            input->start();
            ports_.emplace_back(devices[i].identifier, i + 1);
            inputs_.push_back(std::move(input));
        }
    }

    void close() noexcept
    {
        for (auto& input : inputs_) input->stop();
        inputs_.clear();
        ports_.clear();
        web_.store(nullptr);
    }

    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& msg) override
    {
        auto* target = web_.load();
        if (target == nullptr || !msg.isSysEx()) return;
        const int length = msg.getRawDataSize();
        if (length <= 0 || length > 96) return;
        int port = 0;
        if (source != nullptr)
        {
            const auto id = source->getDeviceInfo().identifier;
            for (const auto& entry : ports_)
                if (entry.first == id) { port = entry.second; break; }
        }
        const auto bytesHex = toHexFrame(msg.getRawData(), static_cast<std::size_t>(length));
        juce::MessageManager::callAsync([target, port, bytesHex]() {
            emitSysExTrace(target, "in", port, bytesHex);
        });
    }

private:
    std::atomic<abd::webview2::JuceWebView2Component*> web_ { nullptr };
    std::vector<std::unique_ptr<juce::MidiInput>> inputs_;
    std::vector<std::pair<juce::String, int>> ports_;
};

[[nodiscard]] inline SysExMonitor& sysExMonitor()
{
    static SysExMonitor monitor;
    return monitor;
}

} // namespace hwdetect
} // namespace abdmcx
