cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Build Universal Binary for macOS" FORCE)
endif()

project(ABDMCX0X VERSION 0.1.0 LANGUAGES C CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/MP4)
endif()

option(MCX_HEADLESS_ONLY "Build only headless C++20 core and unit tests (no JUCE dependency)" ON)

# ==============================================================================
# 1. JUCE 9 + Windows WebView2 Static Linking (MUST precede ABDShared/Code)
# ==============================================================================
if(NOT MCX_HEADLESS_ONLY)
    # H1/H3: hardware MIDI detection and codecs are JUCE-only; headless core and wasm stay JUCE-free.
    set(ABDSHARED_BUILD_HARDWAREMIDIDETECT ON CACHE BOOL "" FORCE)
    set(ABDSHARED_BUILD_HARDWAREDRIVERS ON CACHE BOOL "" FORCE)
    find_package(nlohmann_json QUIET)
    if(NOT TARGET nlohmann_json::nlohmann_json AND NOT TARGET nlohmann_json)
        foreach(_mcx_json_inc
                "${CMAKE_CURRENT_SOURCE_DIR}/../ABDEep/build/_deps/nlohmann_json-src/single_include"
                "${CMAKE_CURRENT_SOURCE_DIR}/../ABDAudioLab/build/_deps/nlohmann_json-src/single_include")
            if(EXISTS "${_mcx_json_inc}/nlohmann/json.hpp")
                add_library(nlohmann_json::nlohmann_json INTERFACE IMPORTED)
                set_target_properties(nlohmann_json::nlohmann_json PROPERTIES
                    INTERFACE_INCLUDE_DIRECTORIES "${_mcx_json_inc}")
                message(STATUS "ABDMCX0X: using nlohmann_json headers at ${_mcx_json_inc}")
                break()
            endif()
        endforeach()
    endif()
    if(WIN32)
        set(JUCE_USE_WIN_WEBVIEW2 ON CACHE BOOL "Use WebView2 on Windows" FORCE)
        if(NOT DEFINED JUCE_WEBVIEW2_PACKAGE_LOCATION)
            if(DEFINED WEBVIEW2_PACKAGE_DIR AND EXISTS "${WEBVIEW2_PACKAGE_DIR}")
                set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${WEBVIEW2_PACKAGE_DIR}" CACHE PATH "WebView2 package location")
            elseif(DEFINED ENV{WEBVIEW2_PACKAGE_DIR} AND EXISTS "$ENV{WEBVIEW2_PACKAGE_DIR}")
                set(JUCE_WEBVIEW2_PACKAGE_LOCATION "$ENV{WEBVIEW2_PACKAGE_DIR}" CACHE PATH "WebView2 package location")
            elseif(DEFINED ENV{WEBVIEW2_PACKAGE_LOCATION} AND EXISTS "$ENV{WEBVIEW2_PACKAGE_LOCATION}")
                set(JUCE_WEBVIEW2_PACKAGE_LOCATION "$ENV{WEBVIEW2_PACKAGE_LOCATION}" CACHE PATH "WebView2 package location")
            elseif(DEFINED ENV{USERPROFILE} AND EXISTS "$ENV{USERPROFILE}/AppData/Local/PackageManagement/NuGet/Packages")
                set(JUCE_WEBVIEW2_PACKAGE_LOCATION "$ENV{USERPROFILE}/AppData/Local/PackageManagement/NuGet/Packages" CACHE PATH "WebView2 package location")
            endif()
        endif()
        add_compile_definitions(
            JUCE_USE_WIN_WEBVIEW2=1
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        )
    endif()

    if(NOT DEFINED JUCE_PATH)
        if(DEFINED ENV{JUCE_PATH} AND EXISTS "$ENV{JUCE_PATH}/CMakeLists.txt")
            set(JUCE_PATH "$ENV{JUCE_PATH}")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDEep/JUCE/CMakeLists.txt")
            set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../ABDEep/JUCE")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDMS2000/GITS/JUCE/CMakeLists.txt")
            set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../ABDMS2000/GITS/JUCE")
        elseif(EXISTS "C:/JUCE/CMakeLists.txt")
            set(JUCE_PATH "C:/JUCE")
        endif()
    endif()

    if(EXISTS "${JUCE_PATH}/CMakeLists.txt")
        add_subdirectory("${JUCE_PATH}" juce)
    else()
        find_package(JUCE 9 CONFIG REQUIRED)
    endif()
endif()

