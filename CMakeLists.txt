cmake_minimum_required(VERSION 3.25 FATAL_ERROR)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)

project(Juzi VERSION 0.1.0)

if(PROJECT_IS_TOP_LEVEL)
  if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
  endif()
endif()

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs)

include(cmake/cpm.cmake)

CPMAddPackage(
  NAME JUCE
  GIT_TAG 8.0.6
  GITHUB_REPOSITORY juce-framework/JUCE
  SOURCE_DIR ${LIB_DIR}/juce
)

CPMAddPackage(
  NAME GOOGLETEST
  GITHUB_REPOSITORY google/googletest
  VERSION 1.17.0
  SOURCE_DIR ${LIB_DIR}/googletest
  OPTIONS "INSTALL_GTEST OFF" "gtest_force_shared_crt ON"
)

include(cmake/CompilerWarnings.cmake)

juce_add_plugin(Juzi
  COMPANY_NAME          "JuziAudio"
  IS_SYNTH              TRUE
  NEEDS_MIDI_INPUT      TRUE
  NEEDS_MIDI_OUTPUT     FALSE
  PLUGIN_MANUFACTURER_CODE Juza
  PLUGIN_CODE           Juzi
  FORMATS               AU Standalone VST3
  PRODUCT_NAME          "Juzi"
  COPY_PLUGIN_AFTER_BUILD FALSE
)

target_compile_definitions(Juzi PRIVATE
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
)

juce_add_module(juzi ALIAS_NAMESPACE juzi_ns)

target_compile_options(juzi INTERFACE "${PROJECT_WARNINGS_CXX}")

target_link_libraries(Juzi
  PRIVATE
    juzi_ns::juzi
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

enable_testing()
add_subdirectory(test)
