# Binary Data

In JavaScript, strings are UTF-16 text and `Array<number>` is an array of doubles. For raw
bytes and numeric buffers, anybind provides both owning copies (`anybind::bytes`) and
zero-copy views (`bytes_view`, `mutable_bytes_view`, `typed_array<T>`, `array_buffer`).

## Choosing the right type

| C++ type | Input (JS → C++) | Output (C++ → JS) | TypeScript |
| --- | --- | --- | --- |
| `anybind::bytes` | Copies from any TypedArray, `DataView`, `ArrayBuffer` or `Buffer` | New `Uint8Array` | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out |
| `anybind::bytes_view` | Zero-copy read-only view of any binary buffer | New `Uint8Array` | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out |
| `anybind::mutable_bytes_view` | Zero-copy writable view of any binary buffer | New `Uint8Array` | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out |
| `anybind::typed_array<T>` / `typed_array<const T>` | Zero-copy view of matching `TypedArray` (`uint8_t` accepts `Buffer`) | New matching `TypedArray` | `Int8Array`, `Uint8Array`, `Float32Array`, `BigInt64Array`, etc. |
| `anybind::array_buffer` / `const_array_buffer` | Zero-copy view of `ArrayBuffer` only | New `ArrayBuffer` | `ArrayBuffer` |

## Owning copies (`anybind::bytes`)

Use `anybind::bytes` when the data needs to outlive the call — for example, to store in a
class or move into [`anybind::async`](async.md):

```cpp
#include <anybind/anybind.h>

#include <algorithm>

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;

  m.def(
      "reversed",
      [](anybind::bytes data) {
        std::reverse(data.begin(), data.end());
        return data;
      },
      "data"_a);
}
```

```ts
export function reversed(data: ArrayBufferView | ArrayBuffer): Uint8Array;
```

`anybind::bytes` wraps a `std::vector<uint8_t>` and exposes `data()`, `size()`, `empty()`,
`begin()`, `end()`, `vector()` and `view()` (a `std::string_view` over the bytes, useful
for C++ libraries that take binary data as `std::string_view`).

## Zero-copy raw byte views

Use `anybind::bytes_view` (read-only) and `anybind::mutable_bytes_view` (writable) to read
or mutate JS buffers in place without copying:

```cpp
m.def(
    "checksum",
    [](anybind::bytes_view data) {
      uint32_t acc = 0;
      for (uint8_t b : data) acc = acc * 31u + b;
      return acc;
    },
    "data"_a);

m.def(
    "xorInPlace",
    [](anybind::mutable_bytes_view dst, uint8_t mask) {
      for (uint8_t& b : dst) b ^= mask;
    },
    "dst"_a, "mask"_a);
```

Slices such as `buf.subarray(4, 12)` and `new DataView(ab, 4, 8)` work naturally: `data()`
already accounts for the view's `byteOffset`, and `size()` is the slice's `byteLength`.
Bytes outside the slice are never touched.

Both types also provide `.subspan(offset, count)` (bounds-checked) and `.view()`.

## Zero-copy typed arrays (`anybind::typed_array<T>`)

Use `typed_array<T>` (writable) or `typed_array<const T>` (read-only) when you want a
specific element type:

```cpp
m.def(
    "scale",
    [](anybind::typed_array<float> xs, float factor) {
      for (float& x : xs) x *= factor;
    },
    "xs"_a, "factor"_a);

m.def(
    "dot",
    [](anybind::typed_array<const double> a, anybind::typed_array<const double> b) {
      if (a.size() != b.size()) throw std::invalid_argument("lengths must match");
      double sum = 0.0;
      for (size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
      return sum;
    },
    "a"_a, "b"_a);
```

```ts
export function scale(xs: Float32Array, factor: number): void;
export function dot(a: Float64Array, b: Float64Array): number;
```

Supported element types (optionally `const`):

| C++ element type | JavaScript / TypeScript |
| --- | --- |
| `int8_t` | `Int8Array` |
| `uint8_t` | `Uint8Array` (also accepts Node.js `Buffer`) |
| `int16_t` | `Int16Array` |
| `uint16_t` | `Uint16Array` |
| `int32_t` | `Int32Array` |
| `uint32_t` | `Uint32Array` |
| `float` | `Float32Array` |
| `double` | `Float64Array` |
| `int64_t` | `BigInt64Array` |
| `uint64_t` | `BigUint64Array` |

- `size()` is the element count (matching JS `.length`); `byte_length()` is `size() * sizeof(T)`.
- `as_bytes()` returns a `bytes_view`; mutable views also provide `as_writable_bytes()`.
- Passing a different kind of typed array (for instance `Int32Array` or `Uint8ClampedArray`
  where `Uint8Array` is expected) raises a `TypeError`.
- Integer element types match by size and signedness, so `typed_array<long>` or
  `typed_array<size_t>` maps to whichever typed array has that width on the target
  platform. Prefer fixed-width types (`int32_t`, `uint64_t`, etc.) so the generated `.d.ts`
  is identical on 32-bit and 64-bit platforms.

## Zero-copy `ArrayBuffer` views

Use `anybind::array_buffer` (mutable) or `anybind::const_array_buffer` (read-only) when a
function specifically requires a raw `ArrayBuffer` and should reject typed arrays or
`DataView`:

```cpp
m.def(
    "zeroFill",
    [](anybind::array_buffer buf) {
      std::fill(buf.begin(), buf.end(), uint8_t{0});
    },
    "buf"_a);
```

## Returning binary data

Returning `bytes`, `bytes_view`, `typed_array<T>` or `array_buffer` allocates a new
JS-owned `ArrayBuffer` (via `napi_create_arraybuffer`) and copies the bytes into it.
anybind intentionally avoids `napi_create_external_arraybuffer` so addons stay compatible
with Electron and other V8 hosts that enable the V8 Memory Cage
(`NODE_API_NO_EXTERNAL_BUFFERS_ALLOWED`).

To avoid an allocation on the return path as well, take a caller-allocated output buffer
as `anybind::mutable_bytes_view` or `anybind::typed_array<T>` and return the count of
bytes or elements written (as `compressInto` does in the [zstd example](../examples/zstd.md)).

## Lifetime and safety rules

Zero-copy views point straight into JavaScript memory, so they come with rules that the
C++ compiler cannot verify:

- **Valid only during the synchronous call.** Never store a view or capture it in
  `anybind::async` or a background thread. Copy data you need to keep into `anybind::bytes`
  or a `std::vector`.
- **Detached buffers are rejected on entry.** Passing a detached `ArrayBuffer` (or a
  `TypedArray` / `DataView` backed by one) raises a `TypeError`.
- **Re-entering JavaScript can invalidate a view.** If your C++ function invokes a JS
  callback while holding a view, that callback could mutate, transfer or detach the
  underlying `ArrayBuffer`.
- **`SharedArrayBuffer` views are accepted** (since they cannot be detached), but another
  thread may mutate their bytes concurrently.
- **Nested views work during the call.** Unlike `std::string_view`, zero-copy binary views
  do not depend on a temporary C++ allocation, so `std::optional<bytes_view>`,
  `std::vector<bytes_view>`, bound struct fields and `value::as<bytes_view>()` are all
  supported for the duration of the call.
