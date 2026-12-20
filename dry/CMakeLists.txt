cmake_minimum_required(VERSION 3.22)
project(ABDMCX0X_Dry VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(MCX_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

# 1. ABDShared (100% JUCE-free PluginWrapper + DSP synth core)
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER ON CACHE BOOL "" FORCE)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code" "${CMAKE_BINARY_DIR}/ABDShared_build")

# 2. Core DSP sources (100% JUCE-free, shared with Native + Emscripten builds)
include("${MCX_ROOT}/DspSources.cmake")
include("${MCX_ROOT}/DspSourcesP4.cmake")

set(MCX_DRY_DSP_SRCS)
foreach(s IN LISTS MCX_CORE_DSP_SOURCES MCX_P4_DSP_SOURCES)
    if(IS_ABSOLUTE "${s}")
        list(APPEND MCX_DRY_DSP_SRCS "${s}")
    else()
        list(APPEND MCX_DRY_DSP_SRCS "${MCX_ROOT}/${s}")
    endif()
endforeach()

# 3. Engine library: the dry IPluginEngine adapter + all DSP sources.
#    ABDShared::Mcs48Synth is deliberately NOT linked: its static lib omits
#    needed ABDMCS48SE sources (MonoVoiceExpression, Mcs48CpuState, JsonParser, …),
#    causing LNK2019. Compile the engine-relevant Mcs48 sources directly instead.
set(MCX_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(ABDMCS48SE_ROOT_DIR "D:/desarrollos/ABDSynths/ABDMCS48SE" CACHE PATH "Root path to ABDMCS48SE repository")
set(MCX_DRY_MCS48_SRCS
    "${ABDMCS48SE_ROOT_DIR}/source/core/CoreClock.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Diagnostics.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/MachineExchange.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/MachineProfile.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48Cpu.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48CpuExecHigh.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48CpuExecLow.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48CpuExecShared.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48CpuState.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/Mcs48Timer.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/OpcodeNames.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/core/ProgramMemory.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/Json.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/JsonParser.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/JsonScanner.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/Sha256.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/FirmwarePackage.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/FirmwareValidation.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/PackageLoader.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/instrument/CommandMatrix.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/instrument/MonoVoice.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/instrument/MonoVoiceExpression.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/instrument/SynthEngineCore.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/instrument/SynthEngineCoreRender.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/machines/GenericMcs48Machine.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/machines/MachineFactory.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/demo/MonoVoiceFirmware.cpp"
    "${ABDMCS48SE_ROOT_DIR}/source/firmware/demo/EnhancedMonoVoiceFirmware.cpp"
    "${MCX_ROOT}/../ABDShared/Code/SynthEngines/Mcs48/Mcs48SoundEngine.cpp"
)

add_library(abdmcx0x_engine STATIC
    "${CMAKE_CURRENT_LIST_DIR}/McxPluginAdapter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/McxPluginRpc.cpp"
    ${MCX_DRY_DSP_SRCS}
    ${MCX_DRY_MCS48_SRCS}
)

target_include_directories(abdmcx0x_engine PUBLIC
    "${MCX_ROOT}/Source"
    "${MCX_ROOT}/../ABDShared/Code"
    "${MCX_ROOT}/../ABDShared/SDKs/choc"
    "${MCX_ROOT}/../ABDShared/SDKs/miniaudio"
    "${ABDMCS48SE_ROOT_DIR}/source"
)

target_compile_definitions(abdmcx0x_engine PUBLIC
    MCX_NO_JUCE=1
    NOMINMAX
)

# Link the same JUCE-free DSP synth core the root Native build links.
# (TrDrumsSynth / MinMgSynth are deliberately NOT linked: their .cpp files are
# compiled directly above via DspSources.cmake to avoid duplicate symbols.)
target_link_libraries(abdmcx0x_engine PUBLIC
    ABDShared::PluginWrapper
    ABDShared::SynthEngines
    ABDShared::StructuredRompler
    ABDShared::AbyssMindSynth
    ABDShared::LinearArithmetic
    ABDShared::Tb303Synth
    ABDShared::EmaxSynth
    ABDShared::EosSynth
    ABDShared::Emulator1Synth
    ABDShared::AkaiS56Synth
    ABDShared::AkaiS950Synth
    ABDShared::AkaiS3KSynth
    ABDShared::AkaiS3KCurves
    ABDShared::AkaiZ48Synth
    ABDShared::AkaiZ48Curves
    ABDShared::RolandS7xxSynth
    ABDShared::MikroViusSynth
    ABDShared::Mc303Synth
    ABDShared::Pro008Synth
    ABDShared::SynthCore
    ABDShared::DspCore
    ABDShared::DspEffects
    ABDShared::DiagnosticProbe
)

# 4. Build a banks-free WebUI dist copy for embedding (~12 MB; banks/ excluded).
#    Banks (~8.7 GB) are served from disk at runtime via RPC instead of being
#    embedded into EmbeddedWebResources.gen.cpp.
set(MCX_WEBUI_EMBED_DIR "${CMAKE_BINARY_DIR}/webui-embed")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${MCX_WEBUI_EMBED_DIR}"
    COMMAND "${Python3_EXECUTABLE}" "${MCX_ROOT}/Scripts/copy_webui_minus_banks.py"
            "${MCX_ROOT}/WebUI/dist" "${MCX_WEBUI_EMBED_DIR}"
    RESULT_VARIABLE _mcx_webui_embed_rc
    OUTPUT_QUIET ERROR_QUIET
)
if(NOT _mcx_webui_embed_rc EQUAL 0)
    message(FATAL_ERROR "Failed to create banks-free WebUI embed copy at ${MCX_WEBUI_EMBED_DIR}")
endif()

# 5. Emit CLAP, VST3, VST2, AUv2 (macOS), and Standalone targets.
abd_add_synth_plugin(
    TARGET ABDMCX0X
    OUTPUT_NAME "ABDMCX0X"
    ENGINE_LIB abdmcx0x_engine
    WEBUI_DIST_DIR "${MCX_WEBUI_EMBED_DIR}"
    WEBUI_SOURCE_DIR "${MCX_ROOT}/WebUI"
    BUNDLE_IDENTIFIER "com.abdsynths.abdmcx0x"
    BUNDLE_VERSION "1.0.0"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "MCX0"
)
