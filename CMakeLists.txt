cmake_minimum_required(VERSION 3.22)

project(VariableBreakpointSynth VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
elseif (DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("$ENV{JUCE_DIR}" JUCE)
else()
    message(FATAL_ERROR "JUCE not found. Add it as ./JUCE or set JUCE_DIR to a JUCE checkout.")
endif()

juce_add_plugin(VariableBreakpointSynth
    COMPANY_NAME "Codex"
    BUNDLE_ID "com.codex.variablebreakpointsynth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE CdxA
    PLUGIN_CODE Vbsy
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Variable Breakpoint Synth"
)

juce_generate_juce_header(VariableBreakpointSynth)

target_sources(VariableBreakpointSynth
    PRIVATE
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/SynthVoice.cpp
        Source/SynthVoice.h
        Source/FunctionGenerator.cpp
        Source/FunctionGenerator.h
        Source/ModularPatch.h
)

target_compile_definitions(VariableBreakpointSynth
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
)

target_link_libraries(VariableBreakpointSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
