option(JUZI_ENABLE_CLANG_TIDY "Add the project-only juzi_clang_tidy target" OFF)
option(JUZI_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(JUZI_ENABLE_COVERAGE "Instrument for Clang source-based code coverage (see scripts/coverage.sh)" OFF)

if(JUZI_ENABLE_CLANG_TIDY)
  if(NOT CMAKE_EXPORT_COMPILE_COMMANDS)
    message(FATAL_ERROR "JUZI_ENABLE_CLANG_TIDY requires CMAKE_EXPORT_COMPILE_COMMANDS=ON")
  endif()
  find_program(JUZI_CLANG_TIDY NAMES clang-tidy-18 REQUIRED)
  # The JUCE module amalgamates all production sources in juzi.cpp. Do not analyse
  # JUCE's own translation units, plugin wrappers, or generated binary resources.
  add_custom_target(juzi_clang_tidy
    COMMAND "${JUZI_CLANG_TIDY}"
      "${PROJECT_SOURCE_DIR}/juzi/juzi.cpp"
      "-p=${PROJECT_BINARY_DIR}"
      "--header-filter=^${PROJECT_SOURCE_DIR}/juzi/(include|source)/.*"
      # Omit the counts of diagnostics filtered out of JUCE and system headers.
      "--quiet"
    DEPENDS Juzi
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    VERBATIM
  )
endif()

if(JUZI_ENABLE_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU" OR WIN32)
    message(FATAL_ERROR "JUZI_ENABLE_SANITIZERS requires GCC or Clang on Linux/macOS")
  endif()
  target_compile_options(juzi INTERFACE
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all
  )
  target_link_options(juzi INTERFACE -fsanitize=address,undefined -fno-sanitize-recover=all)
endif()

if(JUZI_ENABLE_COVERAGE)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR WIN32)
    message(FATAL_ERROR "JUZI_ENABLE_COVERAGE requires Clang on Linux/macOS")
  endif()
  if(JUZI_ENABLE_SANITIZERS)
    # The allocation-counting tests skip themselves under ASan, which would under-report coverage.
    message(FATAL_ERROR "JUZI_ENABLE_COVERAGE cannot be combined with JUZI_ENABLE_SANITIZERS")
  endif()
  target_compile_options(juzi INTERFACE -fprofile-instr-generate -fcoverage-mapping)
  target_link_options(juzi INTERFACE -fprofile-instr-generate)
endif()
