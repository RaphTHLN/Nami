cmake_minimum_required(VERSION 3.25)

project(Nami VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(NAMI_BUILD_TESTS "Build the Catch2 test-suite" ON)
option(NAMI_BUILD_BENCHMARKS "Build the CPU benchmark executable" ON)

include(cmake/Dependencies.cmake)

# Kotoba Audio design system (JUCE module kotoba_ui + embedded fonts), shared by every
# Kotoba Audio plug-in. A sibling checkout is used when present, else it is fetched.
set(KOTOBA_DESIGN_SYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../DesignSystem" CACHE PATH "Kotoba Audio design system")
if(NOT EXISTS "${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")
    include(FetchContent)
    FetchContent_Declare(KotobaDesignSystem GIT_REPOSITORY https://github.com/kotoba-audio/DesignSystem.git GIT_TAG main GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(KotobaDesignSystem)
    set(KOTOBA_DESIGN_SYSTEM_DIR "${kotobadesignsystem_SOURCE_DIR}")
endif()
include("${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")

# ---------------------------------------------------------------------------
# NamiCore: every DSP / state / UI source, shared by the plugin and the tests.
# INTERFACE library => sources are compiled into each consumer, which keeps
# JUCE's module model happy (each binary gets exactly one copy of the modules).
# ---------------------------------------------------------------------------
add_library(NamiCore INTERFACE)

file(GLOB_RECURSE NAMI_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/state/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/*.cpp)

target_sources(NamiCore INTERFACE ${NAMI_CORE_SOURCES})
target_include_directories(NamiCore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(NamiCore INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_SILENCE_XCODE_15_LINKER_WARNING=1
    NAMI_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(NamiCore INTERFACE
    NamiResources
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_opengl
    juce::juce_recommended_config_flags)

# Embedded resources (factory presets). Built from resources/. The fonts come from
# the design system (KotobaFontData, linked by kotoba_ui_add_to).
file(GLOB_RECURSE NAMI_RESOURCE_FILES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/resources/presets/*.json)
list(APPEND NAMI_RESOURCE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/resources/README.md)
juce_add_binary_data(NamiResources NAMESPACE NamiData SOURCES ${NAMI_RESOURCE_FILES})
set_target_properties(NamiResources PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
set(NAMI_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NAMI_FORMATS AU)
endif()

juce_add_plugin(Nami
    PRODUCT_NAME "Nami"
    COMPANY_NAME "Kotoba Audio"
    BUNDLE_ID "com.kotobaaudio.nami"
    PLUGIN_MANUFACTURER_CODE Ktba
    PLUGIN_CODE Nami
    FORMATS ${NAMI_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/icon-1024.png")

# Intentional exact float comparisons (change detection) and `default:` in enum
# switches are part of the code style; everything else from JUCE's set stays on.
# Linked after juce_recommended_warning_flags so these flags come last.
add_library(NamiWarningOverrides INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(NamiWarningOverrides INTERFACE -Wno-float-equal -Wno-switch-enum)
endif()

target_link_libraries(Nami PRIVATE
    NamiCore
    juce::juce_recommended_warning_flags
    juce::juce_recommended_lto_flags
    NamiWarningOverrides)
kotoba_ui_add_to(Nami)

# ---------------------------------------------------------------------------
# Tests & benchmarks
# ---------------------------------------------------------------------------
if(NAMI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(NAMI_BUILD_BENCHMARKS)
    add_subdirectory(bench)
endif()

option(NAMI_BUILD_TOOLS "Build developer tools (UI snapshot renderer)" ON)
if(NAMI_BUILD_TOOLS)
    add_subdirectory(tools/snapshot)
endif()
