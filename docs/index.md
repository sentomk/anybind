---
layout: home

hero:
  name: anybind
  text: Bind to any runtime, but never return any.
  tagline: Header-only C++17 bindings for Node.js, Electron, Bun and Deno — with TypeScript declarations generated straight from your C++ signatures.
  actions:
    - theme: brand
      text: Get Started
      link: /guide/getting-started
    - theme: alt
      text: Type Conversions
      link: /reference/types
    - theme: alt
      text: GitHub
      link: https://github.com/sentomk/anybind
---

<div class="ab-home-content vp-doc">

## Thirty seconds of anybind

::: code-group

```cpp [example.cpp]
#include <anybind/anybind.h>

int add(int a, int b) { return a + b; }

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;
  m.def("add", &add, "a"_a, "b"_a = 1);
  m.def("greet", [](const std::string& who) { return "hello, " + who; }, "who"_a);
}
```

```cmake [CMakeLists.txt]
cmake_minimum_required(VERSION 3.21)
project(example CXX)
execute_process(COMMAND node -p "require('anybind').cmakeModule"
                OUTPUT_VARIABLE ANYBIND_CMAKE OUTPUT_STRIP_TRAILING_WHITESPACE)
include(${ANYBIND_CMAKE})
anybind_add_module(example example.cpp)
anybind_generate_dts(example)   # writes build/example.d.ts during the build
```

```js [example.js]
const m = require("./build/example.node");
m.add(1, 2); // 3
m.add(41); // 42
m.add(1.5);
// TypeError: add(): argument 1 (a): expected an integer from -2147483648 to 2147483647, got 1.5
```

```ts [build/example.d.ts]
export function add(a: number, b?: number): number;
export function greet(who: string): string;
```

:::

## Design

- **No hand-written glue.** Arguments are converted and checked directly from C++ signatures — no `CallbackInfo`, no manual `napi_value` juggling, and `TypeError` messages name the callee, argument path and received value.
- **TypeScript that is never `any`.** Declarations for functions, overloads, classes, enums, structs and JSDoc are generated at build time without loading the addon, so cross-compilation works too.
- **One binary, every runtime.** Uses only the ABI-stable Node-API C interface — no V8 internals and no `node-addon-api`. The same `.node` binary loads in Node.js, Electron, Bun and Deno.
- **Modern C++ end to end.** STL containers, `std::optional`, `std::variant`, smart-pointer ownership, zero-copy typed arrays, `bigint`, thread-pool `Promise`s and thread-safe callbacks.

## Where to go next

| If you want to… | Read |
| --- | --- |
| Build your first addon | [Getting Started](/guide/getting-started) |
| See how every C++ type maps to JavaScript and TypeScript | [Type Conversions](/reference/types) |
| Expose a C++ class and decide who owns what | [Classes](/guide/classes), [Ownership and Lifetime](/guide/ownership) |
| Pass buffers without copying, or run work off the JS thread | [Binary Data](/guide/binary-data), [Async Work and Threads](/guide/async) |
| Port an existing `node-addon-api` addon | [Migrating from node-addon-api](/migrating/node-addon-api) |
| Install prebuilt `@anybind/*` packages | [Packages](/packages/): [`@anybind/quickjs`](/packages/quickjs), [`@anybind/lexbor`](/packages/lexbor) and [`@anybind/zxing`](/packages/zxing) |
| Read complete bindings of real libraries | [Examples](/examples/): md4c, RE2 and zstd |

</div>
