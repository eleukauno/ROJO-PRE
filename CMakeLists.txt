cmake_minimum_required(VERSION 3.22)

project(ROJOPRE VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS minimo")

# JUCE se descarga solo (para usar una copia local: -DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/a/JUCE)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

set(RJ_FORMATS VST3)
if(APPLE)
    list(APPEND RJ_FORMATS AU)
endif()

juce_add_plugin(RojoPre
    PRODUCT_NAME "ROJO-PRE"
    COMPANY_NAME "eleukauno"
    BUNDLE_ID "com.eleukauno.rojopre"
    PLUGIN_MANUFACTURER_CODE Eleu
    PLUGIN_CODE Rjp1
    FORMATS ${RJ_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(RojoPre PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(RojoPre PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RojoPre
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test interno (no hace falta para usar el plugin)
option(RJ_BUILD_TESTS "Compilar test del plugin" OFF)
if(RJ_BUILD_TESTS)
    juce_add_console_app(RojoPreTest PRODUCT_NAME "RojoPreTest")
    target_sources(RojoPreTest PRIVATE tests/plugin_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(RojoPreTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ROJO-PRE" JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(RojoPreTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics)
endif()
