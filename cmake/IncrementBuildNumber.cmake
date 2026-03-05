# IncrementBuildNumber.cmake
# Called at build time via add_custom_command.
# Reads BUILD_NUMBER_FILE, increments the value, writes it back,
# then configures VERSION_HEADER_IN → VERSION_HEADER_OUT.

file(READ "${BUILD_NUMBER_FILE}" BUILD_NUMBER)
string(STRIP "${BUILD_NUMBER}" BUILD_NUMBER)
math(EXPR BUILD_NUMBER "${BUILD_NUMBER} + 1")
file(WRITE "${BUILD_NUMBER_FILE}" "${BUILD_NUMBER}\n")

include("${VERSION_CMAKE_FILE}")

message(STATUS "Juzi version: ${JUZI_VERSION} (build ${BUILD_NUMBER})")

configure_file("${VERSION_HEADER_IN}" "${VERSION_HEADER_OUT}" @ONLY)
