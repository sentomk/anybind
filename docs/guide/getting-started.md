# Getting Started

This page builds a small addon from scratch, loads it in several runtimes and generates
its TypeScript declarations.

## Requirements

| Tool | Version |
| --- | --- |
| Node.js | 18 or later (used by the build to locate the Node-API headers) |
| CMake | 3.21 or later |
| C++ compiler | C++17: GCC, Clang, AppleClang, or MSVC / clang-cl on Windows |

The Node-API headers come from the [`node-api-headers`](https://github.com/nodejs/node-api-headers)
package, which anybind depends on, so no Node.js source headers need to be installed.
anybind builds with CMake; node-gyp and cmake-js are not used.

## Install

anybind is distributed as an npm package that contains the headers and the CMake module.

```sh
npm install --save-dev anybind
```

::: info Before the first release
Until anybind is published to npm, install it from GitHub instead:
`npm install --save-dev github:sentomk/anybind`.
:::

## Write the binding

Create `example.cpp`. `ANYBIND_MODULE(name, m)` defines the addon's entry point, and
each `m.def` exports one function:

```cpp
#include <anybind/anybind.h>

#include <string>

int add(int a, int b) { return a + b; }

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;  // for "name"_a
  m.def("add", &add, "a"_a, "b"_a = 1);
  m.def("greet", [](const std::string& who) { return "hello, " + who; }, "who"_a);
}
```

`"a"_a` names a parameter, for error messages and the generated declarations, and
`"b"_a = 1` gives it a default value. Names are optional: without them, parameters are
called `arg0`, `arg1` and so on.

## Build it

Create `CMakeLists.txt` next to it:

```cmake
cmake_minimum_required(VERSION 3.21)
project(example CXX)

# Locate anybind's CMake module through Node.js module resolution.
execute_process(COMMAND node -p "require('anybind').cmakeModule"
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE ANYBIND_CMAKE OUTPUT_STRIP_TRAILING_WHITESPACE
                COMMAND_ERROR_IS_FATAL ANY)
include(${ANYBIND_CMAKE})

anybind_add_module(example example.cpp)   # builds example.node
anybind_generate_dts(example)             # writes build/example.d.ts
```

Then configure and build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The addon is `build/example.node`. With a multi-config generator such as Visual Studio
it is placed in a per-configuration directory (`build/Release/example.node`) unless you
set `LIBRARY_OUTPUT_DIRECTORY`; see [CMake](../reference/cmake.md).

## Load it

::: code-group

```js [Node.js / Electron]
const m = require("./build/example.node");
console.log(m.add(1, 2)); // 3
console.log(m.greet("anybind")); // "hello, anybind"
```

```js [ES modules / Bun / Deno]
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const m = require("./build/example.node");
console.log(m.add(41)); // 42
```

:::

Deno needs `--allow-ffi` (or `-A`) to load native addons.

The same binary loads in every runtime: it links only against the Node-API C
interface. On Windows the host executable is delay-loaded, so the addon also loads in
`electron.exe`, `bun.exe` and other processes that export Node-API.

## Use the declarations

`anybind_generate_dts` compiled the binding a second time, for the build host, with a
recording Node-API implementation, and ran its initialization to write `example.d.ts`:

```ts
export function add(a: number, b?: number): number;
export function greet(who: string): string;
```

No JS runtime is needed for this step, so it works when the addon itself is
cross-compiled; see [TypeScript Declarations](typescript.md). Add the file next to the
addon, or reference it from a hand-written wrapper module.

## Arguments are checked

Calls from JavaScript are converted and checked against the C++ signature. A wrong call
raises a `TypeError` that names the function, the argument and what was received:

```js
m.add(1.5);
// TypeError: add(): argument 1 (a): expected an integer from -2147483648 to 2147483647, got 1.5
m.add();
// TypeError: add(): expected at least 1 argument, got 0
```

As in JavaScript, extra arguments are ignored. See [Errors](errors.md) for the full
format.

## Next steps

- [Functions](functions.md): parameters, defaults, overloads and doc comments.
- [Classes](classes.md): exporting C++ classes with constructors, methods and properties.
- [Type Conversions](../reference/types.md): what every C++ type becomes in JavaScript.
- [Examples](../examples/index.md): complete bindings for md4c, RE2 and zstd.
