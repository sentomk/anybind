# anybind

> Bind to any runtime, but never return `any`.

**anybind** is a modern, header-only C++ binding library for **every runtime that implements
[Node-API](https://nodejs.org/api/n-api.html)**: Node.js, Electron, Bun, Deno, React Native
(via Node-API for Hermes), HarmonyOS ArkTS, and embedded JS engines. It is inspired by
[nanobind](https://github.com/wjakob/nanobind) and pybind11, and it generates accurate
TypeScript declarations straight from your C++ signatures.

## Example

```cpp
#include <anybind/anybind.h>

int add(int a, int b) { return a + b; }

ANYBIND_MODULE(example, m) {
  m.def("add", &add);
  m.def("greet", [](const std::string& who) { return "hello, " + who; });
}
```

```cmake
cmake_minimum_required(VERSION 3.21)
project(example CXX)
execute_process(COMMAND node -p "require('anybind').cmakeModule"
                OUTPUT_VARIABLE ANYBIND_CMAKE OUTPUT_STRIP_TRAILING_WHITESPACE)
include(${ANYBIND_CMAKE})
anybind_add_module(example example.cpp)
anybind_generate_dts(example)   # writes build/example.d.ts during the build
```

```js
const m = require("./build/example.node");
m.add(1, 2); // 3
m.add("1", 2); // TypeError: add(): argument 1: expected number, got string
```

```ts
// build/example.d.ts
export function add(arg0: number, arg1: number): number;
export function greet(arg0: string): string;
```

`anybind_generate_dts` compiles the binding for the build host with a recording Node-API
implementation and runs its initialization, so no JS runtime is needed and the addon itself
can be cross-compiled (the generator then runs through `CMAKE_CROSSCOMPILING_EMULATOR`, or
comes from a host build of the project). To read the declarations from a built addon
instead, run `npx anybind-stubgen build/example.node example.d.ts`.

## Classes

Export a default-constructible C++ class with `class_<T>`:

```cpp
struct Counter {
  static int default_step() { return 1; }
  void add(int delta) { count += delta; }
  int value() const { return count; }
  void set_value(int next) { count = next; }
  bool empty() const { return count == 0; }

 private:
  int count = 0;
};

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;
  anybind::class_<Counter>(m, "Counter")
      .def_static("defaultStep", &Counter::default_step)
      .def_property_readonly_static("initialValue", [] { return 0; })
      .def("add", &Counter::add, "delta"_a = Counter::default_step())
      .def_property("value", &Counter::value, &Counter::set_value)
      .def_property_readonly("empty", &Counter::empty);
}
```

Each `new Counter()` creates a separate native instance. The JavaScript wrapper owns
that instance and destroys it when collected or when its environment shuts down.
Instance methods live on the prototype and use the native instance supplied as `this`.
Call the static method as `Counter.defaultStep()`. Static methods can share a name
with instance methods and have their own overloads.
Register multiple methods under the same JavaScript name to expose overloads.
For an overloaded C++ member, use `static_cast` to select each member pointer.

```ts
export class Counter {
  constructor();
  static defaultStep(): number;
  static readonly initialValue: number;
  add(delta?: number): void;
  value: number;
  readonly empty: boolean;
}
```

Reading `counter.value` calls the getter and assigning `counter.value = 3` calls the
setter on that instance. A getter and setter with different JavaScript types generate
separate TypeScript `get` and `set` declarations.

A method or property accessor can also be a lambda or free function that takes the
instance as its first parameter (`T&`, `const T&`, `T*` or `const T*`, or the same for a
base class). This wraps C++ APIs that return results through out-parameters or take the
object as an argument, without a subclass:

```cpp
anybind::class_<RE2>(m, "RE2", anybind::init<std::string>{})
    .def("replace", [](const RE2& re, std::string text, const std::string& rewrite) {
      RE2::Replace(&text, re, rewrite);
      return text;
    })
    .def_property_readonly("groups", [](const RE2& re) { return re.NumberOfCapturingGroups(); });
```

The instance parameter is not part of the JavaScript signature: this declares
`replace(arg0: string, arg1: string): string`. A `const` instance parameter, like a `const`
member function, also accepts read-only instances.

Read a static property on the constructor, for example `Counter.initialValue`.
Use `def_property_readonly_static(name, getter)` for a read-only property or
`def_property_static(name, getter, setter)` for a writable one. The getter takes
no arguments and the setter takes the assigned value.

To bind a constructor with parameters, give its C++ argument types with
`init<Args...>{}`. Append overloads with `.def()`:

```cpp
struct Label {
  explicit Label(int id);
  Label(std::string text, int width);
};

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;
  anybind::class_<Label>(m, "Label", anybind::init<int>{}, "id"_a)
      .def(anybind::init<std::string, int>{}, "text"_a, "width"_a = 12);
}
```

This accepts `new Label(7)`, `new Label("intro")`, and `new Label("intro", 24)`.
Calls are positional. Names appear in diagnostics and in the generated declarations.
Argument conversion, default values and overload selection follow the same rules
as `m.def()`. To expose a zero-argument overload as well, add `.def(anybind::init<>{})`.

### Passing instances

Once a class is bound, functions, methods and constructors can take and return
it. Parameters accept instances of the class and its registered descendants,
including JavaScript subclasses.

| C++ parameter    | JavaScript argument   | Behaviour                             |
| ---------------- | --------------------- | ------------------------------------- |
| `T&`, `const T&` | an instance           | refers to the wrapped object, no copy |
| `T`              | an instance           | a copy                                |
| `T*`, `const T*` | an instance or `null` | `null` becomes `nullptr`              |

Register the base class first, then call `.base<Base>()` on the derived binding.
Here, `Shape` is a public, unambiguous base of `Circle`.

```cpp
anybind::class_<Shape>(m, "Shape").def("area", &Shape::area);
anybind::class_<Circle>(m, "Circle").base<Shape>();
```

In JavaScript, `new Circle() instanceof Shape` is true. Instances inherit
methods and accessors through `Shape.prototype`, and the constructor inherits
static members from `Shape`. A derived binding can override an inherited member.
The generated TypeScript declaration uses `export class Circle extends Shape`.
If the derived binding declares its own members, it extends `Shape` without
those names, so an override may change their types, as C++ name hiding allows.
`Circle` stays assignable to `Shape` while those members remain compatible.

### Ownership and lifetime

Choose a return policy immediately after the callable and before any named arguments.
For a writable property, put it after the setter. The policy applies to the getter.

| C++ return              | Default behaviour                                       |
| ----------------------- | ------------------------------------------------------- |
| `T*`                    | JS adopts the allocation.                               |
| `T&`, `const T&`        | JS gets an independent copy.                            |
| `T`, `T&&`              | The value moves into a new JS instance.                 |
| `std::unique_ptr<T, D>` | The wrapper takes the holder and preserves its deleter. |
| `std::shared_ptr<T>`    | The wrapper shares the existing control block.          |

Null pointers and empty smart pointers become JS `null`, with type `T | null`.
Transfer a fresh allocation only once. JS deletes it when the wrapper is collected.
For a direct pointer return, `return_value_policy::take_ownership` spells out the default.
Use `copy` for an independent copy and `move` to move the pointee into a new wrapper.

While a JS wrapper is live, returning the same native object with compatible
access and ownership reuses it. For example, a method that returns `*this` by
`reference` returns the receiver itself, including for JS subclasses. A return
through a registered C++ base can reuse a derived wrapper. The cache is weak
and local to each environment.

Read-only and writable views have separate identities. A return that needs a
more derived class than an existing wrapper, or a `shared_ptr` with a different
control block, also gets its own wrapper. Copies and moves into fresh native
objects have independent identities.

```cpp
using policy = anybind::return_value_policy;
anybind::class_<Document, std::shared_ptr<Document>>(m, "Document")
    .def_property_readonly("root", &Document::root, policy::reference_internal);
m.def("activeDocument", &active_document, policy::reference);
m.def("openDocument", &open_document);  // returns std::shared_ptr<Document>
```

Use `reference` for a borrowed pointer or lvalue reference whose native owner
will outlive every JS use. Use `reference_internal` on an instance method or
getter for a member of the receiver. The child wrapper keeps the JS receiver
alive, including through a chain of such returns. The C++ member must still
remain at a stable address. Borrowing a `const T` gives a read-only native view.
Setters, non-const methods and conversions to mutable references or pointers
raise a JS `TypeError` on this view.

`class_<T>` uses `std::unique_ptr<T>` for objects constructed by JS. Spell
this as `class_<T, std::unique_ptr<T>>` or select `class_<T, std::shared_ptr<T>>`
to allow C++ to retain a shared owner after a JS call. A `std::shared_ptr<T>`
parameter accepts a shared-held wrapper or `null`. Borrowed and unique-held
wrappers can be passed to C++ by pointer or reference. Unique ownership
transfers from C++ to JS through an rvalue `unique_ptr`. This also works for
elements of returned containers. Raw pointer elements and raw pointers passed
to JS callbacks are borrowed; use smart pointers to convey ownership there.

## Enums

Use `enum_<E>` to export the named values of a C++ enum:

```cpp
enum class Color { Red, Green };

ANYBIND_MODULE(example, m) {
  anybind::enum_<Color>(m, "Color").value("Red", Color::Red).value("Green", Color::Green);
}
```

JavaScript reads `Color.Red` as `0`. Members are enumerable and read-only.
Values must be safe JavaScript integers. Names with the same numeric value
are preserved as separate properties and share one literal in the generated type:

```ts
export declare const Color: {
  readonly Red: 0;
  readonly Green: 1;
};
export type Color = 0 | 1;
```

Bound functions can take and return the enum type. A C++ signature such as
`Color echo(Color color)` becomes `echo(color: Color): Color`. Both directions
accept only registered numeric values. An invalid argument raises a JavaScript
`TypeError`; a C++ value that is not registered raises an `Error` when it is
converted to JavaScript. The same membership check applies when a call uses a
native default, including an enum inside a container or a bound struct.

For bit flags, pass `anybind::flags`. Any integer in range of the underlying
type then converts in both directions, so combinations such as `Read | Write`
work, and the generated type is `number`:

```cpp
enum class Perm : uint32_t { Read = 1, Write = 2 };
anybind::enum_<Perm>(m, "Perm", anybind::flags).value("Read", Perm::Read).value("Write", Perm::Write);
```

## Text, binary data and time

Besides numbers, `bool`, containers, `std::optional`, `std::variant` and bound classes,
these types convert in parameters and results:

| C++                                                                  | JavaScript                                                                                | TypeScript                                            |
| -------------------------------------------------------------------- | ----------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| `std::string`, `std::string_view`                                    | string, as UTF-8                                                                          | `string`                                              |
| `std::u16string`, `std::u16string_view`                              | string, as UTF-16                                                                         | `string`                                              |
| `anybind::bytes`                                                     | any typed array, `DataView` or `ArrayBuffer` in (copied); a new `Uint8Array` out          | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out |
| `anybind::bytes_view`, `anybind::mutable_bytes_view`                 | any typed array, `DataView`, `ArrayBuffer` or `Buffer` in (zero-copy); `Uint8Array` out   | `ArrayBufferView \| ArrayBuffer` in, `Uint8Array` out |
| `anybind::typed_array<T>` (mutable or `const T`)                     | matching typed array in (zero-copy; `uint8_t` accepts `Buffer`); matching typed array out | `Int8Array`, `Uint8Array`, `Float32Array`, etc.       |
| `anybind::array_buffer`, `anybind::const_array_buffer`               | `ArrayBuffer` in (zero-copy); new `ArrayBuffer` out                                       | `ArrayBuffer`                                         |
| `std::map` / `std::unordered_map` with `std::string` or integer keys | plain object                                                                              | `Record<string, V>` / `Record<number, V>`             |
| `std::chrono::duration<Rep, Period>`                                 | number of milliseconds                                                                    | `number`                                              |
| `std::chrono::system_clock::time_point`                              | `Date`                                                                                    | `Date`                                                |

As with `std::string_view`, a `std::u16string_view` parameter must be top level, not
inside a container. Integer map keys must be written the way JavaScript writes them
(`"7"`, not `"07"`).

### Values that mean different things on each side

TypeScript checks that a value is a `number` or a `string`, not what it measures. These
mismatches compile and type-check, then give wrong results at run time, so handle them
in the binding:

- **String positions and lengths.** A `std::string` is UTF-8, so its offsets and `size()`
  count bytes, while JavaScript counts UTF-16 code units: `"é😀"` is 6 bytes but has
  length 3. Expose positions as JavaScript indices: take a `std::u16string`, or convert
  between the two in the binding. Code points (`char32_t`, ICU's `UChar32`) and
  user-visible characters differ again, since an emoji is two code units.
- **Text that is not valid Unicode.** Converting to UTF-8 replaces a lone surrogate in a
  JavaScript string with U+FFFD, and bytes that are not valid UTF-8 become U+FFFD on the
  way back. Pass binary data as `anybind::bytes`, never as `std::string`, and use
  `std::u16string` to keep any JavaScript string exactly.
- **Other encodings.** anybind always passes UTF-8 (or UTF-16). A library that expects
  Latin-1, a Windows code page or `wchar_t` (UTF-16 on Windows, UTF-32 elsewhere) needs a
  conversion in the binding. Unicode normalization (NFC vs. NFD) also changes bytes and
  lengths of the same text.
- **Sentinel values.** `std::string::npos` and `size_t(-1)` do not fit a JavaScript number
  and fail to convert. Return `std::optional`, which becomes `undefined`.
- **Index bases and ranges.** JavaScript uses zero-based indices and half-open ranges
  `[start, end)`. Convert one-based or inclusive conventions in the binding.
- **Time units.** Durations are always milliseconds in JavaScript, whatever the C++
  `Period`. Converting into an integer unit must be exact, so 1500 ms passed as
  `std::chrono::seconds` is a `TypeError`. A `Date` holds whole milliseconds, so finer
  parts of a `system_clock::time_point` are dropped. `time_t` is seconds: convert it with
  `system_clock::from_time_t`. Clocks other than `system_clock` have no `Date` equivalent.
- **64-bit integers.** Plain 64-bit integers convert to `number` only within the safe
  integer range; use `anybind::bigint<T>` for full precision.

### Zero-copy views

`bytes_view`, `typed_array<T>` and `array_buffer` point straight into JavaScript memory.
Nothing is copied, so they come with rules that the compiler cannot check:

- **A view is valid only during the call.** Do not store it or capture it in
  `anybind::async` or a thread. Copy what you keep into `anybind::bytes` or a
  `std::vector`.
- **JavaScript still owns the memory.** If the binding calls back into JavaScript while
  it holds a view, the callback can change the data, or transfer or detach the
  `ArrayBuffer` (`postMessage`, `ArrayBuffer.prototype.transfer`), which leaves the view
  dangling. A typed array backed by a `SharedArrayBuffer` can change at any time.
- **Integer element types match by size and signedness.** `typed_array<long>` and
  `typed_array<size_t>` take whichever typed array has the same width on the platform,
  so the TypeScript type can differ between 32-bit and 64-bit builds. Fixed-width types
  such as `int64_t` give the same declaration everywhere.

## Async work and threads

Return `anybind::async(...)` to run work on the Node-API thread pool. The function
returns a `Promise` at once, which resolves with the converted result, or rejects with
the error the work threw:

```cpp
m.def("checksum", [](anybind::bytes data) {
  return anybind::async("checksum", [data = std::move(data)] { return crc32(data); });
}, "data"_a);
```

```ts
export function checksum(data: ArrayBufferView | ArrayBuffer): Promise<number>;
```

The work runs on another thread while JavaScript keeps going, so it must own everything
it uses:

- **Capture copies, not views.** Take `std::string` or `anybind::bytes` parameters and
  move them into the lambda. Views, JS handles (`anybind::value`, `object`, `function`)
  and `std::function` callbacks from JavaScript must not be used off the JS thread.
- **Keep instances alive.** A method that captures `this` dangles once the JS object is
  collected. Hold the class in a `std::shared_ptr` (`class_<T, std::shared_ptr<T>>`),
  derive it from `std::enable_shared_from_this`, and capture `shared_from_this()`.
- **Do not call into JavaScript.** Report progress with a `threadsafe_function`.

To call JavaScript from other threads, take an `anybind::threadsafe_function<R(Args...)>`
parameter. It accepts a JS function and can be copied to any thread:

```cpp
m.def("watch", [](std::string path, anybind::threadsafe_function<void(std::string)> on_change) {
  std::thread([path, on_change = std::move(on_change)] {
    while (auto event = next_event(path)) on_change(*event);
  }).detach();
}, "path"_a, "onChange"_a);
```

- `call(args...)` queues a call and returns `false` if it was not queued. `try_call`
  never waits for room in a bounded queue. `call_async` returns a `std::future` of the
  callback's result. With a non-`void` result, `call` blocks until JavaScript returns,
  so it throws on the JS thread itself.
- Parameters get an unbounded queue. `threadsafe_function<Sig>::create(fn, max_queue_size)`
  makes a bounded one, where calls wait for room, except on the JS thread: only that
  thread empties the queue, so there calls fail instead of waiting forever.
- Arguments and results cross threads by value: views and JS handles are rejected at
  compile time.
- **Errors from the callback** reach C++ as `anybind::js_error`, with the original
  `name()`, `message()` and `stack()`. Thrown back to JavaScript, or rejecting an
  `anybind::async` Promise, it becomes the same kind of error (`TypeError` stays a
  `TypeError`) with the original stack.
- **The process stays alive** while any copy is held. Destroy the copies or call
  `release()` when done, or call `unref()` on the JS thread to let the process exit
  anyway.
- **Threads can outlive the environment.** When a Worker exits, its calls fail and
  return `false`, but the addon may then be unloaded under a thread that is still
  running. Stop and join your threads when the environment shuts down, for example in
  the destructor of a type held with `anybind::env_data<T>(env)`.

## Errors

Arguments that do not convert raise a `TypeError` that names the callee, the argument,
where inside it the problem is, what was expected and what was received:

```text
sumInts(): argument 1 (nums): element 2: expected an integer from -2147483648 to 2147483647, got 1.5
Counter.add(): expected at least 1 argument, got 0
Counter.count: expected number, got string
useLater(): argument 1 (later): expected Later, got Counter
```

- The callee is `fn()`, `Class.method()` or `new Class()`; property setters use
  `Class.property`. Functions C++ returns to JS have no name, so their messages start
  at the argument.
- Nested values add `element <i>` for arrays and tuples and `property '<key>'` for
  objects, structs and maps.
- `got` shows numbers, bigints, booleans, `undefined` and `null` by value, and anything
  else by its type: `string`, `array`, `object`, `Date`, `Uint8Array`, or the name of a
  bound class. Strings and object contents are never printed.
- Ranges are given in JS terms, such as `an integer from 0 to 255`.
- When no overload matches, the message lists every overload with the reason it did not
  match.

Exceptions thrown by bound C++ code become JS errors: `anybind::type_error` a
`TypeError`, an exception from a JS callback (`anybind::js_error`) the error it started
as, and any other `std::exception` an `Error` with its `what()` text. Messages that start
with `anybind:` report a mistake in the binding code rather than in the caller's
arguments.

## Documentation comments

Pass `anybind::doc("...")` directly after a bound callable, constructor signature,
property accessors or class name, and `"x"_a.doc("...")` for a parameter. They become
JSDoc comments in the generated `.d.ts`, so editors show them on hover:

```cpp
using namespace anybind::literals;

m.def("clamp", &clamp, anybind::doc("Limits a value to a range."),
      "value"_a, "max"_a.doc("Upper bound, inclusive.") = 1.0);

anybind::class_<Counter>(m, "Counter", anybind::doc("Counts steps."))
    .def("add", &Counter::add, anybind::doc("Adds a step."))
    .def_property_readonly("value", &Counter::value, anybind::doc("Current count."));
```

```ts
/**
 * Limits a value to a range.
 *
 * @param max Upper bound, inclusive.
 */
export function clamp(value: number, max?: number): number;
```

Each overload keeps its own comment. C++ comments are not carried over: the
preprocessor removes them before anybind sees the bindings.

## Design goals

- **Any runtime.** Uses only the ABI-stable Node-API C interface. No V8 internals, no
  `node-addon-api` dependency.
- **Never `any`.** TypeScript declarations are generated from C++ types.
- **Small and fast to compile.** Header-only, C++17, minimal template bloat.
- **Modern C++.** Zero-copy typed arrays, thread-pool work returned as Promises, and
  C++20 coroutines ↔ Promises (planned).

## Roadmap

The features planned for **0.1.0**, the first release meant for real use, are in
place: classes, STL types, `bigint`, callbacks, zero-copy buffers, async work,
thread-safe callbacks and consistent error messages. The release waits on its criteria:
three real libraries bound, CI across runtimes, a comparison with `node-addon-api`,
documentation and an API review. See
[ROADMAP.md](ROADMAP.md) for the full plan.

## Development

From a fresh checkout, use the Node.js version in `.nvmrc` and its bundled npm
(with nvm, run `nvm install` and `nvm use`). With Python 3 available, run:

```sh
npm run setup:dev
```

Setup checks Node.js and npm, installs the pinned native tools in `.venv`, and
runs `npm ci`. Run it again after a tool version or dependency changes.
Activate `.venv` in your development shell with `. .venv/bin/activate` on
POSIX or `.venv\Scripts\Activate.ps1` in Windows PowerShell.
For Visual Studio 2026 with CMake 3.31, use a Developer PowerShell and set
`$env:CMAKE_GENERATOR = 'NMake Makefiles'` before configuring a fresh build.

```sh
npm test            # builds the test addons and runs the suite
npm run check:dts   # type-checks the build-time declarations
npm run lint        # checks formatting and lint rules with Biome
npm run check:format  # checks C/C++ formatting with the pinned clang-format
npm run format:cpp    # formats the C/C++ sources with it
```

Setup enables the repository's pre-commit hook for this clone. If a custom
hooks path or existing hooks are present, setup prints how to chain the check.
The hook runs Biome on staged JS, TS, JSON and YAML files and clang-format on
added or modified C++ lines. Fix reported issues and stage the intended changes.
The hook uses the tools installed by setup, including when committing from an
IDE. Rerun setup if you move Node.js. If you move the checkout, recreate its
virtual environment at the new path.

Format C++ sources with `npm run format:cpp`, which uses the pinned clang-format;
an editor's own clang-format may produce different output. CI checks every C/C++
file with the pinned version. To keep `git blame` past formatting-only commits, run
`git config blame.ignoreRevsFile .git-blame-ignore-revs`. The CI declaration job
builds and tests with the contributor toolchain. The platform matrix also tests
the CMake and C++ compilers supplied by the runners.

Addon consumers require CMake ≥ 3.21, a C++17 compiler (MSVC or clang-cl on
Windows), and Node.js ≥ 18. Node-API headers come from the
[`node-api-headers`](https://github.com/nodejs/node-api-headers) package, so no
Node.js source headers need to be installed.

## License

[MIT](LICENSE)
