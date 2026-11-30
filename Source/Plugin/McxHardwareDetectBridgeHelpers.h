#pragma once

#include "PluginProcessor.h"
#include "McxHardwareDetectSysExTrace.h"
#include <WebView2Bridge/JuceWebView2Component.h>
#include <HardwareMidiDetect/HardwareContractRegistry.h>
#include <HardwareMidiDetect/HardwareMidiDetector.h>
#include <HardwareMidiDetect/MidiEndpointSafetyPolicy.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace abdmcx
{
namespace hwdetect
{

[[nodiscard]] inline juce::File resolveHardwareContractsDir()
{
#ifdef ABDSHARED_CONTRACTS_DIR
    const juce::File compiledDir(ABDSHARED_CONTRACTS_DIR);
    if (compiledDir.isDirectory()) return compiledDir;
#endif
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    if (const auto sibling = exeDir.getChildFile("Contracts"); sibling.isDirectory()) return sibling;
    return juce::File::getCurrentWorkingDirectory().getChildFile("ABDShared").getChildFile("Contracts");
}

[[nodiscard]] inline std::vector<abd::hwid::HardwareContract> loadHardwareContracts()
{
    abd::hwid::HardwareContractRegistry registry;
    (void)registry.loadContractsFromDirectory(resolveHardwareContractsDir());
    return registry.getContracts();
}

[[nodiscard]] inline juce::var contractToVar(const abd::hwid::HardwareContract& c)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("hardwareId", juce::String(c.id));
    obj->setProperty("displayName", juce::String(c.displayName));
    obj->setProperty("manufacturer", juce::String(c.midiIdentity.manufacturer));
    obj->setProperty("model", juce::String(c.midiIdentity.model));
    obj->setProperty("manufacturerIdHex", juce::String(c.midiIdentity.manufacturerIdHex));
    obj->setProperty("familyIdHex", juce::String(c.midiIdentity.familyIdHex));
    obj->setProperty("modelIdHex", juce::String(c.midiIdentity.modelIdHex));
    obj->setProperty("sysexHeaderHex", juce::String(c.midiIdentity.sysexHeaderHex));
    obj->setProperty("autoDetectSysEx", juce::String(c.autoDetectSysEx));
    juce::Array<juce::var> ports;
    for (const auto& name : c.midiIdentity.portNameMatches) ports.add(juce::String(name));
    obj->setProperty("portNameMatches", juce::var(ports));
    return juce::var(obj.get());
}

[[nodiscard]] inline int findMidiInputIndex(const juce::String& name)
{
    const auto devices = juce::MidiInput::getAvailableDevices();
    for (int i = 0; i < devices.size(); ++i)
        if (devices[i].name == name) return i;
    return -1;
}

[[nodiscard]] inline juce::var discoveredToVar(const abd::hwid::DiscoveredDevice& d)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("hardwareId", juce::String(d.hardwareId));
    obj->setProperty("displayName", juce::String(d.displayName));
    obj->setProperty("manufacturer", juce::String(d.manufacturer));
    obj->setProperty("model", juce::String(d.model));
    obj->setProperty("portIndex", d.portIndex + 1);
    const int inIdx = findMidiInputIndex(d.inDevice.name);
    obj->setProperty("inPortIndex", inIdx < 0 ? -1 : inIdx + 1);
    obj->setProperty("midiChannel", static_cast<int>(d.midiChannel));
    obj->setProperty("deviceId", static_cast<int>(d.deviceId));
    obj->setProperty("identityState", static_cast<int>(d.identityState));
    obj->setProperty("isSysExVerified", d.isSysExVerified);
    obj->setProperty("endpointKind", juce::String(abd::hwid::getEndpointKindLabel(d.endpointKind)));
    return juce::var(obj.get());
}

[[nodiscard]] inline juce::var buildHardwareContractsCatalog(const std::vector<abd::hwid::HardwareContract>& contracts)
{
    juce::DynamicObject::Ptr payload = new juce::DynamicObject();
    payload->setProperty("type", "hardwareContractsCatalog");
    juce::Array<juce::var> items;
    for (const auto& c : contracts) items.add(contractToVar(c));
    payload->setProperty("contracts", juce::var(items));
    return juce::var(payload.get());
}

[[nodiscard]] inline juce::var buildHardwareScanResult(const std::vector<abd::hwid::DiscoveredDevice>& found,
                                                      int requestedTimeoutMs)
{
    juce::DynamicObject::Ptr payload = new juce::DynamicObject();
    payload->setProperty("type", "hardwareScanResult");
    payload->setProperty("timeoutMs", requestedTimeoutMs);
    payload->setProperty("identityInquiryEnabled", false);
    juce::Array<juce::var> items;
    for (const auto& d : found) items.add(discoveredToVar(d));
    payload->setProperty("devices", juce::var(items));
    return juce::var(payload.get());
}

