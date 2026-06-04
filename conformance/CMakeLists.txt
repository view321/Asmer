add_executable(asmer-conformance
  src/main.c)

target_link_libraries(asmer-conformance PRIVATE asmer_runtime asmer_tools)
target_compile_features(asmer-conformance PRIVATE c_std_11)

if(MSVC)
  target_compile_options(asmer-conformance PRIVATE /W4)
else()
  target_compile_options(asmer-conformance PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ASMER_BUILD_TESTS)
  add_test(NAME asmer_conformance_report COMMAND asmer-conformance)
endif()
