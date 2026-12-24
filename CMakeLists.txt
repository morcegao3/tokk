cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
# static runtime on Windows, so the plugin needs no extra Microsoft installers
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(Tokk VERSION 0.2.2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_SOURCE_DIR_LOCAL "" CACHE PATH "Use a local JUCE instead of downloading it")
if(JUCE_SOURCE_DIR_LOCAL)
  add_subdirectory("${JUCE_SOURCE_DIR_LOCAL}" juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Tokk
  PRODUCT_NAME "Tokk"
  COMPANY_NAME "Tokk"
  BUNDLE_ID com.tokk.kick
  PLUGIN_MANUFACTURER_CODE Tokk
  PLUGIN_CODE Tkk1
  FORMATS VST3
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Sampler
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(TokkData SOURCES Assets/Barlow-Medium.ttf Assets/Barlow-SemiBold.ttf Assets/Logo.png)
target_sources(Tokk PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(Tokk PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(UNIX AND NOT APPLE)
  target_compile_definitions(Tokk PUBLIC JUCE_ALSA=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0)
endif()
target_link_libraries(Tokk PRIVATE TokkData juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(TOKK_TESTS "Build the test program" OFF)
if(TOKK_TESTS)
  juce_add_console_app(TokkTest PRODUCT_NAME "TokkTest")
  target_sources(TokkTest PRIVATE Tests/Test.cpp Source/Processor.cpp Source/Editor.cpp)
  target_include_directories(TokkTest PRIVATE Source)
  target_compile_definitions(TokkTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_VersionString="0.2.2"
    JucePlugin_Name="Tokk" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
  target_link_libraries(TokkTest PRIVATE TokkData juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
