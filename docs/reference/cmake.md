# CMake

anybind integrates directly with CMake (3.21 or later) without node-gyp or cmake-js.

## Including anybind

::: code-group

```cmake [From npm (recommended)]
execute_process(
  COMMAND node -p "require('anybind').cmakeModule"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE ANYBIND_CMAKE
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
include(${ANYBIND_CMAKE})
```

```cmake [Submodule / FetchContent]
include(path/to/anybind/cmake/anybind.cmake)
# or: add_subdirectory(path/to/anybind)
```

:::

## Functions and targets

### `anybind_add_module(<name> <sources>...)`

Creates a CMake `MODULE` library target `<name>` that compiles to `<name>.node`:

- Links `PRIVATE anybind::anybind` (C++17, anybind headers, Node-API headers).
- Sets `PREFIX ""`, `SUFFIX ".node"`, `CXX_VISIBILITY_PRESET hidden`, and
  `VISIBILITY_INLINES_HIDDEN ON`.
- On macOS, adds `-undefined dynamic_lookup` so Node-API symbols resolve from the host
  process at load time.
- On Windows (MSVC or `clang-cl`), generates a `node_api.lib` import library from
  `ANYBIND_NODE_API_DEF`, adds `/DELAYLOAD:node.exe`, and compiles
  `cmake/win_delay_load_hook.cc` so the addon resolves Node-API symbols from whichever
  host process loads it (`node.exe`, `electron.exe`, `bun.exe`, `deno.exe`).

```cmake
anybind_add_module(my_addon src/binding.cpp)
target_link_libraries(my_addon PRIVATE my_cpp_lib)
```

For multi-config generators such as Visual Studio, set `LIBRARY_OUTPUT_DIRECTORY` with a
generator expression if you want a fixed output path without a per-config subdirectory:

```cmake
set_target_properties(my_addon PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
)
```

### `anybind_generate_dts(<target> [OUTPUT <file>] [STRIP_RUNTIME_DTS])`

Generates TypeScript declarations at build time without loading the `.node` addon:

- Calls `anybind_add_stubgen(<target>)` to build a host executable `<target>_stubgen`
  linked against a recording Node-API implementation (`anybind_stubgen_runtime`).
- Runs `<target>_stubgen` during the build and writes `<file>` (defaults to
  `${CMAKE_CURRENT_BINARY_DIR}/<target>.d.ts`).
- Registers an `ALL` target `<target>_dts` so `cmake --build` keeps the `.d.ts` up to
  date automatically.
- **`STRIP_RUNTIME_DTS`:** optional flag that compiles `<target>` with
  `ANYBIND_NO_RUNTIME_DTS=1`, omitting runtime declaration generation and the hidden
  `__anybind_dts__` export from the `.node` binary to reduce compile time and binary size,
  while `<target>_stubgen` still builds with runtime DTS enabled to emit `<file>`.
- **Call order:** `anybind_add_stubgen` reads `<target>`'s sources, include directories,
  compile definitions, compile options and linked libraries when invoked, so call
  `anybind_generate_dts` **after** `target_link_libraries` and `target_sources`.
- **Cross-compilation:** when `CMAKE_CROSSCOMPILING` is true and
  `CMAKE_CROSSCOMPILING_EMULATOR` is unset, generation is skipped with a status message;
  produce the `.d.ts` from a host build of the same project (`STRIP_RUNTIME_DTS` still
  applies to `<target>`).

### `anybind_add_stubgen(<target>)`

Creates only the `<target>_stubgen` executable without adding a custom build command.
Useful when you want to run `<target>_stubgen [output.d.ts]` manually.

### Interface targets

| Target | Provides |
| --- | --- |
| `anybind::anybind` | Include paths, `cxx_std_17`, and Windows delay-load import library. |
| `anybind::headers` | Include paths and `cxx_std_17` only (used by stubgen or custom link setups). |

## Cache variables

| Variable | Description |
| --- | --- |
| `ANYBIND_NODE_API_INCLUDE_DIR` | Directory containing `node_api.h`. Auto-detected from `node-api-headers`, falling back to `include/node` next to `node`. |
| `ANYBIND_NODE_API_DEF` | Windows `.def` file listing Node-API exports. Auto-detected from `node-api-headers`. |
| `ANYBIND_NODE_EXECUTABLE` | Path to `node`, used at configure time to locate `node-api-headers` and generate stubgen fallbacks. |

## Programmatic JS exports

The `anybind` npm package exports paths for custom build scripts:

```js
const anybind = require("anybind");
anybind.include; // directory containing anybind/anybind.h
anybind.cmakeModule; // path to cmake/anybind.cmake
anybind.version; // package version string
```

## Symbol visibility tip

When linking a static C/C++ library into an addon, keep its symbols hidden
(`C_VISIBILITY_PRESET hidden`, `CXX_VISIBILITY_PRESET hidden`, `POSITION_INDEPENDENT_CODE ON`).
Node.js exports several bundled libraries (such as zlib, OpenSSL, nghttp2 and zstd in
Node 22.15+). On Linux, default symbol visibility can cause your addon's calls to bind to
Node.js's copy of the library instead of your own, mixing incompatible builds or
allocators. See `examples/zstd/CMakeLists.txt` for a concrete example.
