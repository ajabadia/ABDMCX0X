#pragma once
// McxDryStateCodec.h — Serialización y restauración completa de estado DAW para ABDMCX0X dry/ (JUCE-free).
// Límite < 120 líneas.
#include "Core/McxBankManagerBridge.h"
#include "Hardware/McxHardwareBridge.h"
#include "Sequencer/McxSongJsonCodec.h"
#include "State/McxApvtsApplier.h"
#include "State/ParameterRegistry.gen.h"

#include <choc/text/choc_JSON.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace abdmcx {

[[nodiscard]] inline std::string serializeMcxDryStateJson(
    const McxEngine& engine,
    const McxHardwareBridge& hardwareBridge,
    const float* paramValues,
    std::size_t paramCount)
{
    choc::value::Value params = choc::value::createEmptyArray();
    for (std::size_t i = 0; i < paramCount; ++i)
        params.addArrayElement(static_cast<double>(paramValues[i]));

    return choc::json::toString(choc::json::create(
        "schema", "abd_mcx0x_dry_state_v1",
        "presetJson", McxBankManagerBridge::serializeToJson(engine, hardwareBridge, "Session"),
        "songScenesJson", serializeSongAndScenesJson(engine.songAndScenes()),
        "audioDuckEnabled", engine.isAudioDuckEnabled(),
        "midiDuckEnabled", engine.isMidiDuckEnabled(),
        "params", params));
}

inline bool deserializeMcxDryStateJson(
    std::string_view jsonText,
    McxEngine& engine,
    McxHardwareBridge& hardwareBridge,
    float* paramValues,
    std::size_t paramCount,
    std::atomic<std::uint32_t>& focusedPartIndex)
{
    if (jsonText.empty()) return false;
    choc::value::Value root;
    try { root = choc::json::parse(jsonText); } catch (...) { return false; }
    if (!root.isObject()) return false;

    bool ok = false;
    if (root.hasObjectMember("presetJson"))
    {
        const auto pj = root["presetJson"].getWithDefault<std::string>("");
        if (!pj.empty()) ok = McxBankManagerBridge::deserializeFromJson(engine, hardwareBridge, pj) || ok;
    }
    else if (root.hasObjectMember("schema"))
    {
        const auto schema = root["schema"].getWithDefault<std::string>("");
        if (schema == "abd_mcx0x_preset_v1" || schema == "abd_mcx0x_preset_v2")
            return McxBankManagerBridge::deserializeFromJson(engine, hardwareBridge, std::string(jsonText));
    }

    if (root.hasObjectMember("songScenesJson"))
    {
        const auto sj = root["songScenesJson"].getWithDefault<std::string>("");
        if (!sj.empty()) ok = deserializeSongAndScenesJson(engine.songAndScenes(), sj) || ok;
    }
    if (root.hasObjectMember("audioDuckEnabled") && root["audioDuckEnabled"].isBool())
        engine.setAudioDuckEnabled(root["audioDuckEnabled"].getBool());
    if (root.hasObjectMember("midiDuckEnabled") && root["midiDuckEnabled"].isBool())
        engine.setMidiDuckEnabled(root["midiDuckEnabled"].getBool());

    if (root.hasObjectMember("params") && root["params"].isArray())
    {
        const auto arr = root["params"];
        const std::size_t n = std::min<std::size_t>(paramCount, arr.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            const float v = static_cast<float>(arr[static_cast<uint32_t>(i)].getWithDefault<double>(paramValues[i]));
            paramValues[i] = v;
            abdmcx::applyApvtsParamIndex(engine, focusedPartIndex, static_cast<std::uint32_t>(i), v);
        }
        ok = true;
    }
    return ok;
}

} // namespace abdmcx
