cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build Universal Binary")

project(HeavyMixMaster VERSION 2.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(HeavyMixMaster
    COMPANY_NAME "HeavyAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE HvAu
    PLUGIN_CODE HvMx
    FORMATS AU
    PRODUCT_NAME "HeavyMixMaster"
)

target_sources(HeavyMixMaster
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(HeavyMixMaster
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(HeavyMixMaster
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

option(HMM_TESTS "Build DSP and JUCE processor tests" OFF)
if(HMM_TESTS)
    enable_testing()
    add_executable(HmmDspTests Tests/Dsp.cpp)
    target_include_directories(HmmDspTests PRIVATE Source)
    add_test(NAME dsp COMMAND HmmDspTests)

    add_executable(HmmMetalTests Tests/Metal.cpp)
    target_include_directories(HmmMetalTests PRIVATE Source)
    add_test(NAME metal COMMAND HmmMetalTests)
    add_executable(HmmSafetyTests Tests/Safety.cpp)
    target_include_directories(HmmSafetyTests PRIVATE Source)
    add_test(NAME safety COMMAND HmmSafetyTests)
    add_executable(HmmEngineTests Tests/Engine.cpp)
    target_include_directories(HmmEngineTests PRIVATE Source)
    add_test(NAME engine COMMAND HmmEngineTests)

    add_executable(HmmProcessorTests Tests/Processor.cpp)
    target_include_directories(HmmProcessorTests PRIVATE Source)
    target_link_libraries(HmmProcessorTests PRIVATE HeavyMixMaster juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME processor COMMAND HmmProcessorTests)
endif()
