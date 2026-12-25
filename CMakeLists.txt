cmake_minimum_required(VERSION 3.22)
set(PLUGIN_VERSION "4.0.0" CACHE STRING "Plugin version, set by the build so every download is numbered")
project(ShiverMill VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no VC++ redistributable needed
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(SM_COPY_AFTER_BUILD "Copy the built plugin into your plugin folder" OFF)
option(SM_BUILD_TESTS "Build the host/UI test program" OFF)
set(JUCE_PATH "" CACHE PATH "Optional local JUCE checkout (otherwise JUCE 8.0.15 is downloaded)")

if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

if(APPLE)
  set(SM_FORMATS VST3 AU Standalone)
elseif(WIN32)
  set(SM_FORMATS VST3 Standalone)
else()
  set(SM_FORMATS VST3)
endif()

juce_add_plugin(ShiverMill
  PRODUCT_NAME "ShiverMill"
  COMPANY_NAME "Personal"
  BUNDLE_ID "com.personal.shivermill"
  PLUGIN_MANUFACTURER_CODE Prsn
  PLUGIN_CODE Shvm
  FORMATS ${SM_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD ${SM_COPY_AFTER_BUILD})

target_sources(ShiverMill PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

set(SM_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
if(UNIX AND NOT APPLE)
  list(APPEND SM_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()
target_compile_definitions(ShiverMill PUBLIC ${SM_DEFS})

target_link_libraries(ShiverMill
  PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(NOT WIN32)   # link-time optimisation stays off on Windows while the FL Studio click crash is being chased
  target_link_libraries(ShiverMill PUBLIC juce::juce_recommended_lto_flags)
endif()
if(NOT (UNIX AND NOT APPLE))
  target_link_libraries(ShiverMill PRIVATE juce::juce_audio_utils)
endif()

if(SM_BUILD_TESTS)
  juce_add_console_app(host_test PRODUCT_NAME "host_test")
  target_sources(host_test PRIVATE tests/host_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_compile_definitions(host_test PRIVATE ${SM_DEFS} JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(host_test PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
                                          juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

  if(UNIX AND NOT APPLE)
    juce_add_console_app(click_test PRODUCT_NAME "click_test")
    target_sources(click_test PRIVATE tests/click_test.cpp tests/x11_atoms.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(click_test PRIVATE ${SM_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(click_test PRIVATE X11 juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
                                             juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  endif()
endif()
