cmake_minimum_required(VERSION 3.20)

project(AsmerBase
  VERSION 0.2.0
  LANGUAGES C)

option(ASMER_BUILD_TESTS "Build Asmer unit tests" ON)

if(ASMER_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(runtime)
add_subdirectory(tools)
add_subdirectory(conformance)
