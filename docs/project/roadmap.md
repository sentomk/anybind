# Roadmap

Releases are gated on quality criteria, not dates. Until 0.1.0, anybind stays on 0.0.x
development snapshots.

## Positioning

Using only Node-API is not unique on its own: `node-addon-api` is header-only and
ABI-stable too, and `napi-rs` covers the same ground for Rust. anybind's value lies in
what the C++ options lack:

- **nanobind / pybind11-style ergonomics:** automatic type conversion and argument
  checking instead of hand-written `CallbackInfo` handling.
- **Accurate TypeScript declarations** generated from C++ signatures, with no `any`.
- **A build and distribution toolchain** (prebuilds, per-platform packages), the way
  `napi-rs` does it for Rust.
- **Runtime portability proven in CI**, not just promised by the ABI.

Target users are developers who already have C++ code: native modules in Electron apps,
media / CAD / game / inference engines, and HarmonyOS native modules.

## 0.1.0: binding a real C++ library

All planned 0.1.0 library features are implemented:

### Foundations

- [x] Structured TypeScript type descriptors (`detail::ts::*`) replacing fixed strings
- [x] Per-environment type registry via instance data (Worker threads and multiple contexts)
- [x] Scoped and persistent JS handles (`value`, `object`, `function`, `ref<T>`)
- [x] Build-time `.d.ts` generation without loading `.node` (`anybind_generate_dts`)

### Type system

- [x] `std::vector`, `std::array`, `std::optional`, `std::variant`, `std::map` / `std::unordered_map` (string or integer keys), plain structs, `std::string_view`
- [x] 64-bit integers (`number` in safe range) and `anybind::bigint<T>` (`bigint` with full precision)
- [x] `std::u16string` / `std::u16string_view`, `anybind::bytes`, `std::chrono::duration` and `system_clock::time_point`
- [x] Synchronous callbacks (`std::function` ↔ JS functions)
- [x] Function overloads with JS-style extra argument handling

### Classes

- [x] `class_<T>` with constructors (`init<Args...>{}`), overloads, instance methods (including instance-first lambdas), static methods and read-only / writable properties
- [x] Enums (`enum_<E>`) and bit flags (`anybind::flags`) compatible with `isolatedModules` and `--erasableSyntaxOnly`
- [x] Single native base inheritance (`class_::base<Base>()`) with JS prototype chains and TypeScript `extends`
- [x] Ownership policies (`automatic`, `take_ownership`, `copy`, `move`, `reference`, `reference_internal`) and `unique_ptr` / `shared_ptr` holders
- [x] Object identity reuse across compatible returns
- [x] Binding documentation emitted as JSDoc (`anybind::doc`, `"x"_a.doc`)

### Binary data, async and polish

- [x] Zero-copy `TypedArray`, `ArrayBuffer` and `Buffer` views (`bytes_view`, `mutable_bytes_view`, `typed_array<T>`, `array_buffer`)
- [x] Thread-pool async work returning `Promise<T>` (`anybind::async`)
- [x] Thread-safe callbacks (`anybind::threadsafe_function`)
- [x] Clear, consistent `TypeError` messages naming the callee, argument path and received value

### 0.1.0 release criteria

- [x] Three real libraries bound under [`examples/`](../examples/index.md): **md4c**, **RE2** and **zstd**
- [x] CI green on Node.js 18–24, Electron, Bun and Deno across Linux, macOS and Windows
- [x] Published comparison with `node-addon-api`: lines of binding code, compile time, binary size, call overhead (see [Migrating from `node-addon-api`](../migrating/node-addon-api.md#benchmarks-and-comparison))
- [x] Documentation: getting started, conversion rules, ownership guide, migration guide from `node-addon-api`
- [x] Public API review (descriptors kept internal under `detail::ts`, `anybind::no_init`, strict character-type rejection, `package.json` exports)
- [x] Scope locked

## Later (after 0.1.0)

Candidates not tied to a specific release:

- `anybind` CLI: cross-platform prebuilds, per-platform npm packages, GitHub Actions templates and project scaffolding (`npm create anybind`)
- Official `@anybind/*` packages for bound C++ libraries (such as `@anybind/md4c`, `@anybind/re2`, `@anybind/zstd`), published independently with prebuilds
- Mobile and cross-platform UI hosts: HarmonyOS ArkTS native modules, React Native (Node-API for Hermes), Lynx
- C++20 coroutines ↔ `Promise`
- Multiple inheritance in `class_`
- Sharing bound types between separate anybind addons
- Documented public API for custom type casters
- Finer-grained ownership and lifetime control
- Optional external tool (libclang / Doxygen XML) to extract C++ doc comments into `anybind::doc`
