cmake_minimum_required(VERSION 3.21)
project(anybind_zstd LANGUAGES C CXX)

include(FetchContent)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/anybind.cmake")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FetchContent_Declare(
  zstd
  URL https://github.com/facebook/zstd/releases/download/v1.5.6/zstd-1.5.6.tar.gz
  URL_HASH SHA256=8c29e06cf42aacc1eafc4077ae2ec6c6fcb96a626157e0593d5e82a34fd403c1
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  # Skip zstd's own build/cmake: compile the library sources directly instead.
  SOURCE_SUBDIR _skip_cmake
)
FetchContent_MakeAvailable(zstd)

# Single-threaded libzstd with the dictionary builder, as a hidden PIC static lib.
# ZSTD_DISABLE_ASM drops the x86-64 Huffman decoder written in GNU assembly, which
# MSVC cannot build; the C fallback is used on every platform instead.
file(GLOB zstd_sources CONFIGURE_DEPENDS
  "${zstd_SOURCE_DIR}/lib/common/*.c"
  "${zstd_SOURCE_DIR}/lib/compress/*.c"
  "${zstd_SOURCE_DIR}/lib/decompress/*.c"
  "${zstd_SOURCE_DIR}/lib/dictBuilder/*.c"
)
add_library(zstd_core STATIC ${zstd_sources})
# zstd's headers mark its API visibility("default"), which overrides the hidden preset.
# Node.js 22.15+ exports its own zstd, and on Linux the addon's calls would then bind to
# that copy at load time, mixing two allocators. Empty macros keep zstd inside the addon.
target_compile_definitions(zstd_core PUBLIC
  ZSTD_DISABLE_ASM
  ZSTDLIB_VISIBLE=
  ZSTDERRORLIB_VISIBLE=
  ZDICTLIB_VISIBLE=
)
# SYSTEM keeps warnings in zstd's headers out of the binding's -Werror build.
target_include_directories(zstd_core SYSTEM PUBLIC "${zstd_SOURCE_DIR}/lib")
set_target_properties(zstd_core PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  C_VISIBILITY_PRESET hidden
)

anybind_add_module(zstd_addon zstd_binding.cpp)
set_target_properties(zstd_addon PROPERTIES
  OUTPUT_NAME zstd
  LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
)
target_link_libraries(zstd_addon PRIVATE zstd_core)
anybind_generate_dts(zstd_addon OUTPUT "${CMAKE_BINARY_DIR}/zstd.d.ts")
target_compile_options(zstd_addon PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /utf-8>
)
