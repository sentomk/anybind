# Type Conversions

This page summarizes every built-in conversion between C++, JavaScript and TypeScript.

## Primitives and numbers

| C++ | JavaScript | TypeScript | Notes |
| --- | --- | --- | --- |
| `void` (return) | `undefined` | `void` | |
| `bool` | `boolean` | `boolean` | Strict check; no truthy coercion. |
| `int8_t` .. `uint32_t` (integers ≤ 32-bit) | `number` | `number` | Must be an exact integer within the C++ type's range. Character types (`char`, `wchar_t`, `char16_t`, `char32_t`, `char8_t`) are rejected at compile time because `char` signedness varies by platform; use `int8_t`/`uint8_t` or `std::string`/`std::u16string`. |
| `float`, `double` | `number` | `number` | Finite doubles outside `float`'s range throw `TypeError`; `NaN` and `±Infinity` pass through. |
| `int64_t`, `uint64_t`, `size_t`, `ptrdiff_t` | `number` (or `bigint` in) | `number` | Safe integer range (`±(2^53 - 1)`); returning out-of-range throws `Error`. |
| `anybind::bigint<int64_t>` / `bigint<uint64_t>` | `number \| bigint` in, `bigint` out | `number \| bigint` in, `bigint` out | Full 64-bit precision; numbers must be safe integers; out-of-range bigints throw `TypeError`. |

## Text and time

| C++ | JavaScript | TypeScript | Notes |
| --- | --- | --- | --- |
| `std::string`, `std::string_view` | `string` (UTF-8) | `string` | `string_view` parameters must be top-level (rejected in containers / structs / `value::as`). |
| `std::u16string`, `std::u16string_view` | `string` (UTF-16) | `string` | Code unit for code unit; preserves JS indices and lone surrogates. `u16string_view` must be top-level. |
| `std::chrono::duration<Rep, Period>` | `number` (milliseconds) | `number` | Integer `Rep` requires exact conversion (e.g. `1500` ms fails for `std::chrono::seconds`). |
| `std::chrono::system_clock::time_point` | `Date` | `Date` | Millisecond precision; `NaN` dates and times outside `±8.64e15` ms fail. |

## Binary data

| C++ | JavaScript | TypeScript | Notes |
| --- | --- | --- | --- |
| `anybind::bytes` | Any TypedArray, `DataView`, `ArrayBuffer` or `Buffer` in (copied); new `Uint8Array` out | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out | Owning copy; safe to store or move into `anybind::async`. |
| `anybind::bytes_view`, `anybind::mutable_bytes_view` | Same as above (zero-copy); new `Uint8Array` out | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out | Borrowed view valid during the call; rejects detached buffers. |
| `anybind::typed_array<T>` / `typed_array<const T>` | Matching `TypedArray` in (zero-copy; `uint8_t` accepts `Buffer`); new matching `TypedArray` out | `Int8Array`, `Uint8Array`, `Int16Array`, `Uint16Array`, `Int32Array`, `Uint32Array`, `Float32Array`, `Float64Array`, `BigInt64Array`, `BigUint64Array` | Rejects wrong element kind and detached buffers. |
| `anybind::array_buffer`, `anybind::const_array_buffer` | `ArrayBuffer` in (zero-copy); new `ArrayBuffer` out | `ArrayBuffer` | Rejects TypedArrays, `DataView` and detached buffers. |

## Containers, optionals, variants and maps

| C++ | JavaScript | TypeScript | Notes |
| --- | --- | --- | --- |
| `std::vector<T>` | `Array` | `T[]` | Moves elements on return when the vector is a temporary. |
| `std::array<T, N>` | `Array` of exact length `N` | `[T, ...]` (`N ≤ 16`) or `T[]` (`N > 16`) | Rejects arrays whose length is not `N`. |
| `std::optional<T>` | `T` or `undefined` | `T \| undefined` | Trailing `optional` parameters may be omitted. |
| `std::variant<Ts...>` | First matching alternative | `T1 \| T2 \| ...` | Dispatches by JS value kind first, then conversion order. |
| `std::map<std::string, V>`, `std::unordered_map<std::string, V>` | Plain object | `Record<string, V>` | Reads own enumerable string properties; defines own properties on return (safe against `__proto__`). |
| `std::map<Int, V>`, `std::unordered_map<Int, V>` | Plain object | `Record<number, V>` | Integer keys must use canonical JS decimal form (`"7"`, `"-3"`, not `"07"` or `"-0"`). |

## User types, handles and async

| C++ | JavaScript | TypeScript | Notes |
| --- | --- | --- | --- |
| `ANYBIND_STRUCT` / `ANYBIND_STRUCT_DEFAULTS` | Plain object | `{ field: T; ... }` | See [Enums and Structs](../guide/enums-and-structs.md). |
| `enum_<E>` | Constant object + numeric value | Literal union `0 \| 1 \| ...` (or `number` with `anybind::flags`) | Membership checked in both directions. |
| `class_<T>` (`T`, `T&`, `const T&`, `T*`, `std::unique_ptr<T, D>`, `std::shared_ptr<T>`) | Class instance (or `null` for pointers/holders) | `ClassName` or `ClassName \| null` | See [Classes](../guide/classes.md) and [Ownership](../guide/ownership.md). |
| `anybind::value` | Any JS value | `unknown` | Scoped to current call on JS thread. |
| `anybind::object` | Any JS object | `Record<string, unknown>` | Scoped handle with property helpers. |
| `anybind::function` | Any JS function | `(...args: never[]) => unknown` in, `(...args: unknown[]) => unknown` out | Scoped callable handle. |
| `std::function<R(Args...)>` | JS function | `(arg0: ...) => R` | Synchronous JS-thread callback (both directions). |
| `anybind::async_task<R>` (from `anybind::async`) | `Promise` | `Promise<R>` | Return-only; runs on Node-API thread pool. |
| `anybind::threadsafe_function<R(Args...)>` | JS function | `(arg0: ...) => R` | Parameter-only; callable from any thread. |

## Semantic pitfalls across the boundary

TypeScript verifies types (`number`, `string`), not units or encodings. Watch for these
mismatches when wrapping an existing C++ library:

- **String indices and lengths:** `std::string` counts UTF-8 bytes (`"é😀"` is 6 bytes),
  while JavaScript counts UTF-16 code units (`"é😀".length === 3`). Use `std::u16string`
  or map offsets in the binding when exposing positions to JS.
- **Invalid Unicode:** converting to UTF-8 replaces lone surrogates with U+FFFD, and
  invalid UTF-8 bytes become U+FFFD on return. Use `anybind::bytes` / `bytes_view` for
  arbitrary bytes, and `std::u16string` to round-trip any JS string losslessly.
- **Other encodings:** libraries expecting Latin-1, Windows code pages or `wchar_t` need
  an explicit conversion in the binding.
- **Sentinel values:** `std::string::npos` and `size_t(-1)` exceed JavaScript's safe
  integer range and fail to convert; return `std::optional` instead.
- **Index bases and ranges:** JavaScript uses zero-based half-open `[start, end)` ranges.
- **Time units:** `std::chrono::duration` always uses milliseconds on the JS side, and
  `Date` has millisecond precision. Convert `time_t` with `system_clock::from_time_t`.
- **64-bit integers:** use `anybind::bigint<T>` whenever values may exceed `2^53 - 1`.
