enable_testing()

add_executable(JuziTest
  source/PluginProcessorTest.cpp
  source/SynthVoiceTest.cpp
)

target_link_libraries(JuziTest
  PRIVATE
    juzi_ns::juzi
    GTest::gtest_main
)

target_compile_definitions(JuziTest PRIVATE
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
)

include(GoogleTest)

if(CMAKE_GENERATOR STREQUAL Xcode)
  gtest_discover_tests(JuziTest DISCOVERY_TIMEOUT 60 DISCOVERY_MODE PRE_TEST)
else()
  gtest_discover_tests(JuziTest)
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
