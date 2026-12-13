cmake_minimum_required(VERSION 3.22)
project(StageWide VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(STAGEWIDE_BUILD_DEV_TOOL "Build the console test / screenshot tool" OFF)
set(STAGEWIDE_JUCE_DIR "" CACHE PATH "Optional path to an existing JUCE checkout")

if(STAGEWIDE_JUCE_DIR)
    add_subdirectory(${STAGEWIDE_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

# Optional VST2 build. Steinberg no longer distributes or licenses the VST2 SDK,
# so it is not included. If you legitimately hold it (e.g. from the VST3 SDK
# 3.6.10 or older, or JUCE 5.3.2), point this at the folder that contains
# pluginterfaces/vst2.x/aeffect.h
set(STAGEWIDE_VST2_SDK "" CACHE PATH "Path to the VST2 SDK (optional)")
set(SW_FORMATS VST3)
if(STAGEWIDE_VST2_SDK)
    juce_set_vst2_sdk_path(${STAGEWIDE_VST2_SDK})
    list(APPEND SW_FORMATS VST2)
endif()

set(SW_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

juce_add_plugin(StageWide
    COMPANY_NAME "StageWide"
    PLUGIN_MANUFACTURER_CODE Stwd
    PLUGIN_CODE Swd1
    FORMATS ${SW_FORMATS}
    PRODUCT_NAME "StageWide"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Spatial
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(StageWide PRIVATE ${SW_SOURCES})

target_compile_definitions(StageWide PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(StageWide
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(STAGEWIDE_BUILD_DEV_TOOL)
    juce_add_console_app(StageWideDev PRODUCT_NAME "StageWideDev")
    target_sources(StageWideDev PRIVATE ${SW_SOURCES} Dev/DevMain.cpp)
    target_compile_definitions(StageWideDev PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(StageWideDev
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
