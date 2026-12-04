# Functions

`m.def(name, callable, ...)` exports a function on the module. The callable can be a free
function, a function pointer, a lambda or any other callable object, and `m.def` can be
called several times with the same name to export overloads.

```cpp
#include <anybind/anybind.h>

double scale(double value, double factor) { return value * factor; }

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;

  m.def("scale", &scale, "value"_a, "factor"_a = 2.0);
  m.def("version", [] { return std::string("1.0"); });
  m.def("log", [](const std::string& line) { std::puts(line.c_str()); }, "line"_a);
}
```

```ts
export function scale(value: number, factor?: number): number;
export function version(): string;
export function log(line: string): void;
```

Parameters and return values convert as described in
[Type Conversions](../reference/types.md). A `void` result becomes `undefined`.

## Order of the extra arguments

After the callable, `m.def` takes, in this order:

1. an optional [`anybind::doc("...")`](#doc-comments) summary,
2. an optional [return value policy](ownership.md#return-value-policies),
3. one `arg` per C++ parameter.

```cpp
m.def("root", &root, anybind::doc("The tree's root node."),
      anybind::return_value_policy::reference, "tree"_a);
```

## Named parameters

Name parameters with the `_a` literal from `anybind::literals`, or with
`anybind::arg("name")`. Give either all parameters a name or none. Names appear in
error messages and in the generated declarations; unnamed parameters are called `arg0`,
`arg1` and so on. Calls are always positional: JavaScript has no keyword arguments.

```cpp
using namespace anybind::literals;
m.def("clamp", &clamp, "value"_a, "lo"_a, "hi"_a);
m.def("clamp2", &clamp, anybind::arg("value"), anybind::arg("lo"), anybind::arg("hi"));
```

## Default values

Assign a default to an `arg` to make the parameter optional:

```cpp
m.def("pad", &pad, "text"_a, "width"_a = 8, "fill"_a = std::string(" "));
```

```ts
export function pad(text: string, width?: number, fill?: string): string;
```

- A missing argument, or an explicit `undefined`, uses the default. `pad("a", undefined, "-")`
  uses the default width.
- A parameter with a default may come before a required one. It stays positional: the
  caller passes `undefined` to use the default, and the declaration spells the type as
  `T | undefined` instead of making it optional.
- Defaults are C++ values, converted when the module loads. A default that the
  parameter type cannot hold exactly, such as `"x"_a = 1.9` for an `int`, makes the
  module fail to load instead of silently truncating.

A `std::optional<T>` parameter accepts `undefined` too. Give it the default
`std::nullopt` to make it optional:

```cpp
m.def("find", &find, "text"_a, "limit"_a = std::nullopt);  // std::optional<size_t> limit
```

```ts
export function find(text: string, limit?: number | undefined): number | undefined;
```

## Extra arguments

As in JavaScript, arguments beyond the declared parameters are ignored. This lets bound
functions be passed straight to APIs such as `Array.prototype.map`, which pass extra
arguments:

```js
["a", "b"].map(m.greet); // ["hello, a", "hello, b"]
```

Too few arguments raise a `TypeError`: `pad(): expected at least 1 argument, got 0`.

## Overloads

Define the same name more than once to export overloads. Each becomes a TypeScript
overload signature:

```cpp
m.def("describe", [](int) { return std::string("int"); }, "value"_a);
m.def("describe", [](double) { return std::string("double"); }, "value"_a);
m.def("describe", [](const std::string&) { return std::string("string"); }, "value"_a);
```

```ts
export function describe(value: number): string;
export function describe(value: string): string;
```

Overloads whose declarations would be identical, such as the `int` and `double` versions
above, appear once in the `.d.ts`.

A call picks the first overload whose parameters all convert:

1. Overloads that use every argument passed are tried first, in declaration order.
2. Then overloads that would ignore extra arguments, fewest ignored first.

So `describe(1)` picks `int` and `describe(1.5)` falls through to `double`. Declare the
most specific overload first. When nothing matches, the `TypeError` lists every overload
with the reason it did not match.

For an overloaded C++ function, select each one with `static_cast`:

```cpp
m.def("area", static_cast<double (*)(const Circle&)>(&area), "shape"_a);
m.def("area", static_cast<double (*)(const Square&)>(&area), "shape"_a);
```

## Doc comments

`anybind::doc("...")` after the callable adds a JSDoc summary, and `"x"_a.doc("...")`
documents a parameter. Editors show them on hover:

```cpp
m.def("clamp", &clamp, anybind::doc("Limits a value to a range."),
      "value"_a, "max"_a.doc("Upper bound, inclusive.") = 1.0);
```

```ts
/**
 * Limits a value to a range.
 *
 * @param max Upper bound, inclusive.
 */
export function clamp(value: number, max?: number): number;
```

Each overload keeps its own comment. C++ comments are not carried over: the preprocessor
removes them before anybind sees the bindings.

## Throwing errors

Exceptions thrown by the callable become JavaScript errors. Throw
`anybind::type_error` for a `TypeError`; any other `std::exception` becomes an `Error`
with its `what()` text. See [Errors](errors.md).

## State per environment

A module is initialized once per JavaScript environment: once in the main thread and
once in each Worker that loads it. Global variables are shared between them, and
between threads. Keep per-environment state in `anybind::env_data<T>(env)`, which is
created on first use and destroyed when that environment shuts down:

```cpp
struct Cache {
  std::map<std::string, int> hits;
};

ANYBIND_MODULE(example, m) {
  m.def("hit", [env = m.env()](const std::string& key) {
    return ++anybind::env_data<Cache>(env).hits[key];
  });
}
```

Call `env_data` only on the JS thread that owns `env`. anybind reserves
`napi_set_instance_data` for its own registry.
