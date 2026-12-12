#pragma once
// McxDryEngineBankBridge.h — Comandos de motor y banco (JUCE-free, choc::json).
// Traduce McxEngineBridgeHelpers.h + PluginEditor.cpp (engine/bank sección).
// Límite < 290 líneas.
#include "DSP/Core/McxEngine.h"
#include "Core/McxLibraryService.h"
#include "Core/McxMultiBankManager.h"
#include "Core/McxBankManagerBridge.h"
#include "Core/McxSystemSettings.h"
#include "Hardware/McxHardwareBridge.h"
#include "State/ParameterRegistry.gen.h"
#include "State/Conversion.gen.h"
#include "State/McxApvtsApplier.h"
#include "McxDryBridgeCommon.h"
#include "McxDrySessionJson.h"

#include <choc/text/choc_JSON.h>
#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

struct UiMidiMsg { int type; int part; int note; float velocity; };

inline bool handleEngineAndBankCommand(
    std::string_view type, const choc::value::Value& args,
    McxEngine& engine, McxLibraryService& libraryService,
    McxMultiBankManager& bankManager, McxSystemSettings& settings,
    McxHardwareBridge& hardwareBridge,
    std::atomic<std::uint32_t>& focusedPartIndex,
    std::vector<std::string>& outEvents)
{
    auto emit = [&](std::string_view json) { outEvents.emplace_back(json); };

    if (type == "getEngineCatalog") { emit(buildEngineCatalogJson(engine)); return true; }
    if (type == "getLibraryCatalog") { emit(buildLibraryCatalogJson(libraryService)); return true; }
    if (type == "getSessionState") { emit(buildSessionStateJson(engine)); return true; }
    if (type == "getPartPresets")
    {
        const int part = static_cast<int>(args["part"].getWithDefault<double>(0));
        emit(buildPartPresetsJson(engine, part));
        return true;
    }
    if (type == "getPartEngineState")
    {
        const int part = static_cast<int>(args["part"].getWithDefault<double>(0));
        emit(buildPartEngineStateJson(engine, part));
        return true;
    }
    if (type == "setPartEngine")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        int typeIdx = args.hasObjectMember("typeIndex") ? static_cast<int>(args["typeIndex"].getWithDefault<double>(-1)) : -1;
        if (args.hasObjectMember("typeId"))
        {
            const auto tid = args["typeId"].getWithDefault<std::string>("");
            if (!tid.empty())
            {
                const int resolved = engine.engineRegistry().findEngineTypeIndex(tid.c_str());
                if (resolved >= 0) typeIdx = resolved;
            }
        }
        if (typeIdx >= 0)
        {
            engine.selectPartEngineType(part, typeIdx);
            (void)engine.loadPartFactoryPreset(part, 0);
        }
        emit(buildPartPresetsJson(engine, part));
        emit(buildPartEngineStateJson(engine, part));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "loadFactoryPreset")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const int presetIdx = static_cast<int>(args["presetIndex"].getWithDefault<double>(0));
        (void)engine.loadPartFactoryPreset(part, presetIdx);
        emit(buildPartPresetsJson(engine, part));
        emit(buildPartEngineStateJson(engine, part));
        return true;
    }
    if (type == "setPartEngineParam")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const std::string key = args["key"].getWithDefault<std::string>("");
        const float value = static_cast<float>(args["value"].getWithDefault<double>(0.0));
        if (!key.empty()) engine.setPartEngineParamByKey(part, key, value);
        emit(buildPartEngineStateJson(engine, part));
        return true;
    }
    if (type == "setPartEngineStateJson")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const std::string json = args["stateJson"].getWithDefault<std::string>("");
        if (!json.empty()) (void)engine.deserializePartEngineStateJson(part, json);
        emit(buildPartEngineStateJson(engine, part));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setPartPresetName")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const std::string name = args["name"].getWithDefault<std::string>("");
        if (!name.empty()) engine.setPartPresetName(part, name.c_str());
        emit(buildPartPresetsJson(engine, part));
        return true;
    }
    if (type == "setParam")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const float value = static_cast<float>(args["value"].getWithDefault<double>(0.0));
        if (args.hasObjectMember("paramId"))
        {
            abdmcx::applyApvtsParamIndex(engine, focusedPartIndex,
                static_cast<std::uint32_t>(args["paramId"].getWithDefault<double>(0)), value);
        }
        else if (args.hasObjectMember("id"))
        {
            const std::string key = args["id"].getWithDefault<std::string>("");
            if (!key.empty())
            {
                for (std::uint32_t i = 0; i < abdmcx::kNumParameters; ++i)
                {
                    const char* k = abdmcx::kParameterDescriptors[i].id;
                    if (k && key == k) { abdmcx::applyApvtsParamIndex(engine, focusedPartIndex, i, value); break; }
                }
            }
        }
        emit(buildPartEngineStateJson(engine, part));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "resetToFactory")
    {
        engine.reset();
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "updateSystemSettings")
    {
        if (args.hasObjectMember("workingDirectory"))
        {
            const std::string wd = args["workingDirectory"].getWithDefault<std::string>("");
            if (!wd.empty()) { settings.workingDirectory = wd; libraryService.scanWorkingDir(wd); }
        }
        if (args.hasObjectMember("maxPolyphony")) settings.maxPolyphony = static_cast<int>(args["maxPolyphony"].getWithDefault<double>(64));
        if (args.hasObjectMember("masterTuneHz")) settings.masterTuneHz = static_cast<float>(args["masterTuneHz"].getWithDefault<double>(440.0));
        if (args.hasObjectMember("standaloneBpm")) settings.standaloneBpm = static_cast<float>(args["standaloneBpm"].getWithDefault<double>(120.0));
        emit(buildSystemSettingsJson(settings));
        return true;
    }
    if (type == "indexBankFile")
    {
        const int slot = bankManager.mountBankFromFile(args["filePath"].getWithDefault<std::string>(""));
        emit("{\"type\":\"bankIndexed\",\"slot\":" + std::to_string(slot) + ",\"ok\":" + (slot >= 0 ? "true" : "false") + "}");
        return true;
    }
    if (type == "indexBankBase64")
    {
        const std::string b64 = args["base64"].getWithDefault<std::string>("");
        auto bytes = base64Decode(b64);
        const int slot = bytes.empty() ? -1 : bankManager.mountBankFromMemory(bytes.data(), bytes.size());
        emit("{\"type\":\"bankIndexed\",\"slot\":" + std::to_string(slot) + ",\"ok\":" + (slot >= 0 ? "true" : "false") + "}");
        return true;
    }
    if (type == "loadBankBase64")
    {
        const std::string b64 = args["base64"].getWithDefault<std::string>("");
        auto bytes = base64Decode(b64);
        const bool loadedOk = !bytes.empty() && bankManager.mountBankFromMemory(bytes.data(), bytes.size()) >= 0;
        emit("{\"type\":\"bankLoaded\",\"ok\":" + std::string(loadedOk ? "true" : "false") + ",\"sizeBytes\":" + std::to_string(bytes.size()) + "}");
        return true;
    }
    if (type == "readBankFile")
    {
        const std::string itemId = args["itemId"].getWithDefault<std::string>("");
        std::vector<std::uint8_t> outBytes;
        const bool ok = libraryService.readCatalogBankBytes(itemId, outBytes) && !outBytes.empty();
        emit("{\"type\":\"bankFileData\",\"itemId\":\"" + jsonEscape(itemId) + "\",\"ok\":" + (ok ? "true" : "false") +
            (ok ? ",\"dataBase64\":\"" + base64Encode(outBytes.data(), outBytes.size()) + "\"" : "") + "}");
        return true;
    }
    if (type == "saveBankFile")
    {
        const std::string kind = args["engineKind"].getWithDefault<std::string>("");
        const std::string fileName = args["fileName"].getWithDefault<std::string>("");
        const std::string b64 = args["dataBase64"].getWithDefault<std::string>("");
        auto bytes = base64Decode(b64);
        const bool ok = !bytes.empty() && libraryService.saveBankFile(settings.workingDirectory, kind, fileName,
            reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
        if (ok) libraryService.scanWorkingDir(settings.workingDirectory);
        emit(buildLibraryCatalogJson(libraryService));
        return true;
    }
    if (type == "savePartPreset")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const std::string name = args["name"].getWithDefault<std::string>("");
        const std::string sublib = args["sublibrary"].getWithDefault<std::string>("User");
        const int catId = static_cast<int>(args["categoryId"].getWithDefault<double>(0));
        if (!name.empty() && !settings.workingDirectory.empty())
        {
            engine.setPartPresetName(part, name.c_str());
            const std::string engineTypeId = engine.getPartEngineTypeId(part);
            const std::string engState = engine.serializePartEngineStateJson(part);
            choc::value::Value po = choc::json::create(
                "schema", "abd_mcx0x_part_v1", "name", name, "categoryId", (double)catId,
                "engineTypeId", engineTypeId, "engineStateJson", engState);
            libraryService.savePartPresetJson(settings.workingDirectory, sublib, name, catId, choc::json::toString(po));
            libraryService.scanWorkingDir(settings.workingDirectory);
        }
        emit(buildLibraryCatalogJson(libraryService));
        return true;
    }
    if (type == "saveMultiPreset")
    {
        const std::string name = args["name"].getWithDefault<std::string>("");
        const std::string sublib = args["sublibrary"].getWithDefault<std::string>("User");
        const int catId = static_cast<int>(args["categoryId"].getWithDefault<double>(0));
        if (!name.empty() && !settings.workingDirectory.empty())
        {
            const std::string jsonStr = McxBankManagerBridge::serializeToJson(engine, hardwareBridge, name);
            if (libraryService.saveMultiPresetJson(settings.workingDirectory, sublib, name, catId, jsonStr))
                libraryService.scanWorkingDir(settings.workingDirectory);
        }
        emit(buildLibraryCatalogJson(libraryService));
        return true;
    }
    if (type == "loadCatalogItem")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const std::string itemId = args["itemId"].getWithDefault<std::string>("");
        const bool ok = !itemId.empty() && libraryService.loadCatalogItemOnDemand(itemId, bankManager, engine, part);
        if (ok) emit(buildPartEngineStateJson(engine, part));
        return true;
    }
    if (type == "loadBankItemOnDemand")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const int bankSlot = static_cast<int>(args["bankSlot"].getWithDefault<double>(0));
        const int itemIdx = static_cast<int>(args["itemIndex"].getWithDefault<double>(0));
        const std::string kindStr = args["kind"].getWithDefault<std::string>("");
        const int targetIdx = args.hasObjectMember("targetIndex") ? static_cast<int>(args["targetIndex"].getWithDefault<double>(0)) : 0;
        const bool isWave = (kindStr == "partial_wave" || kindStr == "drum_wave");
        const bool ok = isWave
            ? bankManager.assignWaveToPart(bankSlot, itemIdx, kindStr == "drum_wave", targetIdx, engine, part)
            : (kindStr == "drum_kit" ? bankManager.loadDrumKitToPart(bankSlot, itemIdx, engine, part)
                                     : bankManager.loadToneToPart(bankSlot, itemIdx, engine, part));
        emit("{\"type\":\"bankItemLoaded\",\"part\":" + std::to_string(part) + ",\"ok\":" + (ok ? "true" : "false") + "}");
        if (ok) emit(buildPartEngineStateJson(engine, part));
        return true;
    }
    if (type == "setBankLayout")
    {
        const std::string layoutJson = args["layoutJson"].getWithDefault<std::string>("");
        if (!layoutJson.empty()) (void)engine.setBankLayoutJson(layoutJson);
        return true;
    }
    return false;
}

} // namespace abdmcx
