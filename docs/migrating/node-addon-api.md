# Migrating from `node-addon-api`

Both `node-addon-api` and anybind target the same ABI-stable Node-API C interface and
compile to `.node` addons that run across Node.js, Electron, Bun and Deno. The difference
is the level of abstraction: `node-addon-api` wraps each C call in a C++ class, while
anybind converts C++ signatures directly and generates the matching `.d.ts` declarations.

## Concept map

| `node-addon-api` | anybind |
| --- | --- |
| `NODE_API_MODULE(name, Init)` | `ANYBIND_MODULE(name, m)` |
| `Napi::CallbackInfo`, manual `info.Length()` / `info[i].IsNumber()` checks | Plain C++ parameters with automatic checking and defaults |
| `Napi::ObjectWrap<T>` + `DefineClass` | `anybind::class_<T>(m, "Name")` |
| `Napi::Object` for plain records | `ANYBIND_STRUCT` / `ANYBIND_STRUCT_DEFAULTS` (or `anybind::object`) |
| `Napi::Value`, `Napi::Object`, `Napi::Function` | `anybind::value`, `anybind::object`, `anybind::function` |
| `Napi::ObjectReference` / `Napi::FunctionReference` | `anybind::ref<T>` (automatically cleaned up on env exit) |
| `Napi::Buffer<T>` / `Napi::TypedArrayOf<T>` | `anybind::bytes`, `bytes_view`, `mutable_bytes_view`, `typed_array<T>`, `array_buffer` |
| `Napi::AsyncWorker` subclass + `Promise::Deferred` | `anybind::async([...] { ... })` returning `Promise<R>` |
| `Napi::ThreadSafeFunction` | `anybind::threadsafe_function<R(Args...)>` |
| `env.SetInstanceData<T>` | `anybind::env_data<T>(env)` (anybind reserves `napi_set_instance_data`) |
| Hand-written `index.d.ts` | Generated at build time by `anybind_generate_dts` |
| `binding.gyp` / `node-gyp` | `CMakeLists.txt` (`anybind_add_module`) |

## Functions and argument checking

::: code-group

```cpp [node-addon-api]
Napi::Value Add(const Napi::CallbackInfo& info) {
  Napi::Env env = info.Env();
  if (info.Length() < 1) {
    Napi::TypeError::New(env, "Expected at least 1 argument").ThrowAsJavaScriptException();
    return env.Null();
  }
  if (!info[0].IsNumber()) {
    Napi::TypeError::New(env, "a must be a number").ThrowAsJavaScriptException();
    return env.Null();
  }
  int a = info[0].As<Napi::Number>().Int32Value();
  int b = 1;
  if (info.Length() >= 2 && !info[1].IsUndefined()) {
    if (!info[1].IsNumber()) {
      Napi::TypeError::New(env, "b must be a number").ThrowAsJavaScriptException();
      return env.Null();
    }
    b = info[1].As<Napi::Number>().Int32Value();
  }
  return Napi::Number::New(env, a + b);
}

Napi::Object Init(Napi::Env env, Napi::Object exports) {
  exports.Set("add", Napi::Function::New(env, Add));
  return exports;
}
NODE_API_MODULE(example, Init)
```

```cpp [anybind]
int add(int a, int b) { return a + b; }

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;
  m.def("add", &add, "a"_a, "b"_a = 1);
}
```

```ts [Generated .d.ts]
export function add(a: number, b?: number): number;
```

:::

Note that `Napi::Number::Int32Value()` silently truncates `1.5` to `1` and wraps values
outside 32-bit range; anybind rejects fractional and out-of-range numbers with a
`TypeError`.

## Classes (`ObjectWrap` → `class_<T>`)

With `node-addon-api`, wrapping an existing C++ class requires writing a wrapper subclass
inheriting `Napi::ObjectWrap<Wrapper>`, forwarding every constructor and method, and
registering a `PropertyDescriptor` list.

With anybind, you bind the existing C++ class directly without modifying or subclassing
it:

```cpp
anybind::class_<Counter>(m, "Counter", anybind::init<int>{}, "initial"_a = 0)
    .def("add", &Counter::add, "delta"_a = 1)
    .def_property("value", &Counter::value, &Counter::set_value);
```