inline void emitHardwareCatalog(abd::webview2::JuceWebView2Component* web)
{
    if (web == nullptr) return;
    web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildHardwareContractsCatalog(loadHardwareContracts()));
}

inline bool handleHardwareDetectJsEvent(McxAudioProcessor& proc,
                                        abd::webview2::JuceWebView2Component* web,
                                        const juce::String& type,
                                        const juce::DynamicObject& obj)
{
    using namespace abd::hwid;
    if (type == "getHardwareContractsCatalog") { emitHardwareCatalog(web); return true; }
    if (type == "openSysExMonitor") { sysExMonitor().open(web); return true; }
    if (type == "closeSysExMonitor") { sysExMonitor().close(); return true; }
    if (type == "scanHardwareMidi")
    {
        const auto contracts = loadHardwareContracts();
        HardwareMidiDetector detector(contracts);
        DetectionConfig config;
        config.maxResults = 32;
        config.autoSelectIfSingle = false;
        config.includeHeuristic = true;
        config.requireSysExVerified = false;
        config.performIdentityInquiry = false; // no broadcast without explicit opt-in
        const int timeoutMs = juce::jlimit(50, 600, static_cast<int>(obj.getProperty("timeoutMs")) == 0
                                              ? 250 : static_cast<int>(obj.getProperty("timeoutMs")));
        const auto found = detector.scanAllPorts(config, timeoutMs);
        if (web != nullptr)
        {
            emitHardwareCatalog(web);
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildHardwareScanResult(found, timeoutMs));
        }
        return true;
    }
    if (type == "probeHardwareMidiPort")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const int portIndex = static_cast<int>(obj.getProperty("portIndex"));
        const auto direction = obj.getProperty("direction").toString();
        const auto deviceName = obj.getProperty("deviceName").toString();
        const auto hardwareId = obj.getProperty("hardwareProfileId").toString();
        MidiEndpointSafetyPolicy policy; // manual routing allows virtual endpoints; no SysEx broadcast
        DefaultMidiEndpointClassifier classifier;
        const auto descriptor = MidiEndpointDescriptor{deviceName.toStdString(), deviceName.toStdString(),
                                                       classifier.classify(deviceName.toStdString(), deviceName.toStdString())};
        if (!isManualRoutingAllowed(descriptor, policy)) return true;
        const bool isOut = direction != "input";
        proc.setPartMidiDevice(part, isOut, portIndex, deviceName.toStdString());
        bool assigned = hardwareId.isEmpty();
        if (!assigned) assigned = proc.hardwareBridge().setPartHardwareProfile(part, hardwareId.toStdString());
        if (web != nullptr)
        {
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", proc.nativeMidiRouter().buildDevicesPayload(proc.isStandaloneApp()));
            juce::DynamicObject::Ptr reply = new juce::DynamicObject();
            reply->setProperty("type", "hardwareProfileChanged");
            reply->setProperty("part", part);
            reply->setProperty("hardwareProfileId", hardwareId);
            reply->setProperty("assigned", assigned);
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(reply.get()));
        }
        return true;
    }
    if (type == "setPartHardwareProfile")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const auto hardwareId = obj.getProperty("hardwareProfileId").toString();
        const bool ok = proc.hardwareBridge().setPartHardwareProfile(part, hardwareId.toStdString());
        if (web != nullptr)
        {
            juce::DynamicObject::Ptr reply = new juce::DynamicObject();
            reply->setProperty("type", "hardwareProfileChanged");
            reply->setProperty("part", part);
            reply->setProperty("hardwareProfileId", hardwareId);
            reply->setProperty("assigned", ok);
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(reply.get()));
        }
        return true;
    }
    if (type == "sendHardwareSysEx" || type == "sendHardwareMidiFrame")
    {
        const auto bytes = parseHexFrame(obj.getProperty("bytesHex").toString());
        const int portIndex = static_cast<int>(obj.getProperty("portIndex"));
        if (!bytes.empty() && bytes.size() <= 32)
        {
            McxMidiOutMessage msg{};
            msg.portIndex = static_cast<std::uint8_t>(juce::jlimit(0, 31, portIndex));
            msg.priority = 2;
            msg.length = static_cast<std::uint8_t>(bytes.size());
            std::copy(bytes.begin(), bytes.end(), msg.bytes);
            proc.nativeMidiRouter().enqueueOutbound(msg);
            emitSysExTrace(web, "out", portIndex, toHexFrame(bytes.data(), bytes.size()));
        }
        return true;
    }
    return false;
}

} // namespace hwdetect
} // namespace abdmcx
