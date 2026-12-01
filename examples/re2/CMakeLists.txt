cmake_minimum_required(VERSION 3.25)
project(anybind_re2 LANGUAGES CXX)

include(FetchContent)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/anybind.cmake")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# RE2 and abseil are linked into the addon, which is a shared library.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(ABSL_PROPAGATE_CXX_STD ON)
# RE2 always declares install rules, which need abseil's targets in an export set.
set(ABSL_ENABLE_INSTALL ON)
set(ABSL_BUILD_TESTING OFF)
set(BUILD_TESTING OFF)
set(RE2_BUILD_TESTING OFF)

# SYSTEM keeps warnings in their headers out of the binding's -Werror build.
FetchContent_Declare(
  absl
  URL https://github.com/abseil/abseil-cpp/archive/refs/tags/20240722.0.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM
  OVERRIDE_FIND_PACKAGE
)
FetchContent_Declare(
  re2
  URL https://github.com/google/re2/archive/refs/tags/2024-07-02.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM
)
FetchContent_MakeAvailable(absl re2)

anybind_add_module(re2_addon re2_binding.cpp)
set_target_properties(re2_addon PROPERTIES
  OUTPUT_NAME re2
  LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
)
target_link_libraries(re2_addon PRIVATE re2::re2)
anybind_generate_dts(re2_addon OUTPUT "${CMAKE_BINARY_DIR}/re2.d.ts")
target_compile_options(re2_addon PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>
)
