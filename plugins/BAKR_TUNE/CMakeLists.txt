cmake_minimum_required(VERSION 3.22)
project(BAKR_TUNE VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE : dossier local (-DJUCE_LOCAL_PATH=...) sinon téléchargé automatiquement
if(DEFINED JUCE_LOCAL_PATH)
    add_subdirectory(${JUCE_LOCAL_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(BAKR_TUNE
    COMPANY_NAME "BAKR"
    PLUGIN_MANUFACTURER_CODE Bakr
    PLUGIN_CODE BkTn
    FORMATS VST3
    PRODUCT_NAME "BAKR TUNE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx "Pitch Shift")

set(TUNE_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
set(TUNE_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_sources(BAKR_TUNE PRIVATE ${TUNE_SOURCES})
target_compile_definitions(BAKR_TUNE PUBLIC ${TUNE_DEFS} JUCE_ALSA=0 JUCE_JACK=0)
target_compile_options(BAKR_TUNE PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(BAKR_TUNE
    PRIVATE juce::juce_audio_processors juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Outil de test (mesure de justesse, démos audio, capture de l'interface) - pas compilé pour Windows
option(BAKR_TUNE_TEST "Construire l'outil de test" OFF)
if(BAKR_TUNE_TEST)
    juce_add_console_app(Test_Tune PRODUCT_NAME "Test_Tune")
    target_sources(Test_Tune PRIVATE Tools/TestTune.cpp ${TUNE_SOURCES})
    target_compile_definitions(Test_Tune PRIVATE ${TUNE_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="BAKR TUNE")
    target_link_libraries(Test_Tune PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
