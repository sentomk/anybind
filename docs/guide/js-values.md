# JavaScript Values and Callbacks

Most bindings work directly with C++ types. When you need dynamic inspection, arbitrary
JavaScript objects, persistent JS references or callbacks, anybind provides scoped handle
types and `std::function` conversion.

## Scoped handles (`value`, `object`, `function`)

Scoped handles wrap a `(napi_env, napi_value)` pair and are valid only for the duration of
the current call on the JS thread.

### `anybind::value`

Accepts any JavaScript value (`unknown` in TypeScript):

```cpp
m.def("describe", [](anybind::value v) -> std::string {
  if (v.is_undefined()) return "undefined";
  if (v.is_null()) return "null";
  if (v.is_boolean()) return v.as<bool>() ? "true" : "false";
  if (v.is_number()) return "number:" + std::to_string(v.as<double>());
  if (v.is_string()) return "string:" + v.as<std::string>();
  if (v.is_array()) return "array";
  if (v.is_function()) return "function";
  if (v.is_object()) return "object";
  return "other";
}, "v"_a);
```

- Predicates: `is_undefined()`, `is_null()`, `is_null_or_undefined()`, `is_boolean()`,
  `is_number()`, `is_string()`, `is_symbol()`, `is_object()`, `is_function()`,
  `is_bigint()`, `is_array()`, `type()`, `strict_equals(other)`.
- Conversions: `v.as<T>()` converts using `T`'s type caster (rejects `std::string_view`
  and `std::u16string_view` at compile time because temporary storage would dangle).
- Factories: `value::from(env, cpp_value)`, `value::undefined(env)`, `value::null(env)`.
- Escape hatch: `v.env()` and `v.raw()` return the underlying `napi_env` and `napi_value`.

### `anybind::object`

Subclasses `anybind::value` and accepts any JavaScript object (`Record<string, unknown>`
in TypeScript):

```cpp
m.def("makePoint", [env = m.env()](double x, double y) {
  auto obj = anybind::object::create(env);
  obj.set("x", x);
  obj.set("y", y);
  return obj;
}, "x"_a, "y"_a);
```

- `object::create(env)` allocates `{}`.
- `has(key)`, `has_own(key)`, `get(key)`, `get<T>(key)`, `set(key, val)`, `del(key)`,
  `keys()` (own enumerable string keys, matching `Object.keys(obj)`).

### `anybind::function`

Subclasses `anybind::value` and accepts any JavaScript function:

```cpp
m.def("callTwice", [](anybind::function fn, int x) {
  auto first = fn.call(x).as<int>();
  return fn(first).as<int>();
}, "fn"_a, "x"_a);

m.def("callMethod", [](anybind::object recv, anybind::function fn, const std::string& arg) {
  return fn.call_with_this(recv, arg).as<std::string>();
}, "recv"_a, "fn"_a, "arg"_a);
```

If the JavaScript function throws, `call` / `call_with_this` throws
`anybind::error_already_set` so the exception unwinds cleanly back to JavaScript.

## Persistent references (`anybind::ref<T>`)

Scoped handles cannot be stored past the end of a call. Wrap a `value`, `object` or
`function` in `anybind::ref<T>` (backed by `napi_ref`) to keep it across calls:

```cpp
struct Registry {
  anybind::ref<anybind::function> listener;
};

ANYBIND_MODULE(example, m) {
  napi_env env = m.env();
  m.def("onEvent", [env](anybind::function fn) {
    anybind::env_data<Registry>(env).listener = anybind::ref<anybind::function>::strong(fn);
  }, "fn"_a);

  m.def("emit", [env](const std::string& msg) {
    auto fn = anybind::env_data<Registry>(env).listener.get();
    if (fn) fn->call(msg);
  }, "msg"_a);
}
```

- `ref<T>::strong(handle)` creates a strong reference (`refcount = 1`) that prevents
  garbage collection.
- `ref<T>::weak(handle)` creates a weak reference (`refcount = 0`); `get()` returns
  `std::nullopt` once the value is collected.
- `ref<T>` is move-only; call `clone()` to create an independent reference, `reset()` to
  release early, and `ref_count_inc()` / `ref_count_dec()` to adjust the count.
- Under Node-API 8, persistent references support objects and functions (or a `value`
  holding one).
- When the owning environment shuts down, an internal cleanup hook releases all surviving
  refs and marks them empty.
- **JS thread only:** create, move and destroy `ref<T>` only on the JS thread that owns
  its environment. Non-`NDEBUG` builds check this automatically (`ANYBIND_CHECK_THREADS`,
  defaulting to `1` in debug builds and `0` in release builds).

## Synchronous callbacks (`std::function`)

For typed callbacks called on the JS thread, prefer `std::function<R(Args...)>` over raw
`anybind::function`:

```cpp
m.def(
    "transform",
    [](const std::vector<int>& xs, std::function<int(int)> fn) {
      std::vector<int> out;
      out.reserve(xs.size());
      for (int x : xs) out.push_back(fn(x));
      return out;
    },
    "xs"_a, "fn"_a);
```

```ts
export function transform(xs: number[], fn: (arg0: number) => number): number[];
```

- **JS → C++:** the `std::function` holds a shared `ref<anybind::function>`, so it can be
  stored and invoked on later calls — but only on the JS thread that created it. Each
  invocation opens a fresh `napi_handle_scope`, so calling back inside a tight loop does
  not accumulate handles.
- **C++ → JS:** returning a non-empty `std::function<R(Args...)>` exports a callable JS
  function with full argument checking and TypeScript signature generation.
- For calling JavaScript from worker threads or OS threads, use
  [`anybind::threadsafe_function`](async.md#thread-safe-callbacks-anybindthreadsafe_function)
  instead.
