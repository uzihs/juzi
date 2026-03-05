enable_testing()

add_executable(JuziTest source/SynthVoiceTest.cpp)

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
