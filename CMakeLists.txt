cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Build Universal Binary for macOS" FORCE)
endif()

project(ABDMCX0X VERSION 1.0.0 LANGUAGES C CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/MP4)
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
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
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
    ABDShared::Sys1mSynth
    ABDShared::Sys8Synth
    ABDShared::Matrix6kSynth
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
if(MSVC)
    target_link_options(McxPhase1Tests PRIVATE /STACK:4194304)
endif()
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

add_executable(McxPhase16LazyAndZeroLeakageTests Tests/McxPhase16LazyAndZeroLeakageTests.cpp)
target_link_libraries(McxPhase16LazyAndZeroLeakageTests PRIVATE ABDMCX0X_Core)
add_test(NAME McxPhase16LazyAndZeroLeakageTests COMMAND McxPhase16LazyAndZeroLeakageTests)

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

add_executable(Sys1mSoundEngineTests Tests/Sys1mSoundEngineTests.cpp)
target_link_libraries(Sys1mSoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(Sys1mSoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME Sys1mSoundEngineTests COMMAND Sys1mSoundEngineTests)

add_executable(Sys8SoundEngineTests Tests/Sys8SoundEngineTests.cpp)
target_link_libraries(Sys8SoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(Sys8SoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME Sys8SoundEngineTests COMMAND Sys8SoundEngineTests)

add_executable(Matrix6kSoundEngineTests Tests/Matrix6kSoundEngineTests.cpp)
target_link_libraries(Matrix6kSoundEngineTests PRIVATE ABDMCX0X_Core)
if(MSVC)
    target_link_options(Matrix6kSoundEngineTests PRIVATE /STACK:4194304)
endif()
add_test(NAME Matrix6kSoundEngineTests COMMAND Matrix6kSoundEngineTests)

add_executable(McxAudioRenderDemo Tests/McxAudioRenderDemo.cpp)
target_link_libraries(McxAudioRenderDemo PRIVATE ABDMCX0X_Core)

add_executable(McxSc55BankRenderDemo Tests/McxSc55BankRenderDemo.cpp)
target_link_libraries(McxSc55BankRenderDemo PRIVATE ABDMCX0X_Core)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sc55_quick_test.abdbank")
    add_test(NAME McxSc55BankRenderDemo COMMAND McxSc55BankRenderDemo "${CMAKE_CURRENT_SOURCE_DIR}/sc55_quick_test.abdbank")
endif()
