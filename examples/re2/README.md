# RE2 example

An [anybind](../../README.md) binding for [RE2](https://github.com/google/re2)
(`2024-07-02`, with abseil `20240722.0`). It binds RE2's classes, enums and options,
and its regex sets, with JSDoc comments in the generated declarations.

## Build and run

From the repository root (after `npm ci`). The first build also compiles abseil, which
takes a few minutes:

```sh
cmake -S examples/re2 -B examples/re2/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/re2/build
node --expose-gc examples/re2/demo.mjs
```

The build writes the TypeScript declarations to `examples/re2/build/re2.d.ts`.

## What the binding shows

- **Classes that cannot be copied.** `RE2` (which cannot be moved either) and `RE2::Set`
  are constructed in place and owned by their JS objects.
- **Borrowed views.** `re.options` returns a read-only view of the options inside the
  `RE2`, and the view keeps that `RE2` alive.
- **Enums, `std::optional`, containers, maps and plain structs** in parameters and results,
  including a nested `std::optional` inside a `std::vector` and the integer-keyed
  `std::map<int, std::string>` from `CapturingGroupNames()`.
- **Methods written as lambdas.** RE2 returns results through out-parameters
  (`Replace(&text, ...)`) and puts several operations in static functions that take the
  regex (`RE2::FullMatch(text, re)`). Lambdas that take the `RE2` first turn these into
  ordinary JS methods.

## Limitations

- **Offsets are UTF-8 bytes.** RE2 only matches UTF-8 (or Latin-1) text, so
  `match(text, start, end)` takes byte offsets, not JavaScript string indices, and they
  differ for non-ASCII text. A binding that exposes JavaScript indices would take a
  `std::u16string` and map between the two encodings itself.
