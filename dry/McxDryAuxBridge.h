#pragma once
// McxDryAuxBridge.h — Comandos auxiliares (JUCE-free).
// Documenta qué comandos de McxSequenceBridgeHelpers.h, McxPerformanceMapBridgeHelpers.h
// y McxMidiLearnBridgeHelpers.h son exclusivos del adaptador JUCE (requieren
// miembros de McxAudioProcessor que no existen en McxEngine).
// Límite < 250 líneas.
#include <choc/text/choc_JSON.h>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

// Comandos exclusivos del adaptador JUCE (no portables a dry/ porque requieren
// miembros de McxAudioProcessor que no existen en McxEngine):
//   - listSequences, saveSequenceFile, loadSequenceFile  (McxSequenceBridgeHelpers)
//   - listPerformanceMaps, savePerformanceMap, loadPerformanceMap  (McxPerformanceMapBridgeHelpers)
//   - getMidiLearnProfiles, midiLearnAutoDetect, refreshMidiDevices  (McxMidiLearnBridgeHelpers)
//   - setMidiDeviceEnabled, setPartMidiDevice  (requieren nativeMidiRouter_)
//   - export-related commands (McxExportBridgeHelpers)
//   - hardware-detect commands (McxHardwareDetectBridgeHelpers)
//
// En dry/ estos comandos devuelven false desde handleCustomBridgeCall y la UI
// debe manejarlos como "no disponible en modo plugin headless".

inline bool handleAuxCommand(
    std::string_view /*type*/, const choc::value::Value& /*args*/,
    std::vector<std::string>& /*outEvents*/)
{
    // Ningún comando auxiliar implementado en dry/ — todos requieren JUCE/processor.
    return false;
}

} // namespace abdmcx
