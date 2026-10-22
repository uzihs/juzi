cmake_minimum_required(VERSION 3.25 FATAL_ERROR)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
  set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures to build")

  set(_JUZI_ARM64_RUNTIME_PATH "(^|[ \t])-L/opt/homebrew/opt/llvm@18/lib([ \t]|$)")
    foreach(_JUZI_LINKER_TYPE EXE MODULE SHARED)
      set(_JUZI_LINKER_FLAGS "CMAKE_${_JUZI_LINKER_TYPE}_LINKER_FLAGS")
      if("${${_JUZI_LINKER_FLAGS}}" MATCHES "${_JUZI_ARM64_RUNTIME_PATH}")
        string(REGEX REPLACE "${_JUZI_ARM64_RUNTIME_PATH}" "\\1\\2"
          _JUZI_CLEAN_LINKER_FLAGS "${${_JUZI_LINKER_FLAGS}}")
        set(${_JUZI_LINKER_FLAGS} "${_JUZI_CLEAN_LINKER_FLAGS}" CACHE STRING "Linker flags" FORCE)
        message(STATUS "Removed Homebrew LLVM runtime override from ${_JUZI_LINKER_FLAGS}")
      endif()
    endforeach()
    if("$ENV{LDFLAGS}" MATCHES "${_JUZI_ARM64_RUNTIME_PATH}")
      string(REGEX REPLACE "${_JUZI_ARM64_RUNTIME_PATH}" "\\1\\2"
        _JUZI_CLEAN_LINKER_FLAGS "$ENV{LDFLAGS}")
      set(ENV{LDFLAGS} "${_JUZI_CLEAN_LINKER_FLAGS}")
    endif()
endif()

include(cmake/Version.cmake)
project(Juzi VERSION ${JUZI_VERSION})

if(APPLE AND CMAKE_RANLIB STREQUAL "/usr/bin/ranlib")
  # JUCE can generate a few intentionally empty objects; suppress ranlib noise for these.
  set(CMAKE_C_ARCHIVE_FINISH   "<CMAKE_RANLIB> -no_warning_for_no_symbols <TARGET>")
  set(CMAKE_CXX_ARCHIVE_FINISH "<CMAKE_RANLIB> -no_warning_for_no_symbols <TARGET>")
endif()

if(PROJECT_IS_TOP_LEVEL)
  if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
  endif()
endif()

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs)

# --- Version / build-number generation ---
set(BUILD_NUMBER_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildNumber.txt")
set(VERSION_HEADER_OUT "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h")

# Generate an initial Version.h at configure time so the header always exists.
file(READ "${BUILD_NUMBER_FILE}" _INITIAL_BUILD_NUMBER)
string(STRIP "${_INITIAL_BUILD_NUMBER}" BUILD_NUMBER)
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.h.in"
  "${VERSION_HEADER_OUT}"
  @ONLY
)

include(cmake/cpm.cmake)

CPMAddPackage(
  NAME JUCE
  GIT_TAG 9.0.0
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

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  include(CheckCXXCompilerFlag)
  check_cxx_compiler_flag("-Wcharacter-conversion" JUZI_HAS_CHARACTER_CONVERSION_WARNING)
  if(JUZI_HAS_CHARACTER_CONVERSION_WARNING)
    target_compile_options(gtest PRIVATE -Wno-character-conversion)
  endif()
endif()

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
  ICON_BIG              "${CMAKE_CURRENT_SOURCE_DIR}/resources/juzi-icon.png"
  COPY_PLUGIN_AFTER_BUILD TRUE
)

# Add source files directly to the plugin target (direct approach)
target_sources(Juzi
  PRIVATE
    juzi/source/Parameters.cpp
    juzi/source/PluginEditor.cpp
    juzi/source/PluginProcessor.cpp
    juzi/source/PresetManager.cpp
    juzi/source/SynthVoice.cpp
    # Add header files for project visibility in IDE
    juzi/include/AdsrDisplay.h
    juzi/include/JuziLookAndFeel.h
    juzi/include/Lfo.h
    juzi/include/Oscillator.h
    juzi/include/Parameters.h
    juzi/include/PluginEditor.h
    juzi/include/PluginProcessor.h
    juzi/include/PresetManager.h
    juzi/include/SynthSound.h
    juzi/include/SynthVoice.h
    juzi/include/WaveformDisplay.h
    juzi/include/juzi_consts.h
)

target_compile_definitions(Juzi PRIVATE
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
)

# Factory presets embedded as binary resources. Add new *.juzipreset files
# here to ship them with the plugin.
juce_add_binary_data(JuziPresetData
  HEADER_NAME PresetData.h
  NAMESPACE   PresetData
  SOURCES
    "juzi/presets/Init.juzipreset"
    "juzi/presets/Pluck.juzipreset"
    "juzi/presets/Saw Pad.juzipreset"
    "juzi/presets/Wobble Bass.juzipreset"
    "juzi/presets/Noise Sweep.juzipreset"
    "juzi/presets/Dual Lead.juzipreset"
)

# --- Auto-increment build number on every build ---
add_custom_target(IncrementBuildNumber ALL
  COMMAND ${CMAKE_COMMAND}
    -DBUILD_NUMBER_FILE=${BUILD_NUMBER_FILE}
    -DVERSION_CMAKE_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake
    -DVERSION_HEADER_IN=${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.h.in
    -DVERSION_HEADER_OUT=${VERSION_HEADER_OUT}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/IncrementBuildNumber.cmake
  COMMENT "Incrementing build number..."
)
add_dependencies(Juzi IncrementBuildNumber)

# Set include directories for the plugin target
target_include_directories(Juzi PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/juzi/include"
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

# Link against JUCE modules needed for the plugin
target_link_libraries(Juzi
  PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_dsp
    JuziPresetData
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    # GCC otherwise runs the LTO link serially and warns about it; must follow JUCE's -flto.
    "$<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU>>:-flto=auto>"
    juce::juce_recommended_warning_flags
)

include(cmake/QualityChecks.cmake)

enable_testing()
add_subdirectory(test)
