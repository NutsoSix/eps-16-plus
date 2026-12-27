# EPS-16 PLUS - source build (VST3 + standalone). GNU AGPLv3, see LICENSE.
# Needs JUCE 9.0.1 in _tools/JUCE, see BUILD.md.
cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(EPS16Plus VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(EPS16_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/_tools/JUCE" CACHE PATH "JUCE source folder")
if(NOT EXISTS "${EPS16_JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${EPS16_JUCE_DIR}. See BUILD.md.")
endif()
add_subdirectory("${EPS16_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
add_subdirectory(plugins/EPS16Plus)