# ==============================================================================
# 2. Shared Infrastructure Discovery: ABDShared & ABDBankManager
# ==============================================================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code/CMakeLists.txt")
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code")
endif()

set(ABDSHARED_BUILD_DSPCORE_TESTS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_SYNTHCORE_TESTS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_SYNTHENGINES_TESTS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_DSPEFFECTS_TESTS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
if(MCX_HEADLESS_ONLY)
    set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
else()
    set(ABDSHARED_BUILD_HARDWAREDRIVERS ON CACHE BOOL "" FORCE)
endif()
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)

if(DEFINED ABDSHARED_CODE_DIR)
    add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/DspSources.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/DspSourcesP4.cmake")

# ==============================================================================
# 3. Headless C++20 Core Library & Verification Targets
# ==============================================================================
add_library(ABDMCX0X_Core STATIC ${MCX_CORE_DSP_SOURCES})
target_include_directories(ABDMCX0X_Core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    "${ABDSHARED_CODE_DIR}"
)
target_compile_features(ABDMCX0X_Core PUBLIC cxx_std_20)
target_link_libraries(ABDMCX0X_Core PUBLIC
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
    ABDShared::SynthCore
    ABDShared::DspCore
    ABDShared::DspEffects
    ABDShared::DiagnosticProbe
)

add_executable(McxPhase0Tests Tests/McxPhase0Tests.cpp)
target_link_libraries(McxPhase0Tests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase0Tests COMMAND McxPhase0Tests)

add_executable(McxPhase1Tests Tests/McxPhase1Tests.cpp)
target_link_libraries(McxPhase1Tests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase1Tests COMMAND McxPhase1Tests)

add_executable(McxPhase2Tests Tests/McxPhase2Tests.cpp)
target_link_libraries(McxPhase2Tests PRIVATE ABDMCX0X_Core)
target_compile_definitions(McxPhase2Tests PRIVATE
    ABDSHARED_CONTRACTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Contracts"
)
add_test(NAME McxPhase2Tests COMMAND McxPhase2Tests)

add_executable(McxPhase3Tests Tests/McxPhase3Tests.cpp)
target_link_libraries(McxPhase3Tests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase3Tests COMMAND McxPhase3Tests)

add_executable(McxPhase4Tests Tests/McxPhase4Tests.cpp)
target_link_libraries(McxPhase4Tests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase4Tests COMMAND McxPhase4Tests)

add_executable(McxPhase5Tests Tests/McxPhase5Tests.cpp)
target_link_libraries(McxPhase5Tests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase5Tests COMMAND McxPhase5Tests)

add_executable(McxPhase6CoreInfraTests Tests/McxPhase6CoreInfraTests.cpp)
target_link_libraries(McxPhase6CoreInfraTests PRIVATE ABDMCX0X_Core)
target_compile_definitions(McxPhase6CoreInfraTests PRIVATE
    ABDSHARED_CONTRACTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Contracts"
)
add_test(NAME McxPhase6CoreInfraTests COMMAND McxPhase6CoreInfraTests)

add_executable(McxPhase7SequencerTests Tests/McxPhase7SequencerTests.cpp)
target_link_libraries(McxPhase7SequencerTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase7SequencerTests COMMAND McxPhase7SequencerTests)

add_executable(McxPhase8MultiEngineTests Tests/McxPhase8MultiEngineTests.cpp)
target_link_libraries(McxPhase8MultiEngineTests PRIVATE ABDMCX0X_Core)
# This harness keeps five McxEngine instances on the stack (~1.14 MB frame on MSVC).
if(MSVC)
    target_link_options(McxPhase8MultiEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME McxPhase8MultiEngineTests COMMAND McxPhase8MultiEngineTests)

add_executable(McxPhase9SongScenesTests Tests/McxPhase9SongScenesTests.cpp)
target_link_libraries(McxPhase9SongScenesTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase9SongScenesTests COMMAND McxPhase9SongScenesTests)

add_executable(McxPhase10RackChassisTests Tests/McxPhase10RackChassisTests.cpp)
target_link_libraries(McxPhase10RackChassisTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase10RackChassisTests COMMAND McxPhase10RackChassisTests)

add_executable(McxAkaiS2000RackTests Tests/McxAkaiS2000RackTests.cpp)
target_link_libraries(McxAkaiS2000RackTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxAkaiS2000RackTests COMMAND McxAkaiS2000RackTests)

add_executable(McxPhase11SanitizationTests Tests/McxPhase11SanitizationTests.cpp)
target_link_libraries(McxPhase11SanitizationTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase11SanitizationTests COMMAND McxPhase11SanitizationTests)

