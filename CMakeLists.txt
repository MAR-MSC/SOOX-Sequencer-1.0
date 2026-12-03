cmake_minimum_required(VERSION 3.22)
project(TechnoBleeps VERSION 0.2.0)
set(CMAKE_CXX_STANDARD 17)

# Copy the finished plugin into your plugin folder automatically (turn off on build servers)
option(COPY_AFTER_BUILD "Copy the plugin to the system plugin folder after building" ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

juce_add_plugin(TechnoBleeps
    COMPANY_NAME "Bleepworks"
    PLUGIN_MANUFACTURER_CODE Blpw
    PLUGIN_CODE Tbl1
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "Techno Bleeps"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD})

target_sources(TechnoBleeps PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.h)

target_compile_definitions(TechnoBleeps PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TechnoBleeps
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
