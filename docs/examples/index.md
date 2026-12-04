# Examples

The repository includes three complete bindings of real C and C++ libraries under
`examples/`. Together they exercise every area of anybind's 0.1.0 feature set and are
built, executed and type-checked in CI on Linux, macOS and Windows.

| Example | Upstream library | What it demonstrates |
| --- | --- | --- |
| [md4c](md4c.md) | [md4c](https://github.com/mity/md4c) 0.5.2 (C) | Minimal free-function binding, UTF-8 strings, default arguments, `FetchContent` CMake integration and performance benchmark against pure JS. |
| [RE2](re2.md) | [RE2](https://github.com/google/re2) 2024-07-02 (C++) | Non-copyable / non-movable classes, constructor overloads, enums, `reference_internal` borrowed views, integer-keyed maps, nested optionals, instance-first lambdas and JSDoc. |
| [zstd](zstd.md) | [zstd](https://github.com/facebook/zstd) 1.5.6 (C) | Zero-copy `bytes_view` / `mutable_bytes_view`, 64-bit `bigint` sizes, streaming compression classes, `shared_ptr` holders with `anybind::async` thread-pool work, structs and enums. |

Each example fetches its upstream library with CMake `FetchContent`, builds a `.node`
addon, generates its `.d.ts` at build time via `anybind_generate_dts`, runs a JavaScript
demo, and validates the generated declarations with `tsc --noEmit --strict`.
