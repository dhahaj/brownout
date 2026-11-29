cmake_minimum_required(VERSION 3.22)

project(Brownout VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime so the .vst3 does not need the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(BROWNOUT_BUILD_TESTS "Build the offline test runner and the VST3 host check" ON)
option(BROWNOUT_STANDALONE "Also build a standalone app (handy for plugging a guitar straight in)" ON)
option(BROWNOUT_VST3_MANIFEST "Generate the VST3 moduleinfo.json (needs to run the plug-in at build time)" ON)
option(BROWNOUT_COPY_AFTER_BUILD "Copy the built plug-ins into the system plug-in folders (may need admin rights)" OFF)
set(BROWNOUT_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout (otherwise JUCE is downloaded)")

# ------------------------------------------------------------------------------
# JUCE
if(BROWNOUT_JUCE_DIR)
    add_subdirectory(${BROWNOUT_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
    # Downloads the JUCE 9.0.6 release archive once (no Git needed) into the build folder.
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    include(FetchContent)
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.6.zip)
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
# Plug-in
set(BROWNOUT_FORMATS VST3)
if(APPLE)
    list(APPEND BROWNOUT_FORMATS AU)
endif()
if(BROWNOUT_STANDALONE)
    list(APPEND BROWNOUT_FORMATS Standalone)
endif()

juce_add_plugin(Brownout
    COMPANY_NAME                "Stray Voltage"
    BUNDLE_ID                   com.strayvoltage.brownout
    PLUGIN_MANUFACTURER_CODE    StVo
    PLUGIN_CODE                 Brnt
    FORMATS                     ${BROWNOUT_FORMATS}
    PRODUCT_NAME                "Brownout"
    DESCRIPTION                 "Valve guitar amp head"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${BROWNOUT_COPY_AFTER_BUILD}
    VST3_CATEGORIES             Fx Distortion
    VST3_AUTO_MANIFEST          ${BROWNOUT_VST3_MANIFEST}
    AU_MAIN_TYPE                kAudioUnitType_Effect)

set(BROWNOUT_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/Presets.cpp
    Source/dsp/Engine.cpp
    Source/gui/Hardware.cpp
    Source/gui/LookAndFeel.cpp
    Source/gui/Widgets.cpp)

target_sources(Brownout PRIVATE ${BROWNOUT_SOURCES})
target_include_directories(Brownout PRIVATE Source)

set(BROWNOUT_DEFINES
    BROWNOUT_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_compile_definitions(Brownout PUBLIC ${BROWNOUT_DEFINES})

target_link_libraries(Brownout
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------------------
# Offline tests: renders test signals through the real processor and editor.
if(BROWNOUT_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    juce_add_console_app(BrownoutTests PRODUCT_NAME "BrownoutTests")
    target_sources(BrownoutTests PRIVATE tests/TestMain.cpp ${BROWNOUT_SOURCES})
    target_include_directories(BrownoutTests PRIVATE Source)
    target_compile_definitions(BrownoutTests PRIVATE ${BROWNOUT_DEFINES} BROWNOUT_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(BrownoutTests
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    # Loads the built .vst3 through JUCE's VST3 hosting code, like a DAW would.
    juce_add_console_app(BrownoutHostCheck PRODUCT_NAME "BrownoutHostCheck")
    target_sources(BrownoutHostCheck PRIVATE tests/HostCheck.cpp)
    target_compile_definitions(BrownoutHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(BrownoutHostCheck
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_dependencies(BrownoutHostCheck Brownout_VST3)
endif()
