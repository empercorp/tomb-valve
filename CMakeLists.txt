cmake_minimum_required(VERSION 3.22)

project(TombValve VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(DEFINED ENV{CI})
    set(TOMB_VALVE_COPY_PLUGIN FALSE)
else()
    set(TOMB_VALVE_COPY_PLUGIN TRUE)
endif()

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
    set(TOMB_VALVE_FORMATS AU VST3 Standalone)
else()
    set(TOMB_VALVE_FORMATS VST3 Standalone)
endif()

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TombValve
    COMPANY_NAME "Emperess Corp"
    PRODUCT_NAME "Tomb. Valve"
    BUNDLE_ID "com.emperesscorp.tombvalve"
    PLUGIN_MANUFACTURER_CODE EmpC
    PLUGIN_CODE TVlv
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${TOMB_VALVE_COPY_PLUGIN}
    FORMATS ${TOMB_VALVE_FORMATS}
)

target_sources(TombValve
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/TombValveDSP.h
        Source/Presets.h
        Source/TombValveLookAndFeel.h
)

target_compile_definitions(TombValve
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(TombValve
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(TombValve)
