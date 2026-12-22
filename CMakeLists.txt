cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(Scatter VERSION 1.0.1 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
  set(FORMATS AU VST3)
else()
  set(FORMATS VST3)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(Scatter
  PRODUCT_NAME "SCATTER"
  COMPANY_NAME "Robby East"
  BUNDLE_ID com.robbyeast.scatter
  PLUGIN_MANUFACTURER_CODE Rbst
  PLUGIN_CODE Sctr
  FORMATS ${FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Scatter PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(Scatter PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Scatter PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(SCATTER_TESTS "Build the headless check" OFF)
if(SCATTER_TESTS)
  juce_add_console_app(ScatterCheck)
  target_sources(ScatterCheck PRIVATE tests/check.cpp Source/Plugin.cpp Source/Editor.cpp)
  target_compile_definitions(ScatterCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="SCATTER")
  target_link_libraries(ScatterCheck PRIVATE juce::juce_audio_utils)
endif()
