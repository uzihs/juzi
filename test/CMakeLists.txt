enable_testing()

# All tests live in one executable: every target that links the juzi module compiles the
# JUCE sources again, so a single binary keeps build times reasonable.
add_executable(JuziTest
  source/main.cpp

  # Shared test infrastructure
  source/helpers/AllocationCounter.cpp
  source/helpers/AudioAnalysis.cpp
  source/helpers/SynthHarness.cpp
  source/helpers/UiDriver.cpp

  # DSP building blocks
  source/OscillatorTest.cpp
  source/LfoTest.cpp
  source/SynthVoiceTest.cpp

  # Parameters and presets
  source/ParametersTest.cpp
  source/PresetManagerTest.cpp
  source/FactoryPresetsTest.cpp

  # Processor behaviour
  source/PluginProcessorTest.cpp
  source/ProcessorLifecycleTest.cpp
  source/PluginProcessorTest.cpp
  source/ProcessorStateTest.cpp
  source/MidiHandlingTest.cpp
  source/RealtimeSafetyTest.cpp

  # Sound quality, correctness and artifacts
  source/SoundQualityTest.cpp
  source/EnvelopeTest.cpp
  source/FilterTest.cpp

  # Modulation, artifacts and render regression
  source/ModulationTest.cpp
  source/ArtifactTest.cpp
  source/RenderRegressionTest.cpp
  source/KnownIssuesTest.cpp

  # User interface
  source/EditorTest.cpp
  source/EditorBindingTest.cpp
  source/EditorInteractionTest.cpp
  source/EditorPresetBarTest.cpp
  source/DisplayComponentsTest.cpp
  source/VisualisationBufferTest.cpp
)

target_include_directories(JuziTest PRIVATE source)
target_compile_definitions(JuziTest PRIVATE
  JUZI_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

target_include_directories(JuziTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/.. # Add the directory containing juzi/juzi.h to include paths
    ${JUCE_SOURCE_DIR}/modules
)

target_link_libraries(JuziTest
  PRIVATE
    Juzi  # Link directly to the 'shared code' static library target instead of a juce module library
    GTest::gtest_main
)

target_compile_definitions(JuziTest PRIVATE
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  # Lets UI tests run the message loop (MessageManager::runDispatchLoopUntil).
  JUCE_MODAL_LOOPS_PERMITTED=1
)

include(GoogleTest)

if(CMAKE_GENERATOR STREQUAL Xcode)
  gtest_discover_tests(JuziTest DISCOVERY_TIMEOUT 60 DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 300)
else()
  gtest_discover_tests(JuziTest DISCOVERY_TIMEOUT 60 PROPERTIES TIMEOUT 300)
endif()

# # Run all tests as part of the regular build process.
# set(_ctest_config_args)
# if(CMAKE_CONFIGURATION_TYPES)
#   list(APPEND _ctest_config_args -C $<CONFIG>)
# endif()

# add_custom_target(RunAllTests ALL
#   COMMAND ${CMAKE_CTEST_COMMAND}
#           --verbose
#           --output-on-failure
#           ${_ctest_config_args}
#   WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
#   COMMENT "Running all tests with CTest"
#   VERBATIM
# )

# add_dependencies(RunAllTests JuziTest)
