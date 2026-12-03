cmake_minimum_required(VERSION 3.22)
project(BAKR_SKY VERSION 1.0.0)

# JUCE : utilise une installation locale si elle existe (JUCE_DIR),
# sinon la télécharge automatiquement (JUCE 8).
find_package(JUCE CONFIG QUIET)
if(NOT JUCE_FOUND)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(BAKR_COPY_AFTER_BUILD "Copier le VST3 dans le dossier VST3 du système" OFF)

juce_add_plugin(BAKR_SKY
    COMPANY_NAME "BAKR Audio"
    PRODUCT_NAME "BAKR SKY Compressor"
    PLUGIN_MANUFACTURER_CODE Bakr
    PLUGIN_CODE Bsky
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD ${BAKR_COPY_AFTER_BUILD}
)

# Génère JuceHeader.h (inclus par les sources)
juce_generate_juce_header(BAKR_SKY)

target_sources(BAKR_SKY PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_compile_features(BAKR_SKY PRIVATE cxx_std_17)
target_compile_definitions(BAKR_SKY PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(BAKR_SKY
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