When a C++ API uses out-parameters or free functions that take the object first, bind a
lambda taking `T&` / `const T&` as its first parameter instead of writing a wrapper class
(see [Methods written as lambdas](../guide/classes.md#methods-written-as-lambdas)).

## Async work (`AsyncWorker` → `anybind::async`)

::: code-group

```cpp [node-addon-api]
class HashWorker : public Napi::AsyncWorker {
 public:
  HashWorker(Napi::Env env, std::vector<uint8_t> data)
      : Napi::AsyncWorker(env),
        data_(std::move(data)),
        deferred_(Napi::Promise::Deferred::New(env)) {}
  void Execute() override { digest_ = compute_hash(data_); }
  void OnOK() override { deferred_.Resolve(Napi::BigInt::New(Env(), digest_)); }
  void OnError(const Napi::Error& e) override { deferred_.Reject(e.Value()); }
  Napi::Promise Promise() { return deferred_.Promise(); }
 private:
  std::vector<uint8_t> data_;
  uint64_t digest_ = 0;
  Napi::Promise::Deferred deferred_;
};
```

```cpp [anybind]
m.def("hashAsync", [](anybind::bytes data) {
  return anybind::async("hashAsync", [data = std::move(data)] {
    return anybind::bigint<uint64_t>(compute_hash(data));
  });
}, "data"_a);
```

:::

## Thread-safe callbacks

Replace `Napi::ThreadSafeFunction::New` / `BlockingCall` / `Release` with
`anybind::threadsafe_function<R(Args...)>` as a parameter. Copies share one handle,
arguments convert automatically, `call_async()` returns a `std::future<R>`, and
environment teardown is handled automatically (see
[Async Work and Threads](../guide/async.md)).

## Things to watch when migrating

- **Per-environment state:** anybind reserves `napi_set_instance_data` for its type and
  instance registry. Replace `env.SetInstanceData<T>()` / `env.GetInstanceData<T>()` with
  `anybind::env_data<T>(env)`.
- **C++ exceptions:** enable C++ exceptions (the default in CMake). Do not mix
  `NAPI_DISABLE_CPP_EXCEPTIONS`; anybind translates C++ exceptions automatically at the
  JS boundary.
- **External buffers:** anybind does not call `napi_create_external_arraybuffer` or
  `napi_create_external_buffer`, so addons work out of the box in Electron's V8 Memory
  Cage without special-casing `NODE_API_NO_EXTERNAL_BUFFERS_ALLOWED`. To avoid copying on
  output, accept a caller-owned `anybind::mutable_bytes_view` or `typed_array<T>`.
- **Build system:** replace `binding.gyp` with `CMakeLists.txt` using
  `anybind_add_module` and `anybind_generate_dts` (see [CMake](../reference/cmake.md)).
- **Coexisting with raw Node-API:** every scoped handle (`value`, `object`, `function`)
  exposes `.env()` and `.raw()` (`napi_value`), and `m.env()` returns `napi_env`, so you
  can drop down to C Node-API calls incrementally while migrating.

## Benchmarks and comparison

Both addons below bind the exact same C++17 domain module — `add(a, b = 1)`, `greet(who)`,
`summarize(values)` returning a plain object, zero-copy `checksum(data)`, thread-pool
`computeAsync(iterations)`, and a stateful `Counter` class — compiled with the same CMake
Release (`-O3`, `-std=c++17`, `-fvisibility=hidden`) configuration against
`node-addon-api@8.9.2` (`NAPI_VERSION=8`, `NAPI_CPP_EXCEPTIONS`).

Measured on **Apple M5 Pro**, **macOS 26.6.2** (`darwin-arm64`), **AppleClang 17.0**,
**Node.js `v22.23.5`**.

### Code size, compile time and binary size

| Metric | `anybind` (default) | `anybind` (`STRIP_RUNTIME_DTS`) | `node-addon-api` (`8.9.2`) |
| --- | --- | --- | --- |
| Binding C++ lines (total / non-empty) | **29 / 24** | **29 / 24** | 181 / 161 (**6.2× more**) |
| Hand-written `.d.ts` lines | **0** (auto-generated) | **0** (auto-generated) | 11 |
| Cold compile time (`.node` only, median of 5) | 1.30 s | 1.11 s | **0.45 s** |
| Cold compile time (`.node` + build-time `.d.ts`) | 1.36 s | 1.12 s | — |
| Binary size (Release `.node`, unstripped) | 259.3 KB | 199.6 KB | **97.7 KB** |
| Binary size (Release `.node`, `strip -x`) | 191.0 KB | 142.1 KB | **88.3 KB** |

### Call overhead

| Workload | `anybind` | `node-addon-api` | Delta |
| --- | --- | --- | --- |
| `add(1, 2)` (2M calls) | **21.8 ns/call** | 22.9 ns/call | **~5% faster** |
| `greet("world")` (1M calls) | **45.3 ns/call** | 47.4 ns/call | **~4% faster** |
| `counter.add(1)` (2M calls) | 66.8 ns/call | **39.1 ns/call** | +27.7 ns |
| `summarize(100 doubles)` (200k calls) | **2.43 µs/call** | 2.51 µs/call | **~3% faster** |
| `checksum(64 KB Uint8Array)` (50k calls) | 58.3 µs/call | **58.2 µs/call** | Parity |
| `computeAsync(1000)` (5k calls) | **6.89 µs/call** | **6.89 µs/call** | Parity |

### Reading the tradeoffs

- **Where anybind pays a small fixed cost:** Cold single-file compile time is ~0.65–0.85 s
  higher and stripped binary size is ~54 KB larger with `STRIP_RUNTIME_DTS` (~103 KB with
  runtime `__anybind_dts__` kept) due to the per-environment type registry, overload
  dispatcher and error formatter. On a real upstream library (QuickJS, Lexbor, RE2, zstd,
  zxing-cpp), that fixed overhead is a small fraction of the total build time and binary
  size.
- **Sync call performance:** Free functions, short strings, arrays, structs, zero-copy
  binary views and async thread-pool calls match or edge out `node-addon-api`, while still
  rejecting fractional or out-of-range integers (such as `1.5` for `int`) instead of
  silently truncating via `Int32Value()`.
- **Why instance methods cost ~28 ns extra:** `anybind` validates `this` on every method
  call using a per-environment 128-bit `napi_check_object_type_tag` (supporting
  inheritance and read-only views) so calling a method with the wrong object throws a
  `TypeError` instead of dereferencing a mismatched native pointer. As soon as a method
  does real work in C++, that boundary check disappears.
- **Tip for release builds:** When using build-time `.d.ts` generation, pass
  `STRIP_RUNTIME_DTS` to `anybind_generate_dts` (or compile the `.node` target with
  `-DANYBIND_NO_RUNTIME_DTS=1`) to omit runtime declaration generation and
  `__anybind_dts__` from the `.node` binary while still emitting the full `.d.ts` at build
  time.
