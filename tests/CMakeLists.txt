foreach(addon test_basic test_defaults test_bad_default test_ts test_registry test_classes test_ownership test_enums test_handles test_stl test_bigint test_struct test_callbacks test_overloads test_docs test_conversions test_binary test_async test_tsfn test_stubgen_unsupported test_stubgen_unbound)
  anybind_add_module(${addon} ${addon}.cpp)
  # The generator expression keeps multi-config generators (Visual Studio)
  # from appending a per-configuration subdirectory.
  set_target_properties(${addon} PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests>")
  target_compile_options(${addon} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>)
endforeach()

# Build-time .d.ts for every addon whose initialization succeeds; the suite
# checks they match `__anybind_dts__` at run time.
foreach(addon test_basic test_defaults test_ts test_registry test_classes test_ownership test_enums test_handles test_stl test_bigint test_struct test_callbacks test_overloads test_docs test_conversions test_binary test_async test_tsfn)
  anybind_generate_dts(${addon} OUTPUT "${CMAKE_BINARY_DIR}/tests/${addon}.d.ts")
  set_target_properties(${addon}_stubgen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests/stubgen>")
endforeach()

# Addon compiled with ANYBIND_NO_RUNTIME_DTS=1 via STRIP_RUNTIME_DTS while its
# build-time stubgen still emits the full `.d.ts`.
anybind_add_module(test_no_dts test_no_dts.cpp)
set_target_properties(test_no_dts PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests>")
target_compile_options(test_no_dts PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>)
anybind_generate_dts(test_no_dts
  OUTPUT "${CMAKE_BINARY_DIR}/tests/test_no_dts.d.ts"
  STRIP_RUNTIME_DTS)
set_target_properties(test_no_dts_stubgen PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests/stubgen>")

# Keep the stubgen runtime itself (recorder.cpp, main.cpp, generated fallbacks)
# warning-free under the same strict flags as the test addons.
target_compile_options(anybind_stubgen_runtime PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>)

# Stub generators whose run must fail: the suite runs them and checks the error.
foreach(addon test_bad_default test_stubgen_unsupported test_stubgen_unbound)
  anybind_add_stubgen(${addon})
  set_target_properties(${addon}_stubgen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests/stubgen>")
endforeach()

# Code that must be rejected at compile time. Excluded from the default build:
# tests/compile_fail.test.mjs builds each target and expects cases 1..30 to fail
# and case 0 (the same bindings with owning types) to succeed.
foreach(case RANGE 0 30)
  anybind_add_module(compile_fail_${case} compile_fail.cpp)
  set_target_properties(compile_fail_${case} PROPERTIES
    EXCLUDE_FROM_ALL ON
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/tests/compile_fail>")
  target_compile_definitions(compile_fail_${case} PRIVATE ANYBIND_CF_CASE=${case})
  target_compile_options(compile_fail_${case} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>)
endforeach()
