# RE2 (Regular Expressions)

Source: [`examples/re2`](https://github.com/sentomk/anybind/tree/main/examples/re2)

A full binding for Google's [RE2](https://github.com/google/re2) (`2024-07-02`, with
Abseil `20240722.0`), exposing `RE2`, `RE2::Options`, `RE2::Set`, enums, plain structs
and JSDoc comments in under 190 lines of C++.

## Build and run

From the repository root (after `npm ci`). The first build compiles Abseil as well:

```sh
cmake -S examples/re2 -B examples/re2/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/re2/build --config Release --parallel
node --expose-gc examples/re2/demo.mjs
```

The build writes TypeScript declarations to `examples/re2/build/re2.d.ts`.

## Highlights from `re2_binding.cpp`

### Non-copyable classes and `reference_internal`

`RE2` is neither copyable nor movable. anybind constructs it in place and binds its
`options()` getter with `return_value_policy::reference_internal`, which returns a
read-only `Options` wrapper that keeps the owning `RE2` alive:

```cpp
using policy = anybind::return_value_policy;

anybind::class_<RE2>(m, "RE2", doc("A compiled regular expression."),
                     anybind::init<std::string_view>{}, "pattern"_a)
    .def(anybind::init<std::string_view, const Options&>{}, "pattern"_a, "options"_a)
    .def_property_readonly("ok", &RE2::ok, doc("Whether the pattern compiled."))
    .def_property_readonly("options", &RE2::options, policy::reference_internal)
    .def_property_readonly("namedCapturingGroups", &RE2::NamedCapturingGroups)
    .def_property_readonly("capturingGroupNames", &RE2::CapturingGroupNames);
```

- `RE2::NamedCapturingGroups()` returns `const std::map<std::string, int>&` →
  `Record<string, number>`.
- `RE2::CapturingGroupNames()` returns `const std::map<int, std::string>&` →
  `Record<number, string>`.
- Mutating `re.options.maxMem = ...` raises a `TypeError` because the returned view is
  read-only (`const RE2::Options&`).

### Wrapping out-parameter APIs with instance-first lambdas

RE2 exposes several operations as static functions with in/out parameters such as
`RE2::Replace(&text, re, rewrite)` and `RE2::GlobalReplace(&text, re, rewrite)`.
Instance-first lambdas turn them into idiomatic JavaScript methods without subclassing
`RE2`:

```cpp
struct ReplaceResult {
  std::string text;
  int count;
};
ANYBIND_STRUCT(ReplaceResult, text, count);
```

```cpp
    .def("globalReplace", [](const RE2& re, std::string text, const std::string& rewrite) {
      int count = RE2::GlobalReplace(&text, re, rewrite);
      return ReplaceResult{std::move(text), count};
    }, "text"_a, "rewrite"_a)
```

Generated `.d.ts`:

```ts
  globalReplace(text: string, rewrite: string): { text: string; count: number };
```

### Nested optionals, enums and `RE2::Set`

- `match()` returns `std::optional<std::vector<std::optional<std::string>>>` →
  `(string | undefined)[] | undefined`.
- `Anchor`, `ErrorCode`, `CannedOptions` and `Encoding` are bound with `anybind::enum_`.
- `RE2::Set` binds multi-pattern matching with `add()`, `compile()` and `match()`.

## Known limitation

RE2 operates on UTF-8 (or Latin-1) byte offsets rather than JavaScript UTF-16 code-unit
indices. For non-ASCII text, `match(text, start, end)` takes UTF-8 byte offsets; a
production wrapper exposing JS string indices would convert offsets with `std::u16string`
(see [Semantic pitfalls](../reference/types.md#semantic-pitfalls-across-the-boundary)).
