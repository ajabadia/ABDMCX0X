#pragma once
// McxDrySeqSongBridge.h — Secuenciador, acordes, escenas y song (JUCE-free, choc::json).
// Traduce McxEditorBridgeHelpers.h / McxSongBridgeHelpers.h / McxPatternJsonAdapter.h.
// Límite < 290 líneas.
#include "DSP/Core/McxEngine.h"
#include "Sequencer/McxChordEngine.h"
#include "Sequencer/McxSongAndScenes.h"
#include "Core/McxMultiBankManager.h"
#include "State/ParameterRegistry.gen.h"
#include "State/McxApvtsApplier.h"
#include "McxDryBridgeCommon.h"
#include "McxDrySessionJson.h"

#include <choc/text/choc_JSON.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

inline bool handleSeqSongCommand(
    std::string_view type, const choc::value::Value& args,
    McxEngine& engine, McxMultiBankManager& bankManager,
    std::atomic<std::uint32_t>& focusedPartIndex,
    std::vector<std::string>& outEvents)
{
    auto emit = [&](std::string_view json) { outEvents.emplace_back(json); };
    auto emitPartState = [&](int part) {
        outEvents.push_back(buildPartPresetsJson(engine, part));
        outEvents.push_back(buildPartEngineStateJson(engine, part));
        outEvents.push_back(buildSessionStateJson(engine));
    };

    // ---------- Transporte ----------
    if (type == "setTransport")
    {
        engine.setSequencerPlaying(
            jsonBool(args, "playing", false),
            args.hasObjectMember("reset") ? jsonBool(args, "reset", true) : true);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setHostSync")
    {
        engine.setHostSyncEnabled(jsonBool(args, "enabled", false));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setMasterTempo")
    {
        const double bpm = args["bpm"].getWithDefault<double>(120.0);
        if (std::isfinite(bpm)) engine.setMasterTempoBpm(static_cast<float>(bpm));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setTempo")
    {
        engine.setMasterTempoBpm(static_cast<float>(args["bpm"].getWithDefault<double>(120.0)));
        emit(buildSessionStateJson(engine));
        return true;
    }

    // ---------- Secuenciador ----------
    if (type == "seqSeekBars")
    {
        const int delta = std::clamp(static_cast<int>(args["deltaBars"].getWithDefault<double>(0)), -64, 64);
        engine.seekSequencerBars(delta);
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "seqReturnToZero")
    {
        engine.returnSequencerToZero();
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "setSeqRecordConfig")
    {
        const int mode = std::clamp(static_cast<int>(args["mode"].getWithDefault<double>(0)), 0, 1);
        const int countIn = std::clamp(static_cast<int>(args["countInBars"].getWithDefault<double>(0)), 0, 2);
        const int quantize = std::clamp(static_cast<int>(args["quantizeSteps"].getWithDefault<double>(0)), 0, 64);
        engine.setSequencerRecordConfig(mode, countIn, quantize);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setSeqLoop")
    {
        engine.setSongLoopEnabled(jsonBool(args, "loop", false));
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }

    // ---------- Acordes ----------
    if (type == "setChordMemorySlot")
    {
        const int slot = static_cast<int>(args["slot"].getWithDefault<double>(0));
        const int chordType = static_cast<int>(args["chordType"].getWithDefault<double>(0));
        if (slot >= 0 && slot < 8 && chordType >= 0 && chordType < 6)
        {
            // McxChordMemory integration is in McxAudioProcessor — handled by adapter
            (void)slot; (void)chordType;
        }
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "triggerChordPads")
    {
        const int part = std::clamp(static_cast<int>(args["part"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        // triggerChordPads enqueues note events via McxAudioProcessor — handled by adapter
        (void)part; (void)args;
        emit(buildSessionStateJson(engine));
        return true;
    }

    // ---------- Escenas y Song ----------
    if (type == "getSongScenesState")
    {
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "triggerScene")
    {
        const int scene = static_cast<int>(args["sceneIndex"].getWithDefault<double>(0));
        const bool immediate = jsonBool(args, "immediate", false);
        engine.triggerScene(scene, immediate);
        emit(buildSongAndScenesStateJson(engine));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "captureScene")
    {
        const int scene = static_cast<int>(args["sceneIndex"].getWithDefault<double>(0));
        engine.captureCurrentToScene(scene);
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "updateScene")
    {
        // updateScene is in McxAudioProcessor — handled by adapter
        (void)args;
        emit(buildSongAndScenesStateJson(engine));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "setSongMode")
    {
        engine.setSongModeEnabled(jsonBool(args, "enabled", false));
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "setSongLoop")
    {
        engine.setSongLoopEnabled(jsonBool(args, "loop", false));
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "setSongArrangement")
    {
        // setSongArrangement is in McxAudioProcessor — handled by adapter
        (void)args;
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "jumpSongBlock")
    {
        const int block = static_cast<int>(args["blockIndex"].getWithDefault<double>(0));
        const bool immediate = jsonBool(args, "immediate", false);
        engine.jumpSongBlock(block, immediate);
        emit(buildSongAndScenesStateJson(engine));
        return true;
    }
    if (type == "setMuteQuantize")
    {
        engine.setMuteQuantizeToBar(jsonBool(args, "enabled", false));
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "togglePartMuteQuantized")
    {
        const int part = std::clamp(static_cast<int>(args["partIdx"].getWithDefault<double>(0)), 0, McxEngine::kNumParts - 1);
        const bool force = jsonBool(args, "forceImmediate", false);
        engine.togglePartMuteQuantized(part, force);
        emit(buildSessionStateJson(engine));
        return true;
    }
    if (type == "toggleBankMuteQuantized")
    {
        const int bank = static_cast<int>(args["bankIdx"].getWithDefault<double>(0));
        const bool force = jsonBool(args, "forceImmediate", false);
        engine.toggleBankMuteQuantized(bank, force);
        emit(buildSessionStateJson(engine));
        return true;
    }

    return false;
}

} // namespace abdmcx