add_executable(McxPhase12SixtyFourPartsTests Tests/McxPhase12SixtyFourPartsTests.cpp)
target_link_libraries(McxPhase12SixtyFourPartsTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase12SixtyFourPartsTests COMMAND McxPhase12SixtyFourPartsTests)

add_executable(McxChordEngineTests Tests/McxChordEngineTests.cpp)
target_link_libraries(McxChordEngineTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxChordEngineTests COMMAND McxChordEngineTests)

add_executable(McxDawStateTests Tests/McxDawStateTests.cpp)
target_link_libraries(McxDawStateTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxDawStateTests COMMAND McxDawStateTests)

add_executable(McxPhase15LivePerfTests Tests/McxPhase15LivePerfTests.cpp)
target_link_libraries(McxPhase15LivePerfTests PRIVATE ABDMCX0X_Core)
target_compile_definitions(McxPhase15LivePerfTests PRIVATE
    MCX_MIDILEARN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/MidiLearn"
)
add_test(NAME McxPhase15LivePerfTests COMMAND McxPhase15LivePerfTests)

add_executable(Tr808SoundEngineTests Tests/Tr808SoundEngineTests.cpp)
target_link_libraries(Tr808SoundEngineTests PRIVATE ABDMCX0X_Core)
add_test(NAME Tr808SoundEngineTests COMMAND Tr808SoundEngineTests)

add_executable(TrDrumsP4Tests Tests/TrDrumsP4Tests.cpp)
target_link_libraries(TrDrumsP4Tests PRIVATE ABDMCX0X_Core)
add_test(NAME TrDrumsP4Tests COMMAND TrDrumsP4Tests)

add_executable(TrDrumsSoundEngineTests Tests/TrDrumsSoundEngineTests.cpp)
target_link_libraries(TrDrumsSoundEngineTests PRIVATE ABDMCX0X_Core)
add_test(NAME TrDrumsSoundEngineTests COMMAND TrDrumsSoundEngineTests)

add_executable(MinMgSoundEngineTests Tests/MinMgSoundEngineTests.cpp)
target_link_libraries(MinMgSoundEngineTests PRIVATE ABDMCX0X_Core)
add_test(NAME MinMgSoundEngineTests COMMAND MinMgSoundEngineTests)

