cmake_minimum_required(VERSION 3.22)

project(CasaDeCopasStutter VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Universal binary on Mac (Apple Silicon + Intel), works from macOS 10.13
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# Use a local JUCE checkout if present (./JUCE), otherwise download JUCE 8.0.10
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(CCS_COPY_AFTER_BUILD "Install the plugin into the system plug-in folder after building" ON)

if(APPLE)
    set(CCS_FORMATS AU VST3 Standalone)
elseif(WIN32)
    set(CCS_FORMATS VST3 Standalone)
else()
    set(CCS_FORMATS VST3)
endif()

juce_add_plugin(CasaDeCopasStutter
    COMPANY_NAME "Casa de Copas"
        PLUGIN_MANUFACTURER_CODE Ccdc
    PLUGIN_CODE Cstt
    FORMATS ${CCS_FORMATS}
    PRODUCT_NAME "Casa de Copas Stutter"
    BUNDLE_ID com.casadecopas.stutter
    DESCRIPTION "Tempo-synced stutter / beat repeater"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Delay
    COPY_PLUGIN_AFTER_BUILD ${CCS_COPY_AFTER_BUILD})

target_sources(CasaDeCopasStutter PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp)

target_compile_definitions(CasaDeCopasStutter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(CasaDeCopasStutter
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

