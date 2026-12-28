// McxPluginRpc.cpp — Puente RPC choc::json y telemetría RT-safe para ABDMCX0X (JUCE-free).
#include "McxPluginAdapter.h"
#include "McxDryBridgeCommon.h"
#include "McxDrySessionJson.h"
#include "McxDrySeqSongBridge.h"
#include "McxDryRackBridge.h"
#include "McxDryAuxBridge.h"

#include <choc/text/choc_JSON.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

std::string McxPluginEngine::handleCustomBridgeCall(std::string_view method, std::string_view argsJson)
{
    (void)engine_.flushPendingEngineSwitches();
    choc::value::Value args;
    bool parsed = false;
    try { if (!argsJson.empty()) { args = choc::json::parse(argsJson); parsed = true; } } catch (...) {}
    auto typeStr = [&]() -> std::string
    { return parsed && args.isObject() ? args["type"].getWithDefault<std::string>("") : ""; };

    if (method == "getEngineState") return wrapNativeEvent(buildSessionStateJson(engine_));
    if (method == "getStateJson") return serializeStateJson();
    if (method == "setStateJson")
    {
        if (!parsed || !args.isObject()) return R"({"ok":false})";
        const bool ok = deserializeStateJson(args["stateJson"].getWithDefault<std::string>(""));
        return ok ? R"({"ok":true})" : R"({"ok":false})";
    }
    if (method == "ping") return wrapNativeEvent(R"({"ok":true})");

    if (method == "mcxEvent")
    {
        if (!parsed || !args.isObject())
        {
            writeDryDiagLog("mcxEvent", "parse_error");
            return wrapNativeEvent(R"({"ok":false})");
        }
        const std::string type = typeStr();

        if (type == "uiReady")
        {
            writeDryDiagLog("mcxEvent", "uiReady");
            std::vector<std::string> evs;
            evs.push_back(buildSystemSettingsJson(settings_));
            evs.push_back(buildEngineCatalogJson(engine_));
            evs.push_back(buildPartPresetsJson(engine_, 0));
            evs.push_back(buildPartEngineStateJson(engine_, 0));
            evs.push_back(buildSongAndScenesStateJson(engine_));
            evs.push_back(buildSessionStateJson(engine_));
            evs.push_back(buildLibraryCatalogJson(libraryService_));
            return wrapNativeEvents(evs);
        }
        if (type == "getEngineState") return wrapNativeEvent(buildSessionStateJson(engine_));
        if (type == "ping") return wrapNativeEvent(R"({"ok":true})");

        std::vector<std::string> evs;
        if (handleEngineAndBankCommand(type, args, engine_, libraryService_, bankManager_,
                                       settings_, hardwareBridge_, focusedPartIndex_, evs))
            return wrapNativeEvents(evs);
        if (handleSeqSongCommand(type, args, engine_, bankManager_, focusedPartIndex_, evs))
        {
            (void)engine_.prewarmReferencedPatternEngines();
            return wrapNativeEvents(evs);
        }
        if (handleRackCommand(type, args, engine_, evs))
            return wrapNativeEvents(evs);
        if (handleAuxCommand(type, args, evs))
            return wrapNativeEvents(evs);

        if (type == "noteOn")
        {
            const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
            midiQueue_.push({ 0, part, static_cast<int>(args["note"].getWithDefault<double>(60)),
                              static_cast<float>(args["velocity"].getWithDefault<double>(0.85)) });
            return wrapNativeEvent(R"({"ok":true})");
        }
        if (type == "noteOff")
        {
            const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
            midiQueue_.push({ 1, part, static_cast<int>(args["note"].getWithDefault<double>(60)), 0.0f });
            return wrapNativeEvent(R"({"ok":true})");
        }
        if (type == "allNotesOff") { midiQueue_.push({ 2, 0, 0, 0.0f }); return wrapNativeEvent(R"({"ok":true})"); }
        if (type == "setMasterVolume")
        {
            midiQueue_.push({ 3, 0, 0, static_cast<float>(args["volume"].getWithDefault<double>(100.0)) });
            return wrapNativeEvent(R"({"ok":true})");
        }
        writeDryDiagLog("mcxEvent", "unhandled=" + type);
        return wrapNativeEvent(R"({"ok":true})");
    }
    return "{}";
}

std::string McxPluginEngine::getTelemetryJson() const
{
    std::array<float, 128> scopeBuf {};
    scopeBuf.fill(0.0f);
    return buildFullTelemetryJson(
        engine_, engine_.getFocusedPart(), sampleRate_,
        lastPeakL_.load(std::memory_order_relaxed),
        lastPeakR_.load(std::memory_order_relaxed),
        lastActiveVoices_.load(std::memory_order_relaxed),
        scopeBuf, lastPartPeaks_, lastPartMidiPeaks_);
}

} // namespace abdmcx
