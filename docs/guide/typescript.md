# TypeScript Declarations

anybind generates `.d.ts` declarations directly from your C++ binding signatures, with no
`any`. Every function, overload, class, inheritance link, enum, struct, JSDoc comment,
typed array and `Promise<T>` is reflected in the output.

## Build-time generation (recommended)

In `CMakeLists.txt`, call `anybind_generate_dts` after `anybind_add_module`:

```cmake
anybind_add_module(example example.cpp)
anybind_generate_dts(example)  # writes ${CMAKE_CURRENT_BINARY_DIR}/example.d.ts
```

Or specify an explicit output path (and optionally strip runtime declaration code from the
`.node` binary):

```cmake
anybind_generate_dts(example
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/index.d.ts"
  STRIP_RUNTIME_DTS)
```

Passing `STRIP_RUNTIME_DTS` defines `ANYBIND_NO_RUNTIME_DTS=1` on `example` so the
compiled `.node` addon omits runtime declaration formatting and the `__anybind_dts__`
property (reducing compile time and binary size), while `example_stubgen` still builds
with declarations enabled to write `index.d.ts`.

### How build-time generation works

Instead of loading the compiled `.node` addon into Node.js, `anybind_generate_dts` builds
a small host executable (`<target>_stubgen`) linking your binding sources against a
recording Node-API implementation that needs no JavaScript engine. Running the executable
invokes your `ANYBIND_MODULE` initializer, records the declarations it builds, and writes
the `.d.ts` file.

- **Identical output:** the generated text matches `__anybind_dts__` at run time byte for
  byte.
- **Cross-compilation friendly:** when `CMAKE_CROSSCOMPILING` is set, the generator runs
  through `CMAKE_CROSSCOMPILING_EMULATOR` if configured; otherwise `anybind_generate_dts`
  skips generation and you take the `.d.ts` from a host build of the same project.
- **Unsupported init calls fail clearly:** any Node-API function not implemented by the
  recorder is stubbed so your binding links, and calling one during `ANYBIND_MODULE`
  initialization fails stub generation with a clear error message. (Calls inside bound
  functions are not executed during stub generation and work normally.)

## Runtime extraction (`anybind-stubgen`)

Every built addon also exposes its declarations as a non-enumerable `__anybind_dts__`
property. To extract them from an already-built `.node` binary:

```sh
npx anybind-stubgen build/example.node build/example.d.ts
```

Omit the second argument to print to stdout.

## Special names and built-in collisions

anybind handles JavaScript and TypeScript naming rules automatically:

- **Reserved words and non-identifiers:** exporting a function named `"delete"`, `"default"`
  or `"my-fn"` emits a private local declaration (`declare function __anybind_delete(...)`)
  followed by `export { __anybind_delete as delete };` (or `as "my-fn"`, supported in
  TypeScript 5.6+).
- **Built-in type names:** exporting a class named `Date`, `Promise`, `Record`,
  `Uint8Array`, `Float32Array`, `ArrayBuffer` or `ArrayBufferView` aliases the local
  declaration (`__anybind_Date`) and re-exports it under the requested name so references
  to built-in types elsewhere in the same `.d.ts` are not shadowed.
- **Forward references:** classes referenced in signatures declared before `class_<T>` is
  registered still resolve to their exported names. A class used in a signature but never
  bound with `class_<T>` is emitted as an explicit error marker in the `.d.ts` rather than
  silently falling back to `any`.
- **Enum compatibility:** enums emit `export declare const E: { ... }; export type E = ...;`
  which works with `isolatedModules` and TypeScript's `--erasableSyntaxOnly`.
- **Derived class overrides:** when a derived C++ class overrides an inherited member with
  a different signature, the generated `extends` clause uses `Omit` on the overridden
  keys so TypeScript accepts C++ name hiding while keeping compatible subclasses
  assignable to their base.

## JSDoc comments

Pass `anybind::doc("...")` after a callable, constructor signature, property accessors or
class name, and `"x"_a.doc("...")` on parameters:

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

`*/` sequences inside doc strings are escaped automatically so user text cannot close the
comment early.

## Structured type descriptors

Internally, every `type_caster<T>` declares a compile-time type tree `using ts = ...`
composed of internal descriptor nodes under `namespace anybind::detail::ts`:

- Primitives and built-ins: `void_`, `boolean`, `number`, `bigint`, `string`, `null`,
  `undefined`, `unknown`, `never`, `date`, `array_buffer`, `array_buffer_view`, and all
  typed array nodes (`int8_array`, `uint8_array`, `uint8_clamped_array`, `int16_array`,
  `uint16_array`, `int32_array`, `uint32_array`, `float32_array`, `float64_array`,
  `bigint64_array`, `biguint64_array`).
- Compound types: `literal<V>`, `array<T>`, `promise<T>`, `tuple<Ts...>`, `union_<Ts...>`,
  `record<K, V>`, `object<field<Name, Type, Opt>...>`, `function<R(Args...)>` (with
  `rest<T>`), `bound<T>`, and `io<In, Out>` for types whose TypeScript representation
  differs in parameter vs. return position.

The descriptor nodes and `type_caster` extension point are kept internal in 0.1.0 so they
can evolve before a public custom-caster API is stabilized.
