cmake_minimum_required(VERSION 3.22)

# Keep one source of truth for the JUCE target and the DSP/music core. The Android
# Gradle project supplies the NDK toolchain, while the repository CMake file supplies
# the application sources and third-party libraries.
project(LiveBandAndroid LANGUAGES C CXX)

set(LB_BUILD_APP ON CACHE BOOL "" FORCE)
set(LB_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../.. ${CMAKE_CURRENT_BINARY_DIR}/liveband)
