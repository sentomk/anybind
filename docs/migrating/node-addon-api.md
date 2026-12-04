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
