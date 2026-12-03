cmake_minimum_required(VERSION 3.22)

# The deployment target must be set before project(): JUCE and the compiler
# read it when the toolchain is configured. Setting it afterwards is ignored
# by parts of the build and the installed binaries end up with the SDK's
# minimum (minos 27.2), so they cannot load on macOS 11–26.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version" FORCE)

project(Kusic4ntares VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Universal by default so the plug-ins also load in hosts running under Rosetta.
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures" FORCE)
endif()

if(NOT DEFINED JUCE_PATH)
    set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.tooling/JUCE")
endif()

if(NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE not found at ${JUCE_PATH}.\n"
        "Run scripts/bootstrap.sh, or pass -DJUCE_PATH=/path/to/JUCE")
endif()

add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Portable DSP core (no JUCE dependency, unit-testable on its own)
# ---------------------------------------------------------------------------
add_library(k4_dsp STATIC
    Source/dsp/Fft.cpp
    Source/dsp/PitchDetector.cpp
    Source/dsp/Psola.cpp
    Source/dsp/FormantCorrector.cpp
    Source/dsp/ScaleTable.cpp
    Source/dsp/TuningEngine.cpp
    Source/dsp/KeyDetector.cpp
    Source/dsp/TempoDetector.cpp
)
target_include_directories(k4_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_compile_features(k4_dsp PUBLIC cxx_std_17)
if(APPLE)
    target_compile_options(k4_dsp PRIVATE -O3 -ffast-math)
endif()

# AU exists only on macOS; VST3 and the standalone app are built everywhere.
if(APPLE)
    set(K4_PLUGIN_FORMATS AU VST3 Standalone)
else()
    set(K4_PLUGIN_FORMATS VST3 Standalone)
endif()

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(Kusic4ntares
    COMPANY_NAME "Kusic Audio"
    BUNDLE_ID "com.kusic.autotunesuite"
    PLUGIN_MANUFACTURER_CODE REAt
    PLUGIN_CODE Pch1
    FORMATS ${K4_PLUGIN_FORMATS}
    VERSION 1.2.0
    PRODUCT_NAME "Kusic Auto-Tune Suite"
    DESCRIPTION "Real-time vocal pitch correction suite"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    VST3_CATEGORIES "Fx"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon-small.png"
)

target_sources(Kusic4ntares PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/Knob.cpp
    Source/ui/PitchScope.cpp
    Source/ui/NoteKeyboard.cpp
    Source/ui/MetaKeyboard.cpp
    Source/ui/MetaControls.cpp
    Source/ui/Orb.cpp
    Source/ui/LookAndFeel.cpp
)

target_include_directories(Kusic4ntares PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(Kusic4ntares PRIVATE k4_dsp
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_dsp)

target_compile_definitions(Kusic4ntares PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
)

juce_generate_juce_header(Kusic4ntares)

# ---------------------------------------------------------------------------
# Kusic KeyFinder — companion key/scale detector
# ---------------------------------------------------------------------------
juce_add_plugin(REATechKeyFinder
    COMPANY_NAME "Kusic Audio"
    BUNDLE_ID "com.kusic.keyfinder"
    PLUGIN_MANUFACTURER_CODE REAt
    PLUGIN_CODE Kfnd
    FORMATS ${K4_PLUGIN_FORMATS}
    VERSION 1.2.0
    PRODUCT_NAME "Kusic KeyFinder"
    DESCRIPTION "Key and scale detection for vocal production"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    VST3_CATEGORIES "Fx"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon-small.png"
)

target_sources(REATechKeyFinder PRIVATE
    Source/keyfinder/KeyFinderProcessor.cpp
    Source/keyfinder/KeyFinderEditor.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/Knob.cpp
)

target_include_directories(REATechKeyFinder PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(REATechKeyFinder PRIVATE
    k4_dsp
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_dsp
)
target_compile_definitions(REATechKeyFinder PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_MP3AUDIOFORMAT=1
)
juce_generate_juce_header(REATechKeyFinder)

if(APPLE)
    foreach(kf_target REATechKeyFinder_AU REATechKeyFinder_VST3 REATechKeyFinder_Standalone)
        if(TARGET ${kf_target})
            add_custom_command(TARGET ${kf_target} POST_BUILD
                COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/scripts/sign-one.sh"
                        "$<TARGET_BUNDLE_DIR:${kf_target}>"
                COMMENT "Signing ${kf_target}"
                VERBATIM)
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Offline DSP test / measurement harness
# ---------------------------------------------------------------------------
juce_add_console_app(Kusic4ntaresTests PRODUCT_NAME "kusic4ntares-tests")

target_sources(Kusic4ntaresTests PRIVATE Tests/TestMain.cpp)
target_link_libraries(Kusic4ntaresTests PRIVATE k4_dsp juce::juce_core)
target_compile_definitions(Kusic4ntaresTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
)

# ---------------------------------------------------------------------------
# Offscreen UI renderer (visual check without a window server)
# ---------------------------------------------------------------------------
juce_add_console_app(kusic4ntares-ui-snapshot PRODUCT_NAME "kusic4ntares-ui-snapshot")

target_sources(kusic4ntares-ui-snapshot PRIVATE
    Tools/RenderUI.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/Knob.cpp
    Source/ui/PitchScope.cpp
    Source/ui/NoteKeyboard.cpp
    Source/ui/MetaKeyboard.cpp
    Source/ui/MetaControls.cpp
    Source/ui/Orb.cpp
    Source/ui/LookAndFeel.cpp
)

target_include_directories(kusic4ntares-ui-snapshot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(kusic4ntares-ui-snapshot PRIVATE
    k4_dsp
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_dsp
    juce::juce_gui_extra
)
target_compile_definitions(kusic4ntares-ui-snapshot PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
)
juce_generate_juce_header(kusic4ntares-ui-snapshot)

# ---------------------------------------------------------------------------
# Host integration test: loads the installed AU and VST3 through JUCE's
# plug-in host layer (the same path a DAW uses).
# ---------------------------------------------------------------------------
juce_add_console_app(kusic4ntares-plugin-test PRODUCT_NAME "kusic4ntares-plugin-test")

target_sources(kusic4ntares-plugin-test PRIVATE Tools/PluginHostTest.cpp)
target_link_libraries(kusic4ntares-plugin-test PRIVATE
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_gui_extra
)
target_compile_definitions(kusic4ntares-plugin-test PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
    JUCE_PLUGINHOST_VST3=1
)
if(APPLE)
    target_compile_definitions(kusic4ntares-plugin-test PRIVATE JUCE_PLUGINHOST_AU=1)
endif()
juce_generate_juce_header(kusic4ntares-plugin-test)

# ---------------------------------------------------------------------------
# Sign every bundle after it is built.
#
# This checkout lives in an iCloud-managed folder, so macOS tags copied bundles
# with com.apple.quarantine. Gatekeeper then offers to trash them and the VST3
# refuses to load. Signing here means the build output is always usable.
# ---------------------------------------------------------------------------
if(APPLE)
    foreach(k4_target Kusic4ntares_AU Kusic4ntares_VST3 Kusic4ntares_Standalone)
        if(TARGET ${k4_target})
            add_custom_command(TARGET ${k4_target} POST_BUILD
                COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/scripts/sign-one.sh"
                        "$<TARGET_BUNDLE_DIR:${k4_target}>"
                COMMENT "Signing ${k4_target}"
                VERBATIM)
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Offscreen KeyFinder UI renderer
# ---------------------------------------------------------------------------
juce_add_console_app(kusic4ntares-kf-snapshot PRODUCT_NAME "kusic4ntares-kf-snapshot")
target_sources(kusic4ntares-kf-snapshot PRIVATE
    Tools/RenderKeyFinder.cpp
    Source/keyfinder/KeyFinderProcessor.cpp
    Source/keyfinder/KeyFinderEditor.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/Knob.cpp
)
target_include_directories(kusic4ntares-kf-snapshot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(kusic4ntares-kf-snapshot PRIVATE
    k4_dsp juce::juce_audio_utils juce::juce_audio_devices juce::juce_dsp juce::juce_gui_extra)
target_compile_definitions(kusic4ntares-kf-snapshot PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1)
juce_generate_juce_header(kusic4ntares-kf-snapshot)

# ---------------------------------------------------------------------------
# Offline renderer: the separate workflow for Graph Mode / time correction.
# ---------------------------------------------------------------------------
juce_add_console_app(reat-tech-render PRODUCT_NAME "reat-tech-render")
target_sources(reat-tech-render PRIVATE Tools/OfflineRender.cpp)
target_include_directories(reat-tech-render PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(reat-tech-render PRIVATE
    k4_dsp juce::juce_audio_formats juce::juce_audio_utils)
target_compile_definitions(reat-tech-render PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
juce_generate_juce_header(reat-tech-render)
