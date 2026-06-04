add_library(asmer_runtime STATIC
  src/asmer_cart.c
  src/asmer_cpu.c
  src/asmer_crc32.c
  src/asmer_runtime.c)

target_include_directories(asmer_runtime
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_features(asmer_runtime PUBLIC c_std_11)

if(MSVC)
  target_compile_options(asmer_runtime PRIVATE /W4)
else()
  target_compile_options(asmer_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ASMER_BUILD_TESTS)
  enable_testing()

  add_executable(asmer_runtime_tests
    tests/test_runtime.c)

  target_link_libraries(asmer_runtime_tests PRIVATE asmer_runtime)
  target_compile_features(asmer_runtime_tests PRIVATE c_std_11)

  add_test(NAME asmer_runtime_tests COMMAND asmer_runtime_tests)
endif()
