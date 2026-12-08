# anybind

> Bind to any runtime, but never return `any`.

**anybind** is a modern, header-only C++ binding library for **every runtime that implements
[Node-API](https://nodejs.org/api/n-api.html)**: [Node.js](https://nodejs.org/),
[Electron](https://www.electronjs.org/), [Bun](https://bun.sh/), [Deno](https://deno.com/),
[React Native](https://reactnative.dev/) (via
[Node-API for Hermes](https://github.com/callstackincubator/react-native-node-api)),
[HarmonyOS ArkTS](https://developer.huawei.com/consumer/en/doc/harmonyos-guides/napi-introduction),
and embedded JS engines. It is inspired by [nanobind](https://github.com/wjakob/nanobind) and
[pybind11](https://github.com/pybind/pybind11), and it generates accurate TypeScript declarations
straight from your C++ signatures.

## Example

```cpp
#include <anybind/anybind.h>

int add(int a, int b) { return a + b; }

ANYBIND_MODULE(example, m) {
  m.def("add", &add);
  m.def("greet", [](const std::string& who) { return "hello, " + who; });
}
```

```cmake
cmake_minimum_required(VERSION 3.21)
project(example CXX)
execute_process(COMMAND node -p "require('anybind').cmakeModule"
                OUTPUT_VARIABLE ANYBIND_CMAKE OUTPUT_STRIP_TRAILING_WHITESPACE)
include(${ANYBIND_CMAKE})
anybind_add_module(example example.cpp)
anybind_generate_dts(example)   # writes build/example.d.ts during the build
```

```js
const m = require("./build/example.node");
m.add(1, 2); // 3
m.add("1", 2); // TypeError: add(): argument 1: expected number, got string
```

```ts
// build/example.d.ts
export function add(arg0: number, arg1: number): number;
export function greet(arg0: string): string;
```

`anybind_generate_dts` compiles the binding for the build host with a recording Node-API
implementation and runs its initialization, so no JS runtime is needed and the addon itself
can be cross-compiled (the generator then runs through `CMAKE_CROSSCOMPILING_EMULATOR`, or
comes from a host build of the project). To read the declarations from a built addon
instead, run `npx anybind-stubgen build/example.node example.d.ts`.

## Documentation

Full guides, type conversion reference, migration notes, and real-library examples are
available on the documentation site at
**[sentomk.github.io/anybind](https://sentomk.github.io/anybind/)**:

- **Getting started:**
  [Getting Started](https://sentomk.github.io/anybind/guide/getting-started) ·
  [CMake](https://sentomk.github.io/anybind/reference/cmake) ·
  [TypeScript Declarations](https://sentomk.github.io/anybind/guide/typescript)
- **Core bindings:**
  [Functions](https://sentomk.github.io/anybind/guide/functions) ·
  [Classes](https://sentomk.github.io/anybind/guide/classes) ·
  [Enums and Structs](https://sentomk.github.io/anybind/guide/enums-and-structs) ·
  [Ownership and Lifetime](https://sentomk.github.io/anybind/guide/ownership)
- **Data, async and errors:**
  [Type Conversions](https://sentomk.github.io/anybind/reference/types) ·
  [Binary Data](https://sentomk.github.io/anybind/guide/binary-data) ·
  [Async Work and Threads](https://sentomk.github.io/anybind/guide/async) ·
  [JavaScript Values and Callbacks](https://sentomk.github.io/anybind/guide/js-values) ·
  [Errors](https://sentomk.github.io/anybind/guide/errors)
- **Official packages (`@anybind/*`):**
  [Packages Overview](https://sentomk.github.io/anybind/packages/)
  ([`@anybind/quickjs`](https://sentomk.github.io/anybind/packages/quickjs),
  [`@anybind/lexbor`](https://sentomk.github.io/anybind/packages/lexbor),
  [`@anybind/zxing`](https://sentomk.github.io/anybind/packages/zxing))
- **Migration and examples:**
  [Migrating from `node-addon-api`](https://sentomk.github.io/anybind/migrating/node-addon-api) ·
  [Examples](https://sentomk.github.io/anybind/examples/)
  ([md4c](https://sentomk.github.io/anybind/examples/md4c),
  [RE2](https://sentomk.github.io/anybind/examples/re2),
  [zstd](https://sentomk.github.io/anybind/examples/zstd))

## Design goals

- **Any runtime.** Uses only the ABI-stable Node-API C interface. No V8 internals, no
  `node-addon-api` dependency.
- **Never `any`.** TypeScript declarations are generated from C++ types.
- **Small and fast to compile.** Header-only, C++17, minimal template bloat.
- **Modern C++.** Zero-copy typed arrays, thread-pool work returned as Promises, and
  C++20 coroutines ↔ Promises (planned).

## Roadmap

The features planned for **0.1.0**, the first release meant for real use, are in
place: classes, STL types, `bigint`, callbacks, zero-copy buffers, async work,
thread-safe callbacks and consistent error messages. The release waits on its criteria:
three real libraries bound, CI across runtimes, a comparison with `node-addon-api`,
documentation and an API review. See
[ROADMAP.md](ROADMAP.md) for the full plan.

## Development

From a fresh checkout, use the Node.js version in `.nvmrc` and its bundled npm
(with nvm, run `nvm install` and `nvm use`). With Python 3 available, run:

```sh
npm run setup:dev
```

Setup checks Node.js and npm, installs the pinned native tools in `.venv`, and
runs `npm ci`. Run it again after a tool version or dependency changes.
Activate `.venv` in your development shell with `. .venv/bin/activate` on
POSIX or `.venv\Scripts\Activate.ps1` in Windows PowerShell.
For Visual Studio 2026 with CMake 3.31, use a Developer PowerShell and set
`$env:CMAKE_GENERATOR = 'NMake Makefiles'` before configuring a fresh build.

```sh
npm test            # builds the test addons and runs the suite
npm run check:dts   # type-checks the build-time declarations
npm run lint        # checks formatting and lint rules with Biome
npm run check:format  # checks C/C++ formatting with the pinned clang-format
npm run format:cpp    # formats the C/C++ sources with it
```

Setup enables the repository's pre-commit hook for this clone. If a custom
hooks path or existing hooks are present, setup prints how to chain the check.
The hook runs Biome on staged JS, TS, JSON and YAML files and clang-format on
added or modified C++ lines. Fix reported issues and stage the intended changes.
The hook uses the tools installed by setup, including when committing from an
IDE. Rerun setup if you move Node.js. If you move the checkout, recreate its
virtual environment at the new path.

Format C++ sources with `npm run format:cpp`, which uses the pinned clang-format;
an editor's own clang-format may produce different output. CI checks every C/C++
file with the pinned version. To keep `git blame` past formatting-only commits, run
`git config blame.ignoreRevsFile .git-blame-ignore-revs`. The CI declaration job
builds and tests with the contributor toolchain. The platform matrix also tests
the CMake and C++ compilers supplied by the runners.

Addon consumers require CMake ≥ 3.21, a C++17 compiler (MSVC or clang-cl on
Windows), and Node.js ≥ 18. Node-API headers come from the
[`node-api-headers`](https://github.com/nodejs/node-api-headers) package, so no
Node.js source headers need to be installed.

## License

[MIT](LICENSE)
