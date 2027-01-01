cmake_minimum_required(VERSION 3.22)
project(ABDMCX0X_Dry VERSION 1.0.0 LANGUAGES C CXX)

if(APPLE AND NOT EMSCRIPTEN)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET OR "${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "")
        set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS deployment target" FORCE)
    endif()
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(ABDSHARED_ENABLE_SANITIZERS "Enable ASan/UBSan in C++ builds" OFF)
if(ABDSHARED_ENABLE_SANITIZERS)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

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
#    Mcs48 lives self-contained inside ABDShared::Mcs48Synth (zero sibling repo coupling).
add_library(abdmcx0x_engine STATIC
    "${CMAKE_CURRENT_LIST_DIR}/McxPluginAdapter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/McxPluginRpc.cpp"
    ${MCX_DRY_DSP_SRCS}
)

target_include_directories(abdmcx0x_engine PUBLIC
    "${MCX_ROOT}/Source"
    "${MCX_ROOT}/../ABDShared/Code"
    "${MCX_ROOT}/../ABDShared/SDKs/choc"
    "${MCX_ROOT}/../ABDShared/SDKs/miniaudio"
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
    ABDShared::Mcs48Synth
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
    ABDShared::Sys1mSynth
    ABDShared::Sys8Synth
    ABDShared::Matrix6kSynth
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
    VST3_TUID "414244534D4358305853594E54483031"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "MCX0"
)

if(WIN32 AND TARGET ABDMCX0X_Standalone AND EXISTS "${MCX_ROOT}/Assets/icons/abdmcx0x.rc")
    target_sources(ABDMCX0X_Standalone PRIVATE "${MCX_ROOT}/Assets/icons/abdmcx0x.rc")
endif()
