cmake_minimum_required(VERSION 3.22)
project(FlakitoTimeFX VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(juce)

juce_add_plugin(FlakitoTimeFX
    COMPANY_NAME            "Flakito"
    PLUGIN_MANUFACTURER_CODE Flkt
    PLUGIN_CODE             Ftfx
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "Flakito Time FX"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    VST3_CATEGORIES         Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(FlakitoTimeFX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(FlakitoTimeFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(FlakitoTimeFX
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags)
