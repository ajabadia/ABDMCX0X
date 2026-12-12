#pragma once
// McxDryRackBridge.h — Rack FX, Sidechain, Ducking (JUCE-free, choc::json).
// Traduce McxRackBridgeHelpers.h (solo comandos disponibles en McxEngine).
// Los comandos que requieren McxAudioProcessor (enqueueUiCommand) se documentan
// como exclusivos del adaptador JUCE.
// Límite < 290 líneas.
#include "DSP/Core/McxEngine.h"
#include "McxDryBridgeCommon.h"
#include "McxDrySessionJson.h"

#include <choc/text/choc_JSON.h>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

inline bool handleRackCommand(
    std::string_view type, const choc::value::Value& args,
    McxEngine& engine,
    std::vector<std::string>& outEvents)
{
    auto emit = [&](std::string_view json) { outEvents.emplace_back(json); };

    if (type == "setFxGate")
    {
        const int gate = std::clamp(static_cast<int>(args["gateIdx"].getWithDefault<double>(0)), 0, 3);
        const bool active = jsonBool(args, "active", false);
        engine.setFxGate(gate, active);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setFxTempoSync")
    {
        engine.setFxTempoSync(jsonBool(args, "enabled", false));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setLimiterEnabled")
    {
        engine.getOutputAndFx().setLimiterEnabled(jsonBool(args, "enabled", false));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setLimiterCeilingDb")
    {
        engine.getOutputAndFx().setLimiterCeilingDb(static_cast<float>(args["ceilingDb"].getWithDefault<double>(0.0)));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setDuckMode")
    {
        const int kind = static_cast<int>(args["kind"].getWithDefault<double>(0));
        // kind: 0=none, 1=audio, 2=midi, 3=both
        engine.setAudioDuckEnabled(kind == 1 || kind == 3);
        engine.setMidiDuckEnabled(kind == 2 || kind == 3);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setSidechainConfig")
    {
        McxSidechainConfig cfg {};
        cfg.sourcePart = static_cast<int>(args["sourcePart"].getWithDefault<double>(-1));
        cfg.hpfEnabled = jsonBool(args, "hpfEnabled", false);
        cfg.hpfHz = static_cast<float>(args["hpfHz"].getWithDefault<double>(100.0));
        cfg.depthDb = static_cast<float>(args["depthDb"].getWithDefault<double>(-18.0));
        cfg.attackMs = static_cast<float>(args["attackMs"].getWithDefault<double>(5.0));
        cfg.releaseMs = static_cast<float>(args["releaseMs"].getWithDefault<double>(180.0));
        cfg.releaseSyncDiv = static_cast<int>(args["releaseSyncDiv"].getWithDefault<double>(0));
        engine.setSidechainConfig(cfg);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setOutputCharacter")
    {
        const int ch = static_cast<int>(args["character"].getWithDefault<double>(1));
        engine.setOutputCharacter(static_cast<McxOutputCharacter>(std::clamp(ch, 0, 2)));
        emit(buildSessionStateJson(engine));
        return true;
    }

    // Comandos no disponibles en McxEngine (requieren McxAudioProcessor):
    // setRackSlot, setRackSlotName, removeRackSlot, moveRackSlot,
    // setRackBypass, setRackParams, setRackParamByKey, setRackPreset, setRackDucking,
    // setSendSlotTarget, setSlotChainTarget, setFxCascade
    // Estos se manejan en el adaptador JUCE vía enqueueUiCommand; en dry/
    // se devuelve false para que el llamador sepa que no se gestionó.
    return false;
}

} // namespace abdmcx
