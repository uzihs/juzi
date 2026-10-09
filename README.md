# Juzi
Synth project, developed with Juce Framework (and the help of Gen AI)

## Building the project:
cmake --preset default          # configure (downloads JUCE + GoogleTest via CPM)
(for release build: cmake --preset release)
cmake --build --preset default  # compile


## Build and Run tests:
cmake --build build --target JuziTest   # doesn't bump cmake/BuildNumber.txt
build/test/JuziTest --gtest_filter='Preset*'


Build all, without tests: cmake --build build --target Juzi_All --parallel
Build only standalone: cmake --build build --target Juzi_Standalone --parallel



