add_library(asmer_tools STATIC
  src/aasm.c
  src/asc.c
  src/mira.c
  src/packer.c
  src/shade.c)

target_include_directories(asmer_tools
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(asmer_tools PUBLIC asmer_runtime)
target_compile_features(asmer_tools PUBLIC c_std_11)

if(MSVC)
  target_compile_options(asmer_tools PRIVATE /W4)
else()
  target_compile_options(asmer_tools PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(asmer-aasm aasm/main.c)
target_link_libraries(asmer-aasm PRIVATE asmer_tools)
target_compile_features(asmer-aasm PRIVATE c_std_11)

add_executable(asmer-pack packer/main.c)
target_link_libraries(asmer-pack PRIVATE asmer_tools)
target_compile_features(asmer-pack PRIVATE c_std_11)

add_executable(asmer-asc asc/main.c)
target_link_libraries(asmer-asc PRIVATE asmer_tools)
target_compile_features(asmer-asc PRIVATE c_std_11)

add_executable(asmer-mira mira/main.c)
target_link_libraries(asmer-mira PRIVATE asmer_tools)
target_compile_features(asmer-mira PRIVATE c_std_11)

add_executable(asmer-shade shade/main.c)
target_link_libraries(asmer-shade PRIVATE asmer_tools)
target_compile_features(asmer-shade PRIVATE c_std_11)

add_executable(asmer-os os/main.c)
target_link_libraries(asmer-os PRIVATE asmer_tools asmer_runtime)
target_compile_features(asmer-os PRIVATE c_std_11)

if(ASMER_BUILD_TESTS)
  add_executable(asmer_toolchain_tests
    tests/test_toolchain.c)

  target_link_libraries(asmer_toolchain_tests PRIVATE asmer_tools)
  target_compile_features(asmer_toolchain_tests PRIVATE c_std_11)

  add_test(NAME asmer_toolchain_tests COMMAND asmer_toolchain_tests)
endif()
