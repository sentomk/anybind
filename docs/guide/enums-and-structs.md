# Enums and Structs

anybind converts C++ enums into typed JavaScript constant objects and plain C++ structs
into plain JavaScript objects, with matching TypeScript declarations and no runtime class
overhead.

## Enums

Use `anybind::enum_<E>(m, "Name")` to export a C++ `enum` or `enum class`:

```cpp
enum class Color { Red, Green, Blue };

ANYBIND_MODULE(example, m) {
  anybind::enum_<Color>(m, "Color")
      .value("Red", Color::Red)
      .value("Green", Color::Green)
      .value("Blue", Color::Blue);
}
```

```ts
export declare const Color: {
  readonly Red: 0;
  readonly Green: 1;
  readonly Blue: 2;
};
export type Color = 0 | 1 | 2;
```

- Members are enumerable, read-only numeric properties (`Color.Red === 0`).
- Enum values must fit in the JavaScript safe integer range (`-(2^53 - 1)` to `2^53 - 1`).
- Multiple names with the same numeric value are kept as separate properties on the object
  and share one literal in the TypeScript union.
- The generated declarations use `declare const` plus a `type` alias rather than a
  TypeScript `enum`, so they work with `isolatedModules` and `--erasableSyntaxOnly`.

### Using registered enums in signatures

Once registered, `E` converts automatically in parameters, return values, containers,
optionals and struct fields:

```cpp
m.def("invert", [](Color c) { return c == Color::Red ? Color::Blue : Color::Red; }, "color"_a);
```

```ts
export function invert(color: Color): Color;
```

Both directions check membership:

- Passing a number that is not a registered member raises a JavaScript `TypeError`.
- Returning an unregistered C++ enumerator raises a JavaScript `Error`.
- The same check applies when a call uses a native default value, including an enum nested
  in a container or a bound struct.

### Bit flags

Pass `anybind::flags` when values are meant to be combined with bitwise OR:

```cpp
#include <stdint.h>

enum class Perm : uint32_t { Read = 1, Write = 2, Exec = 4 };

ANYBIND_MODULE(example, m) {
  anybind::enum_<Perm>(m, "Perm", anybind::flags)
      .value("Read", Perm::Read)
      .value("Write", Perm::Write)
      .value("Exec", Perm::Exec);
}
```

```ts
export declare const Perm: {
  readonly Read: 1;
  readonly Write: 2;
  readonly Exec: 4;
};
export type Perm = number;
```

With `anybind::flags`, any integer in range of the underlying type converts in both
directions (`Perm.Read | Perm.Write`), and the TypeScript type widens to `number`.

## Plain structs

Plain C++ structs can be converted by value to and from ordinary JavaScript objects with
`ANYBIND_STRUCT` or `ANYBIND_STRUCT_DEFAULTS`. Unlike [`class_<T>`](classes.md), a plain
struct has no native wrapper or prototype; JavaScript callers can pass object literals.

Invoke the macro at global scope:

```cpp
#include <anybind/anybind.h>

#include <optional>
#include <string>

struct User {
  std::string name;
  int age;
  std::optional<std::string> email;
};

ANYBIND_STRUCT(User, name, age, email);

ANYBIND_MODULE(example, m) {
  using namespace anybind::literals;
  m.def("describe", [](const User& u) { return u; }, "user"_a);
}
```

```ts
export function describe(user: { name: string; age: number; email?: string }): {
  name: string;
  age: number;
  email?: string;
};
```

- Non-`std::optional` fields are required when converting from JavaScript; a missing or
  `undefined` property raises a `TypeError` naming the property.
- `std::optional<T>` fields are optional on input (`undefined` or omitted becomes
  `std::nullopt`) and omitted from the returned object when empty.
- Inherited properties (for example getters on a prototype) are read, except built-ins
  inherited from `Object.prototype` such as `constructor` or `toString`.
- Nested structs, containers, enums and bound class instances are supported as field
  types. Non-owning string views (`std::string_view`, `std::u16string_view`) are rejected
  at compile time because their temporary storage would dangle.

### Structs with default member initializers

Use `ANYBIND_STRUCT_DEFAULTS` for option bags whose fields have C++ default values:

```cpp
struct FormatOptions {
  bool gfm = true;
  bool xhtml = false;
  int width = 80;
};

ANYBIND_STRUCT_DEFAULTS(FormatOptions, gfm, xhtml, width);
```

```ts
export function format(
  text: string,
  options?: { gfm?: boolean; xhtml?: boolean; width?: number },
): string;
```

- In parameter position, every field is optional in TypeScript. Any missing or `undefined`
  property keeps its C++ default initializer.
- In return position, non-`std::optional` fields remain required in TypeScript because C++
  always populates them.

### Manual `struct_traits` specialization

If a struct needs different JavaScript property names than its C++ member names,
specialize `anybind::struct_traits<T>` directly:

```cpp
struct Point {
  double x_coord;
  double y_coord;
};

namespace anybind {
template <>
struct struct_traits<Point> {
  static constexpr bool is_specialized = true;
  static constexpr bool has_defaults = false;
  static constexpr char kX[] = "x";
  static constexpr char kY[] = "y";

  static constexpr auto fields() {
    return std::make_tuple(make_field<kX>(&Point::x_coord),
                           make_field<kY>(&Point::y_coord));
  }
};
}  // namespace anybind
```

## Struct vs. class

| Use | When |
| --- | --- |
| `ANYBIND_STRUCT` / `ANYBIND_STRUCT_DEFAULTS` | Plain data, option bags, return records that callers pass as `{ ... }` literals. |
| `class_<T>` | Stateful objects, non-copyable native handles, methods, identity preservation, or resources needing deterministic native lifetime. |