add_executable(MikroViusSoundEngineTests Tests/MikroViusSoundEngineTests.cpp)
target_link_libraries(MikroViusSoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(MikroViusSoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME MikroViusSoundEngineTests COMMAND MikroViusSoundEngineTests)

add_executable(AbyssMindSoundEngineTests Tests/AbyssMindSoundEngineTests.cpp)
target_link_libraries(AbyssMindSoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(AbyssMindSoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME AbyssMindSoundEngineTests COMMAND AbyssMindSoundEngineTests)

add_executable(Pro008SoundEngineTests Tests/Pro008SoundEngineTests.cpp)
target_link_libraries(Pro008SoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(Pro008SoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME Pro008SoundEngineTests COMMAND Pro008SoundEngineTests)

add_executable(McxAudioRenderDemo Tests/McxAudioRenderDemo.cpp)
target_link_libraries(McxAudioRenderDemo PRIVATE ABDMCX0X_Core)

add_executable(McxSc55BankRenderDemo Tests/McxSc55BankRenderDemo.cpp)
target_link_libraries(McxSc55BankRenderDemo PRIVATE ABDMCX0X_Core)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sc55_quick_test.abdbank")
    add_test(NAME McxSc55BankRenderDemo COMMAND McxSc55BankRenderDemo "${CMAKE_CURRENT_SOURCE_DIR}/sc55_quick_test.abdbank")
endif()

# ==============================================================================
# 3b. WebUI embebida en BinaryData (T7.2b / S11.6)
# ------------------------------------------------------------------------------
# Release no lee el arbol del repositorio: index.html, assets/, wasm/,
# midilearn/ y abdbank/ (~16 MB) viajan en el binario y el provider los sirve
# desde originalFilenames[]. `banks/` queda FUERA a proposito: son los bancos
# de usuario (8,1 GB en el arbol de desarrollo) y se sirven del payload que
# acompana al ejecutable, igual que en Debug.
# ==============================================================================
set(MCX_EMBEDDED_WEBUI 0)
if(NOT MCX_HEADLESS_ONLY)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/WebUI/dist/index.html")
        file(GLOB_RECURSE MCX_WEBUI_ASSETS LIST_DIRECTORIES FALSE "WebUI/dist/*")
        list(FILTER MCX_WEBUI_ASSETS EXCLUDE REGEX "/WebUI/dist/banks/")
        list(LENGTH MCX_WEBUI_ASSETS MCX_WEBUI_ASSET_COUNT)
        if(MCX_WEBUI_ASSET_COUNT GREATER 0)
            juce_add_binary_data(ABDMCX0X_WebUI
                HEADER_NAME "McxWebUIAssets.h"
                NAMESPACE "McxWebUIAssets"
                SOURCES ${MCX_WEBUI_ASSETS}
            )

            # juceaide escribe solo el basename en originalFilenames[], asi que
            # `index.html` (raiz) y `abdbank/index.html` son indistinguibles y ganaba
            # el primero del catalogo (la app de bancos). Se genera la tabla de rutas
            # relativas a WebUI/dist en el MISMO orden que MCX_WEBUI_ASSETS.
            set(MCX_WEBUI_PATHS_DIR "${CMAKE_CURRENT_BINARY_DIR}/mcx_webui_paths")
            file(MAKE_DIRECTORY "${MCX_WEBUI_PATHS_DIR}")
            set(MCX_WEBUI_PATHS_H "// Generado por CMake: rutas relativas a WebUI/dist en el mismo orden\n// que McxWebUIAssets::namedResourceList y originalFilenames.\n#pragma once\n\nnamespace McxWebUIAssetPaths\n{\n    inline const char* const paths[] =\n    {\n")
            foreach(MCX_WEBUI_ASSET IN LISTS MCX_WEBUI_ASSETS)
                file(RELATIVE_PATH MCX_WEBUI_ASSET_REL
                     "${CMAKE_CURRENT_SOURCE_DIR}/WebUI/dist" "${MCX_WEBUI_ASSET}")
                file(TO_CMAKE_PATH "${MCX_WEBUI_ASSET_REL}" MCX_WEBUI_ASSET_REL)
                string(APPEND MCX_WEBUI_PATHS_H "        \"${MCX_WEBUI_ASSET_REL}\",\n")
            endforeach()
            string(APPEND MCX_WEBUI_PATHS_H "    };\n}\n")
            file(WRITE "${MCX_WEBUI_PATHS_DIR}/McxWebUIAssetPaths.h" "${MCX_WEBUI_PATHS_H}")
            target_include_directories(ABDMCX0X_WebUI INTERFACE "${MCX_WEBUI_PATHS_DIR}")
            set(MCX_EMBEDDED_WEBUI 1)
            message(STATUS "MCX WebUI: ${MCX_WEBUI_ASSET_COUNT} ficheros de WebUI/dist embebidos (banks/ excluido)")
        endif()
    else()
        message(WARNING
            "WebUI/dist/index.html no existe: la UI no se embebe y Release solo "
            "podria servirla del payload. Genera el bundle antes de configurar.")
    endif()
endif()

# ==============================================================================
# 4. Full JUCE 9 Standalone + VST3 Plugin Targets (Phase 3C)
# ==============================================================================
if(NOT MCX_HEADLESS_ONLY AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin/PluginProcessor.cpp")
    juce_add_plugin(ABDMCX0X
        COMPANY_NAME "ABDSynths"
        PLUGIN_MANUFACTURER_CODE ABDS
        PLUGIN_CODE MCXX
        FORMATS Standalone VST3
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        PRODUCT_NAME "ABDMCX0X"
        NEEDS_WEBVIEW2 TRUE
    )
    target_sources(ABDMCX0X PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/Plugin/McxProcessorHostHelpers.cpp
    )
    target_include_directories(ABDMCX0X PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${ABDSHARED_CODE_DIR}"
    )
    target_compile_definitions(ABDMCX0X PRIVATE
        ABDSHARED_CONTRACTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Contracts"
        MCX_MIDILEARN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/MidiLearn"
        ABDMCX0X_PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        MCX_EMBEDDED_WEBUI=${MCX_EMBEDDED_WEBUI}
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
    target_link_libraries(ABDMCX0X PRIVATE
        ABDMCX0X_Core
        ABDShared::WebView2Bridge
        ABDShared::HardwareMidiDetect
        ABDShared::HardwareDrivers
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    )
    if(TARGET ABDMCX0X_WebUI)
        target_link_libraries(ABDMCX0X PRIVATE ABDMCX0X_WebUI)
    endif()
endif()
