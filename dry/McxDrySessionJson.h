#pragma once
// McxDrySessionJson.h — Constructores JSON de estado de sesión (JUCE-free, choc::json).
// Traduce McxSessionStateBuilder.h / McxEngineBridgeHelpers.h / McxEditorBridgeHelpers.h.
// Límite < 280 líneas.
#include "DSP/Core/McxEngine.h"
#include "Core/McxLibraryService.h"
#include "Core/McxMultiBankManager.h"
#include "Core/McxBankManagerBridge.h"
#include "Sequencer/McxSongAndScenes.h"
#include "McxDryBridgeCommon.h"

#include <choc/text/choc_JSON.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace abdmcx {

inline std::string buildSystemSettingsJson(const class McxSystemSettings& s)
{ return choc::json::toString(choc::json::create(
    "type","systemSettings","workingDirectory",s.workingDirectory,
    "maxPolyphony",(double)s.maxPolyphony,"masterTuneHz",(double)s.masterTuneHz,
    "standaloneBpm",(double)s.standaloneBpm,"themeFamily",s.themeFamily,
    "colorScheme",s.colorScheme,"locale",s.locale)); }

inline std::string buildEngineCatalogJson(const McxEngine& engine)
{
    choc::value::Value engines = choc::value::createEmptyArray();
    for (int i = 0, n = engine.getRegisteredEngineTypeCount(); i < n; ++i)
    {
        const auto d = engine.getRegisteredEngineDescriptor(i);
        if (!d.typeId || !d.typeId[0]) continue;
        engines.addArrayElement(choc::json::create(
            "index",(double)i,"typeId",std::string(d.typeId),
            "displayName",std::string(d.displayName?d.displayName:""),
            "supportsDrumMode",d.supportsDrumMode,"supportsBankArchives",d.supportsBankArchives,
            "maxRecommendedInstances",(double)d.maxRecommendedInstances));
    }
    return choc::json::toString(choc::json::create("type","engineCatalog","engines",engines));
}

inline std::string buildPartPresetsJson(const McxEngine& engine, int partIdx)
{
    const int part = std::clamp(partIdx,0,McxEngine::kNumParts-1);
    choc::value::Value presets = choc::value::createEmptyArray();
    const auto* pe = engine.getPartSoundEngine(part);
    for (int i = 0, n = engine.getPartFactoryPresetCount(part); i < n; ++i)
    {
        auto p = choc::json::create("index",(double)i,"name",std::string(engine.getPartFactoryPresetName(part,i)));
        if (pe) { p.addMember("categoryId",(double)pe->getFactoryPresetCategory(i)); p.addMember("isDrumMode",pe->isFactoryPresetDrumMode(i)); }
        presets.addArrayElement(p);
    }
    return choc::json::toString(choc::json::create(
        "type","partPresets","part",(double)part,
        "engineTypeIndex",(double)engine.getPartEngineTypeIndex(part),
        "engineTypeId",std::string(engine.getPartEngineTypeId(part)),
        "currentPreset",std::string(engine.getPartCurrentPresetName(part)),"presets",presets));
}

inline std::string buildPartEngineStateJson(const McxEngine& engine, int partIdx)
{
    const int part = std::clamp(partIdx,0,McxEngine::kNumParts-1);
    return choc::json::toString(choc::json::create(
        "type","partEngineState","part",(double)part,
        "engineTypeId",std::string(engine.getPartEngineTypeId(part)),
        "presetName",std::string(engine.getPartCurrentPresetName(part)),
        "stateJson",engine.serializePartEngineStateJson(part)));
}

inline std::string buildSongAndScenesStateJson(const McxEngine& engine)
{
    const auto s = engine.songAndScenes().readTelemetry();
    return choc::json::toString(choc::json::create(
        "type","songAndScenesState","activeScene",(double)s.activeScene,
        "queuedScene",(double)s.queuedScene,"songMode",s.songMode,"songLoop",s.songLoop,
        "songBlockIdx",(double)s.songBlockIdx,"songBarInBlock",(double)s.songBarInBlock,
        "songBlockCount",(double)s.songBlockCount,"sceneApplySeq",(double)s.sceneApplySeq,
        "appliedMuteMask",(double)s.appliedMuteMask,"appliedTranspose",(double)s.appliedTranspose));
}

