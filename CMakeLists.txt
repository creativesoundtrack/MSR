cmake_minimum_required(VERSION 3.22)
project(MinimalSimpleReverb VERSION 1.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(MSR_BUILD_PLUGIN "Build the JUCE VST3/AU plug-in (needs JUCE + system GUI libraries)" ON)
option(MSR_BUILD_TESTS "Build the stand-alone DSP test-suite" ON)
option(MSR_BUILD_TOOLS "Build developer tools (GUI snapshot)" OFF)

# NEVER enable fast-math: the engine relies on IEEE semantics for NaN/inf protection.
if(MSVC)
  add_compile_options(/fp:precise)
else()
  add_compile_options(-fno-fast-math)
endif()

add_library(msr_dsp INTERFACE)
target_include_directories(msr_dsp INTERFACE Source)
target_compile_features(msr_dsp INTERFACE cxx_std_17)

if(MSR_BUILD_TESTS)
  enable_testing()
  add_executable(msr_dsp_tests Tests/dsp_tests.cpp)
  target_link_libraries(msr_dsp_tests PRIVATE msr_dsp)
  target_compile_options(msr_dsp_tests PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2 -Wall -Wextra>)
  add_test(NAME dsp_tests COMMAND msr_dsp_tests)
endif()

if(MSR_BUILD_PLUGIN)
  # JUCE is expected in third_party/JUCE (clone of tag 8.0.8) or pass -DJUCE_DIR=...
  set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE" CACHE PATH "Path to the JUCE source tree")
  if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${JUCE_DIR}. Run: git clone --depth 1 --branch 8.0.8 "
                        "https://github.com/juce-framework/JUCE.git third_party/JUCE")
  endif()
  add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)

  set(MSR_FORMATS VST3)
  if(APPLE)
    list(APPEND MSR_FORMATS AU)
  endif()

  juce_add_plugin(MinimalSimpleReverb
    COMPANY_NAME "Creative Audio Tools"
    PRODUCT_NAME "Minimal Simple Reverb"
    PLUGIN_MANUFACTURER_CODE CrAt
    PLUGIN_CODE MsRv
    FORMATS ${MSR_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES "Fx" "Reverb"
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    COPY_PLUGIN_AFTER_BUILD FALSE
    BUNDLE_ID com.creativeaudiotools.minimalsimplereverb)

  target_sources(MinimalSimpleReverb PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

  target_compile_definitions(MinimalSimpleReverb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

  target_link_libraries(MinimalSimpleReverb
    PRIVATE
      msr_dsp
      juce::juce_audio_utils
    PUBLIC
      juce::juce_recommended_config_flags
      juce::juce_recommended_warning_flags)

  if(MSR_BUILD_TOOLS)
    juce_add_gui_app(msr_snapshot PRODUCT_NAME "msr_snapshot")
    target_sources(msr_snapshot PRIVATE Tools/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(msr_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
                               JucePlugin_Name="Minimal Simple Reverb" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(msr_snapshot PRIVATE msr_dsp juce::juce_audio_utils juce::juce_recommended_config_flags)
  endif()
endif()
