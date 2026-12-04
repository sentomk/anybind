# Async Work and Threads

Node-API addons run JavaScript on a single event-loop thread. Heavy CPU or blocking I/O
work should move off that thread with `anybind::async`, and background threads that need
to notify JavaScript should call back through `anybind::threadsafe_function`.

## Thread-pool work (`anybind::async`)

Return `anybind::async(...)` from any bound function or method. anybind creates a
JavaScript `Promise`, queues the callable on the Node-API thread pool
(`napi_create_async_work`), and settles the promise on the JS thread once the work
completes:

```cpp
#include <anybind/anybind.h>

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;

  m.def(
      "compressAsync",
      [](anybind::bytes input, int level) {
        return anybind::async("compressAsync", [input = std::move(input), level] {
          return compress_bytes(input, level);
        });
      },
      "input"_a, "level"_a = 3);
}
```

```ts
export function compressAsync(
  input: ArrayBufferView | ArrayBuffer,
  level?: number,
): Promise<Uint8Array>;
```

- The optional first string argument sets the Node-API async resource name (visible in
  `async_hooks` and profilers).
- Lambdas with move-only captures (such as `std::unique_ptr` or `anybind::bytes`) are
  supported.
- A `void` callable produces `Promise<void>` resolving to `undefined`.
- Worker tasks can return any value type anybind converts to JavaScript — primitives,
  strings, `bytes`, `bigint`, containers, structs, bound classes by value, or
  `std::unique_ptr<T>` / `std::shared_ptr<T>`.
- Exceptions thrown in the worker reject the promise: `anybind::type_error` rejects with a
  `TypeError`, `anybind::js_error` preserves its original error type and stack, and any
  other `std::exception` rejects with an `Error`. Errors during `to_js` result conversion
  on the JS thread also reject the promise.
- Argument validation still runs synchronously on the JS thread before the work is queued,
  so a bad argument throws a synchronous `TypeError`.

### Ownership rules for worker tasks

Because the callable executes off the JS thread while JavaScript continues running:

1. **Capture owning values, never views or handles.** Take `std::string` or `anybind::bytes`
   and move them into the lambda. Returning a JS handle (`anybind::value`, `object`,
   `function`), a reference or a raw pointer from `anybind::async` is rejected at compile
   time.
2. **Keep bound instances alive with `std::shared_ptr`.** Do not capture a raw `this`
   pointer from a method: JavaScript may garbage-collect the wrapper while the worker is
   still running. Bind the class with `class_<T, std::shared_ptr<T>>`, inherit from
   `std::enable_shared_from_this<T>`, and capture `shared_from_this()` (see the
   [zstd example](../examples/zstd.md)):

```cpp
struct Compressor : std::enable_shared_from_this<Compressor> {
  anybind::async_task<anybind::bytes> compress_async(anybind::bytes data) {
    auto self = shared_from_this();
    return anybind::async("Compressor::compressAsync",
                          [self = std::move(self), data = std::move(data)] {
                            std::lock_guard<std::mutex> lock(self->mutex_);
                            return self->compress_locked(data);
                          });
  }
  std::mutex mutex_;
};

anybind::class_<Compressor, std::shared_ptr<Compressor>>(m, "Compressor")
    .def("compressAsync", &Compressor::compress_async, "data"_a);
```

3. **Do not call Node-API from the worker.** To report progress or invoke JS callbacks
   from the worker, pass an `anybind::threadsafe_function`.

## Thread-safe callbacks (`anybind::threadsafe_function`)

`anybind::threadsafe_function<R(Args...)>` wraps a `napi_threadsafe_function` so any C++
thread (a thread-pool worker or your own `std::thread`) can safely invoke a JavaScript
callback:

```cpp
m.def(
    "countAsync",
    [](int n, anybind::threadsafe_function<void(int)> on_tick) {
      return anybind::async([n, on_tick = std::move(on_tick)] {
        for (int i = 1; i <= n; ++i) {
          if (!on_tick.call(i)) break;  // false if the environment is closing
        }
      });
    },
    "n"_a, "onTick"_a);
```

```ts
export function countAsync(n: number, onTick: (arg0: number) => void): Promise<void>;
```

Copies of a `threadsafe_function` share the same underlying Node-API handle and can be
called concurrently from multiple threads. The handle is released automatically when the
last copy is destroyed.

### Calling modes

| Method | Signature | Behavior |
| --- | --- | --- |
| `call(args...)` / `operator()` | `void(Args...)` | Fire-and-forget; queues the call and returns `bool` (`false` if closed, aborted or full on JS thread). |
| `try_call(args...)` | `void(Args...)` | Non-blocking fire-and-forget; returns `false` if a bounded queue is full or closed. |
| `call(args...)` / `operator()` | `R(Args...)` (non-`void`) | Blocks the calling thread until JS returns `R` (or throws). Throws immediately if called on the JS thread to prevent deadlock. |
| `call_async(args...)` | Any `R(Args...)` | Queues the call and returns `std::future<R>` settled with the JS result or error. Safe on any thread. |

Arguments and return values cross threads by ownership: non-owning views
(`std::string_view`, `bytes_view`, `typed_array<T>`) and scoped JS handles are rejected at
compile time.

### JS exceptions across threads

When a JS callback invoked via `call_async` (or blocking `call`) throws, anybind captures
the error as `anybind::js_error` with its original `name()`, `message()` and `stack()`.
If that `js_error` escapes a bound function or an `anybind::async` worker back to
JavaScript, it becomes the same error class (`TypeError` stays a `TypeError`, `RangeError`
stays a `RangeError`) with its original stack trace preserved.

### Bounded queues

Parameters converted from JavaScript use an unbounded queue (`max_queue_size = 0`). To
apply backpressure, construct a bounded handle on the JS thread from an
[`anybind::function`](js-values.md):

```cpp
auto cb = anybind::threadsafe_function<void(int)>::create(js_fn, /*max_queue_size=*/64,
                                                          "myStream");
```

On background threads, `call()` waits when the queue is full and `try_call()` returns
`false`. On the JS thread itself, blocking would deadlock because only the JS thread
drains the queue, so `call()` returns `false` and `call_async()` returns a failed future
instead.

### Event loop and environment teardown

- **Process lifetime:** an active `threadsafe_function` keeps the Node.js event loop alive
  until every copy is destroyed or `release()` / `abort()` is called. Call `unref()` on
  the JS thread if the callback should not prevent process exit (and `ref()` to undo it).
- **`release()` vs. `abort()`:** `release()` stops accepting new calls while letting
  already-queued calls drain; `abort()` also unblocks any thread waiting on a full queue.
  Both are thread-safe and idempotent.
- **Worker teardown:** when a `Worker` exits, Node-API finalizes the handle and further
  calls return `false` (or a failed future). If you spawn your own `std::thread`s, stop
  and join them when the environment shuts down — for example in the destructor of a
  controller stored in `anybind::env_data<T>(env)` — so no thread keeps running if the
  addon is unloaded.