inline std::string buildSessionStateJson(const McxEngine& engine)
{
    const auto& fx = engine.getOutputAndFx();
    const auto sc = engine.getSidechainConfig();
    auto sidechain = choc::json::create("sourcePart",(double)sc.sourcePart,"hpfEnabled",sc.hpfEnabled,
        "hpfHz",(double)sc.hpfHz,"depthDb",(double)sc.depthDb,"attackMs",(double)sc.attackMs,
        "releaseMs",(double)sc.releaseMs,"releaseSyncDiv",(double)sc.releaseSyncDiv);
    auto targets = choc::value::createEmptyArray();
    for (int b=0;b<4;++b) targets.addArrayElement((double)fx.getSendSlotTarget(b));
    char rk[4096] {}; fx.getChassis().serializeJson(rk,sizeof(rk));
    auto parts = choc::value::createEmptyArray();
    for (int i=0;i<McxEngine::kNumParts;++i)
    {
        const auto& p = engine.part(i);
        const float cn = std::clamp(std::log(std::max(20.0f,p.partials[0].cutoffHz)/20.0f)/std::log(1000.0f),0.0f,1.0f);
        parts.addArrayElement(choc::json::create(
            "index",(double)i,"enabled",p.enabled,"name",std::string(engine.getPartDisplayPresetName(i)),
            "kind",p.isDrumKit?"drum_map":"chromatic","midiChannel",(double)p.midiChannel,
            "midiPortIndex",(double)p.midiPortIndex,"midiInPortIndex",(double)p.midiInPortIndex,
            "midiOutDeviceName",std::string(p.midiOutDeviceName?p.midiOutDeviceName:""),
            "midiInDeviceName",std::string(p.midiInDeviceName?p.midiInDeviceName:""),"routeMode",(double)p.routeMode,
            "mute",p.mute,"solo",p.solo,"followTranspose",p.followGlobalTranspose,
            "engineTypeIndex",(double)engine.getPartEngineTypeIndex(i),
            "engineTypeId",std::string(engine.getPartEngineTypeId(i)),
            "partLevel",(double)p.level,"partPan",(double)p.pan,
            "reverbSend",(double)p.reverbSend,"chorusSend",(double)p.chorusSend,
            "delaySend",(double)p.delaySend,"auxSend",(double)p.auxSend,
            "sendAPre",p.reverbSendPre,"sendBPre",p.chorusSendPre,
            "sendCPre",p.delaySendPre,"sendDPre",p.auxSendPre,
            "insertSlot",(double)p.insertSlot,"driveType",(double)p.driveType,
            "driveAmount",(double)p.driveAmount,"eqLowGain",(double)p.eqLowGainDb,
            "eqMidGain",(double)p.eqMidGainDb,"eqHighGain",(double)p.eqHighGainDb,
            "filterCutoff",(double)cn,"filterResonance",(double)p.partials[0].resonance,
            "filterModel",(double)p.filterModel,"structureMode",(double)p.structureMode,
            "pitchCoarse",(double)p.partials[0].coarseSemitones,
            "pitchFine",(double)p.partials[0].fineCents,
            "lfo1Shape",(double)p.lfo1Shape,"lfo1Sync",p.lfo1Sync,
            "lfo1Rate",(double)p.lfo1Rate,"lfo1Depth",(double)p.lfo1Depth,
            "lfo1Target",(double)p.lfo1Target,"lfo2Shape",(double)p.lfo2Shape,
            "lfo2Sync",p.lfo2Sync,"lfo2Rate",(double)p.lfo2Rate,
            "lfo2Depth",(double)p.lfo2Depth,"lfo2Target",(double)p.lfo2Target));
    }
    return choc::json::toString(choc::json::create(
        "type","sessionState","masterGain",(double)engine.getMasterVolume(),
        "globalTranspose",(double)engine.getTransposer().getTransposeSemitones(),
        "dacCharacter",(double)engine.getOutputCharacter(),
        "reverbMacro",(double)fx.getReverbMacro(),"chorusMacro",(double)fx.getChorusMacro(),
        "limiterEnabled",fx.isLimiterEnabled(),"limiterCeilingDb",(double)fx.getLimiterCeilingDb(),
        "fxTopology",fx.getUiTopology(),"audioDuckEnabled",engine.isAudioDuckEnabled(),
        "midiDuckEnabled",engine.isMidiDuckEnabled(),"sidechainConfig",sidechain,
        "sendTargets",targets,"rackJson",std::string(rk),"bankLayoutJson",engine.serializeBankLayoutJson(),
        "parts",parts));
}

inline std::string buildLibraryCatalogJson(const McxLibraryService& lib)
{ return choc::json::toString(choc::json::create("type","libraryCatalog","catalogJson",lib.serializeCatalogJson())); }

