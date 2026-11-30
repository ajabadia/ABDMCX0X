#pragma once

#include "PluginProcessor.h"
#include "McxSessionStateBuilder.h"
#include <WebView2Bridge/JuceWebView2Component.h>
#include <juce_core/juce_core.h>

namespace abdmcx
{

inline juce::var buildEngineCatalogPayload(const McxEngine& engine)
{
    juce::DynamicObject::Ptr payload = new juce::DynamicObject();
    payload->setProperty("type", "engineCatalog");

    juce::Array<juce::var> list;
    const int count = engine.getRegisteredEngineTypeCount();
    for (int i = 0; i < count; ++i)
    {
        const auto desc = engine.getRegisteredEngineDescriptor(i);
        if (desc.typeId == nullptr || desc.typeId[0] == '\0')
            continue;
        juce::DynamicObject::Ptr item = new juce::DynamicObject();
        item->setProperty("index", i);
        item->setProperty("typeId", juce::String(desc.typeId));
        item->setProperty("displayName", juce::String(desc.displayName ? desc.displayName : ""));
        item->setProperty("supportsDrumMode", desc.supportsDrumMode);
        item->setProperty("supportsBankArchives", desc.supportsBankArchives);
        item->setProperty("maxRecommendedInstances", desc.maxRecommendedInstances);
        list.add(juce::var(item.get()));
    }
    payload->setProperty("engines", list);
    return juce::var(payload.get());
}

inline juce::var buildPartPresetsPayload(const McxEngine& engine, int partIdx)
{
    const int part = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    juce::DynamicObject::Ptr payload = new juce::DynamicObject();
    payload->setProperty("type", "partPresets");
    payload->setProperty("part", part);
    payload->setProperty("engineTypeIndex", engine.getPartEngineTypeIndex(part));
    payload->setProperty("engineTypeId", juce::String(engine.getPartEngineTypeId(part)));
    payload->setProperty("currentPreset", juce::String(engine.getPartCurrentPresetName(part)));

    juce::Array<juce::var> presets;
    const auto* partEng = engine.getPartSoundEngine(part);
    const int count = engine.getPartFactoryPresetCount(part);
    for (int i = 0; i < count; ++i)
    {
        juce::DynamicObject::Ptr p = new juce::DynamicObject();
        p->setProperty("index", i);
        p->setProperty("name", juce::String(engine.getPartFactoryPresetName(part, i)));
        if (partEng != nullptr)
        {
            p->setProperty("categoryId", partEng->getFactoryPresetCategory(i));
            p->setProperty("isDrumMode", partEng->isFactoryPresetDrumMode(i));
        }
        presets.add(juce::var(p.get()));
    }
    payload->setProperty("presets", presets);
    return juce::var(payload.get());
}

inline juce::var buildPartEngineStatePayload(const McxEngine& engine, int partIdx)
{
    const int part = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    juce::DynamicObject::Ptr payload = new juce::DynamicObject();
    payload->setProperty("type", "partEngineState");
    payload->setProperty("part", part);
    payload->setProperty("engineTypeId", juce::String(engine.getPartEngineTypeId(part)));
    payload->setProperty("presetName", juce::String(engine.getPartCurrentPresetName(part)));
    payload->setProperty("stateJson", juce::String(engine.serializePartEngineStateJson(part)));
    return juce::var(payload.get());
}

inline bool handleEngineAndBankJsEvent(McxAudioProcessor& proc,
                                       abd::webview2::JuceWebView2Component* web,
                                       const juce::String& type,
                                       const juce::DynamicObject& obj)
{
    if (type == "getEngineCatalog")
    {
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildEngineCatalogPayload(proc.engine()));
        return true;
    }
    if (type == "getPartPresets")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartPresetsPayload(proc.engine(), part));
        return true;
    }
    if (type == "setPartEngine")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        int typeIdx = obj.hasProperty("typeIndex") ? static_cast<int>(obj.getProperty("typeIndex")) : -1;
        if (obj.hasProperty("typeId"))
        {
            const auto tid = obj.getProperty("typeId").toString();
            if (tid.isNotEmpty())
            {
                const int resolved = proc.engine().engineRegistry().findEngineTypeIndex(tid.toRawUTF8());
                if (resolved >= 0) typeIdx = resolved;
            }
        }
        if (typeIdx >= 0)
        {
            {
                const juce::ScopedLock sl(proc.engineLock());
                proc.engine().selectPartEngineType(part, typeIdx);
                (void)proc.engine().loadPartFactoryPreset(part, 0);
                proc.markEngineStateDirty(part);
                proc.markSessionStateDirty();
            }
            if (web != nullptr)
            {
                web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartPresetsPayload(proc.engine(), part));
                web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartEngineStatePayload(proc.engine(), part));
                web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildSessionStatePayload(proc.engine()));
            }
        }
        return true;
    }
    if (type == "loadFactoryPreset")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const int presetIdx = static_cast<int>(obj.getProperty("presetIndex"));
        {
            const juce::ScopedLock sl(proc.engineLock());
            (void)proc.engine().loadPartFactoryPreset(part, presetIdx);
            proc.markEngineStateDirty(part);
        }
        if (web != nullptr)
        {
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartPresetsPayload(proc.engine(), part));
            web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartEngineStatePayload(proc.engine(), part));
        }
        return true;
    }
    if (type == "setPartEngineParam")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const auto keyStr = obj.getProperty("key").toString().toStdString();
        const float value = static_cast<float>(obj.getProperty("value"));
        proc.enqueuePartEngineParam(part, keyStr, value);
        return true;
    }
    if (type == "getPartEngineState")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartEngineStatePayload(proc.engine(), part));
        return true;
    }
    if (type == "indexBankFile")
    {
        const int slot = proc.mountBankFromFile(obj.getProperty("filePath").toString().toStdString());
        juce::DynamicObject::Ptr reply = new juce::DynamicObject();
        reply->setProperty("type", "bankIndexed");
        reply->setProperty("slot", slot);
        reply->setProperty("ok", slot >= 0);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(reply.get()));
        return true;
    }
    if (type == "indexBankBase64")
    {
        const auto b64 = obj.getProperty("base64").toString();
        juce::MemoryOutputStream decoded;
        const bool decodedOk = juce::Base64::convertFromBase64(decoded, b64);
        const int slot = decodedOk ? proc.mountBankFromMemory(static_cast<const std::uint8_t*>(decoded.getData()), decoded.getDataSize()) : -1;
        juce::DynamicObject::Ptr reply = new juce::DynamicObject();
        reply->setProperty("type", "bankIndexed");
        reply->setProperty("slot", slot);
        reply->setProperty("ok", slot >= 0);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(reply.get()));
        return true;
    }
    if (type == "loadBankItemOnDemand")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const int bankSlot = static_cast<int>(obj.getProperty("bankSlot"));
        const int itemIdx = static_cast<int>(obj.getProperty("itemIndex"));
        const auto kindStr = obj.getProperty("kind").toString();
        const int targetIdx = obj.hasProperty("targetIndex") ? static_cast<int>(obj.getProperty("targetIndex")) : 0;
        const bool isWave = (kindStr == "partial_wave" || kindStr == "drum_wave");
        const bool ok = isWave
            ? proc.assignIndexedBankWave(bankSlot, itemIdx, kindStr == "drum_wave", targetIdx, part)
            : (kindStr == "drum_kit" ? proc.loadIndexedBankKit(bankSlot, itemIdx, part)
                                     : proc.loadIndexedBankTone(bankSlot, itemIdx, part));
        juce::DynamicObject::Ptr reply = new juce::DynamicObject();
        reply->setProperty("type", "bankItemLoaded");
        reply->setProperty("part", part);
        reply->setProperty("ok", ok);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", juce::var(reply.get()));
        if (ok && web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartEngineStatePayload(proc.engine(), part));
        return true;
    }
    if (type == "getSessionState")
    {
        const juce::ScopedLock sl(proc.engineLock());
        proc.flushPendingUiCommandsLocked();
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildSessionStatePayload(proc.engine()));
        return true;
    }
    if (type == "getLibraryCatalog")
    {
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildLibraryCatalogPayload(proc.libraryService()));
        return true;
    }
    if (type == "savePartPreset")
    {
        (void)savePartPresetToDisk(proc, obj);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildLibraryCatalogPayload(proc.libraryService()));
        return true;
    }
    if (type == "saveMultiPreset")
    {
        (void)saveMultiPresetToDisk(proc, obj);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildLibraryCatalogPayload(proc.libraryService()));
        return true;
    }
    if (type == "loadCatalogItem")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const bool ok = loadCatalogItemFromDisk(proc, part, obj.getProperty("itemId").toString(), obj.getProperty("filePath").toString());
        if (ok && web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildPartEngineStatePayload(proc.engine(), part));
        return true;
    }
    if (type == "saveBankFile")
    {
        (void)saveBankFileToDisk(proc, obj);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildLibraryCatalogPayload(proc.libraryService()));
        return true;
    }
    if (type == "readBankFile")
    {
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", buildBankFilePayload(proc.libraryService(), obj.getProperty("itemId").toString()));
        return true;
    }
    if (type == "refreshMidiDevices")
    {
        proc.nativeMidiRouter().refreshDevices();
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", proc.nativeMidiRouter().buildDevicesPayload(proc.isStandaloneApp()));
        return true;
    }
    if (type == "setMidiDeviceEnabled")
    {
        const auto id = obj.getProperty("id").toString();
        const bool isOut = obj.getProperty("direction").toString() != "input";
        const bool en = static_cast<bool>(obj.getProperty("enabled"));
        if (isOut) (void)proc.nativeMidiRouter().setOutputEnabled(id, en);
        else (void)proc.nativeMidiRouter().setInputEnabled(id, en);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", proc.nativeMidiRouter().buildDevicesPayload(proc.isStandaloneApp()));
        return true;
    }
    if (type == "setPartMidiDevice")
    {
        const int part = static_cast<int>(obj.getProperty("part"));
        const bool isOut = obj.getProperty("direction").toString() != "input";
        const int portIdx = static_cast<int>(obj.getProperty("portIndex"));
        const auto devName = obj.getProperty("deviceName").toString().toStdString();
        proc.setPartMidiDevice(part, isOut, portIdx, devName);
        if (web != nullptr) web->emitEventIfBrowserIsVisible("onNativeTelemetry", proc.nativeMidiRouter().buildDevicesPayload(proc.isStandaloneApp()));
        return true;
    }
    if (type == "setBankLayout")
    {
        const auto layoutJson = obj.getProperty("layoutJson").toString().toStdString();
        const juce::ScopedLock sl(proc.engineLock());
        (void)proc.engine().setBankLayoutJson(layoutJson);
        return true;
    }
    return false;
}

} // namespace abdmcx
