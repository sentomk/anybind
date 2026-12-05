# Classes

`anybind::class_<T>(m, "Name", ...)` exports a C++ class as a JavaScript class. Each
`new Name()` creates a native `T` that the JavaScript object owns; it is destroyed when
the object is garbage-collected or when its environment shuts down.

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

```js
const c = new Counter();
c.add(); // uses the default step
c.value = 10; // calls set_value
c.empty; // false
Counter.defaultStep(); // 1
```

## Constructors

Without constructor arguments, `class_<T>` binds `T`'s default constructor. To bind a
constructor with parameters, pass its argument types as `anybind::init<Args...>{}`,
followed by its `arg` names. Append more constructor overloads with `.def()`:

```cpp
struct Label {
  explicit Label(int id);
  Label(std::string text, int width);
};

anybind::class_<Label>(m, "Label", anybind::init<int>{}, "id"_a)
    .def(anybind::init<std::string, int>{}, "text"_a, "width"_a = 12);
```

This accepts `new Label(7)`, `new Label("intro")` and `new Label("intro", 24)`.
Constructors use the same argument conversion, defaults and
[overload selection](functions.md#overloads) as functions. To also keep a zero-argument
constructor, add `.def(anybind::init<>{})`.

Classes that can be neither copied nor moved work too: the object is constructed in
place.

### Non-constructible and abstract classes (`anybind::no_init`)

To bind an abstract base class or a handle type created only by factory functions, pass
`anybind::no_init`:

```cpp
anybind::class_<Shape>(m, "Shape", anybind::no_init).def("area", &Shape::area);
anybind::class_<Circle>(m, "Circle", anybind::init<double>{}, "radius"_a).base<Shape>();
```

Calling `new Shape()` from JavaScript — or calling `super()` from a JavaScript subclass
extending `Shape` — throws `TypeError: Shape: Illegal constructor`, because there is no
native constructor to back the object. Instances can only be created by C++ factory
functions or by bound C++ derived classes registered with `.base<Shape>()`. The generated
declaration emits `protected constructor();` so those bound derived classes can extend
`Shape` in TypeScript while direct `new Shape()` calls are rejected.

## Methods

`.def(name, &T::method, ...)` binds an instance method. `const` methods are fine, and
methods live on the prototype, so JavaScript subclasses inherit them. Defining the same
name again adds an overload; select overloaded member functions with `static_cast`:

```cpp
anybind::class_<Canvas>(m, "Canvas")
    .def("draw", static_cast<void (Canvas::*)(const Line&)>(&Canvas::draw), "line"_a)
    .def("draw", static_cast<void (Canvas::*)(const Circle&)>(&Canvas::draw), "circle"_a);
```

### Methods written as lambdas

A method or property accessor can also be a lambda or free function that takes the
instance as its **first** parameter: `T&`, `const T&`, `T*` or `const T*`, or the same for
a registered base class. This wraps C++ APIs that return results through out-parameters
or take the object as an argument, without writing a subclass:

```cpp
anybind::class_<RE2>(m, "RE2", anybind::init<std::string>{})
    .def("replace", [](const RE2& re, std::string text, const std::string& rewrite) {
      RE2::Replace(&text, re, rewrite);
      return text;
    })
    .def_property_readonly("groups", [](const RE2& re) { return re.NumberOfCapturingGroups(); });
```

The instance parameter is not part of the JavaScript signature: this declares
`replace(arg0: string, arg1: string): string`. A `const` instance parameter, like a
`const` member function, also accepts read-only instances (see
[read-only views](ownership.md#borrowing-reference-and-reference_internal)).

## Properties

| Binding | JavaScript | TypeScript |
| --- | --- | --- |
| `.def_property(name, getter, setter)` | read and assign `obj.name` | `name: T` |
| `.def_property_readonly(name, getter)` | read `obj.name` | `readonly name: T` |
| `.def_property_static(name, getter, setter)` | read and assign `Class.name` | `static name: T` |
| `.def_property_readonly_static(name, getter)` | read `Class.name` | `static readonly name: T` |

Getters and setters can be member functions or instance-first lambdas. Static getters
take no arguments, and static setters take the assigned value. When the getter's result
type and the setter's parameter type map to different TypeScript types, the declaration
uses separate `get` and `set` accessors.

## Static methods

`.def_static(name, callable, ...)` adds a method to the constructor, called as
`Counter.defaultStep()`. A static method may share its name with an instance method, and
static methods have their own overloads.

## Passing instances

Once a class is bound, functions, methods and constructors can take and return it.
Parameters accept instances of the class and of its registered descendants, including
JavaScript subclasses.

| C++ parameter | JavaScript argument | Behaviour |
| --- | --- | --- |
| `T&`, `const T&` | an instance | refers to the wrapped object, no copy |
| `T` | an instance | a copy |
| `T*`, `const T*` | an instance or `null` | `null` becomes `nullptr` |
| `std::shared_ptr<T>` | an instance held by `shared_ptr`, or `null` | shares ownership |

Instances also work inside containers, `std::optional` and structs. How returned
objects are owned is covered in [Ownership and Lifetime](ownership.md).

## Inheritance

Register the base class first, then call `.base<Base>()` on the derived binding.
`Base` must be a public, unambiguous base of the class; one registered base per class is
supported.

```cpp
anybind::class_<Shape>(m, "Shape").def("area", &Shape::area);
anybind::class_<Circle>(m, "Circle", anybind::init<double>{}, "radius"_a).base<Shape>();
```

```ts
export class Shape {
  constructor();
  area(): number;
}
export class Circle extends Shape {
  constructor(radius: number);
}
```

- `new Circle(1) instanceof Shape` is true, and functions that take a `Shape&` accept a
  `Circle`.
- Instances inherit methods and accessors through `Shape.prototype`, and the constructor
  inherits static members from `Shape`.
- A derived binding can override an inherited member, even with a different type, as
  C++ name hiding allows. `Circle` stays assignable to `Shape` while the overriding
  members remain compatible.

JavaScript classes can extend bound classes. `super()` constructs the native object, and
the subclass's instances are accepted wherever the bound class is.

## Doc comments

`anybind::doc("...")` after the class name documents the class, and works after any
method, constructor signature or property accessors:

```cpp
anybind::class_<Counter>(m, "Counter", anybind::doc("Counts steps."))
    .def("add", &Counter::add, anybind::doc("Adds a step."))
    .def_property_readonly("value", &Counter::value, anybind::doc("Current count."));
```