inline std::string buildFullTelemetryJson(
    const McxEngine& engine,int focusedPart,double sampleRate,float peakL,float peakR,
    int activeVoices,const std::array<float,128>& scopeBuf,
    const std::array<std::atomic<float>,McxEngine::kNumParts>& lastPartPeaks,
    const std::array<std::atomic<float>,McxEngine::kNumParts>& lastPartMidiPeaks)
{
    const auto& fx = engine.getOutputAndFx();
    const auto t = fx.getTelemetry();
    const auto song = engine.songAndScenes().readTelemetry();
    const auto qm = engine.songAndScenes().quantizedMute().readTelemetry();
    auto mkArr = [](auto&& v){ choc::value::Value a = choc::value::createEmptyArray();
        for (auto x : v) a.addArrayElement((double)x); return a; };
    auto partPeaks = choc::value::createEmptyArray();
    auto partMidiPeaks = choc::value::createEmptyArray();
    for (std::size_t p=0;p<static_cast<std::size_t>(McxEngine::kNumParts);++p)
    {
        partPeaks.addArrayElement(lastPartPeaks[p].load(std::memory_order_relaxed));
        partMidiPeaks.addArrayElement(lastPartMidiPeaks[p].load(std::memory_order_relaxed));
    }
    auto samplesL = mkArr(scopeBuf);
    auto rPI = choc::value::createEmptyArray(), rPO = choc::value::createEmptyArray();
    auto rCI = choc::value::createEmptyArray(), rCO = choc::value::createEmptyArray();
    const auto& ch = fx.getChassis();
    for (int i=0;i<8;++i){ const auto rt = ch.getSlotTelemetry(i);
        rPI.addArrayElement(std::max(rt.peakInL,rt.peakInR)); rPO.addArrayElement(std::max(rt.peakOutL,rt.peakOutR));
        rCI.addArrayElement(rt.isClipIn); rCO.addArrayElement(rt.isClipOut); }
    auto sbm = choc::value::createEmptyArray();
    for (int b=0;b<4;++b) sbm.addArrayElement(fx.isSendBusMuted(b));
    const auto lb = fx.getActiveSendLabels();
    auto sl = choc::json::create("sendA",lb.sendA,"sendB",lb.sendB,"sendC",lb.sendC,"sendD",lb.sendD);
    auto data = choc::json::create(
        "type","telemetry","peakL",(double)peakL,"peakR",(double)peakR,
        "peakSendA",(double)t.peakSendA,"peakSendB",(double)t.peakSendB,
        "peakSendC",(double)t.peakSendC,"peakSendD",(double)t.peakSendD,
        "limiterGrDb",(double)t.limiterGainReductionDb,"activeVoices",(double)activeVoices,
        "focusedPart",(double)focusedPart,"sampleRate",sampleRate,
        "lfoPhase",(double)engine.getFocusedLfoValue(0),"lfo2Phase",(double)engine.getFocusedLfoValue(1),
        "seqPlaying",engine.isSequencerRunning(),"seqPaused",engine.isSequencerPaused(),
        "seqCountInTicks",(double)engine.getSequencerCountInTicks(),
        "seqRecRev",(double)engine.getSequencerRecordedRev(),
        "seqTick",(double)engine.getSequencerTick(),"seqStep",(double)engine.getSequencerStep(),
        "seqTotalTicks",(double)engine.getSequencerTotalTicks(),
        "bpm",(double)engine.getMasterTempoBpm(),
        "activeScene",(double)song.activeScene,"queuedScene",(double)song.queuedScene,
        "songMode",song.songMode,"songLoop",song.songLoop,
        "songBlockIdx",(double)song.songBlockIdx,"songBarInBlock",(double)song.songBarInBlock,
        "songBlockCount",(double)song.songBlockCount,
        "appliedMuteMask",(double)song.appliedMuteMask,"appliedTranspose",(double)song.appliedTranspose,
        "muteQuantizeBar",qm.quantizeEnabled,"muteApplySeq",(double)qm.muteApplySeq,
        "appliedBankMuteMask",(double)qm.appliedBankMuteMask,
        "queuedBankMuteMask",(double)qm.queuedBankMuteMask,
        "queuedPartMuteMask",(double)qm.queuedPartMuteMask,
        "sendBusMutes",sbm,"sendLabels",sl,"samplesL",samplesL,
        "partPeaks",partPeaks,"partMidiPeaks",partMidiPeaks,
        "rackPeakIn",rPI,"rackPeakOut",rPO,"rackClipIn",rCI,"rackClipOut",rCO);
    return wrapNativeEvent(choc::json::toString(data));
}

} // namespace abdmcx
