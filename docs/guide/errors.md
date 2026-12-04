# Errors

anybind turns both argument-conversion failures and C++ exceptions into structured
JavaScript errors with consistent, readable messages.

## Argument and call error format

A call whose arguments do not match raises a `TypeError` with a uniform structure:

```text
<callee>: argument N (name): <path>: expected <what>, got <value>
```

Examples:

```text
sumInts(): argument 1 (nums): element 2: expected an integer from -2147483648 to 2147483647, got 1.5
Counter.add(): expected at least 1 argument, got 0
Counter.count: expected number, got string
useLater(): argument 1 (later): expected Later, got Counter
```

- **Callee:** `fn()` for free functions, `Class.method()` for instance and static methods,
  `new Class()` for constructors, and `Class.property` for property setters. Anonymous
  functions returned by C++ (such as a `std::function`) have no callee prefix.
- **Path:** nested conversion errors add `element <i>` for arrays and tuples, and
  `property '<key>'` for plain objects, structs and maps.
- **Received value (`got`):** numbers, bigints, booleans, `undefined` and `null` are
  printed by value; everything else is described by kind (`string`, `array`, `object`,
  `Date`, `Uint8Array`, or the name of a bound class) without running user getters or
  printing string/object contents.
- **Numeric ranges:** expressed in JavaScript terms (`an integer from 0 to 255`,
  `a safe integer`, `a finite number of milliseconds`) rather than C++ type names.
- **Overloads:** when no overload matches, the `TypeError` lists every candidate signature
  along with the reason it did not match.

## Throwing from C++

Throw ordinary C++ exceptions from any bound function, method, constructor, property
accessor or `anybind::async` worker:

| C++ exception | JavaScript error |
| --- | --- |
| `anybind::type_error("...")` | `TypeError` |
| `anybind::js_error` | Recreates the original JS error class (`TypeError`, `RangeError`, or `Error` with the original `name` and `stack`) |
| Any other `std::exception` (`std::runtime_error`, `std::invalid_argument`, `std::out_of_range`, `std::range_error`, ...) | `Error` with `e.what()` as its message |
| `anybind::error_already_set` | Lets an already-pending JS exception propagate untouched |
| Any non-`std::exception` throw | `Error("unknown C++ exception")` |

```cpp
m.def("divide", [](double a, double b) {
  if (b == 0.0) throw std::range_error("division by zero");
  return a / b;
}, "a"_a, "b"_a);
```

### `anybind::js_error` across threads

When a JS callback invoked via
[`threadsafe_function::call_async`](async.md#js-exceptions-across-threads) (or blocking
`call`) throws, anybind catches the pending JS exception on the JS thread and stores its
`name()`, `message()` and `stack()` in an `anybind::js_error`. If your worker thread
rethrows or lets that `js_error` escape out of `anybind::async`, the returned `Promise`
rejects with the same error type and original stack trace.

## `anybind:` prefix

Error messages prefixed with `anybind:` indicate a mistake in the binding itself rather
than in a JavaScript caller's arguments — for example registering a class twice, returning
an empty handle or calling `unref()` off the JS thread.
