# Ownership and Lifetime

When a C++ object crosses into JavaScript, one side has to know who frees it and when.
anybind defaults to safe ownership rules modeled on pybind11 and nanobind, and lets you
opt into borrowing or shared ownership when you need them.

## Default return behavior (`automatic`)

Every bound function, method or property getter uses `return_value_policy::automatic`
unless you specify another policy:

| C++ return | Default behavior | TypeScript |
| --- | --- | --- |
| `T*` | JS adopts the heap allocation and `delete`s it on GC / env shutdown. | `T \| null` |
| `T&`, `const T&` | JS receives an independent copy of `T`. | `T` |
| `T`, `T&&` | `T` moves into a new JS-owned instance. | `T` |
| `std::unique_ptr<T, D>` | JS takes the holder and preserves its custom deleter `D`. | `T \| null` |
| `std::shared_ptr<T>` | JS shares the existing control block. | `T \| null` |

Null pointers and empty smart pointers become JS `null`. Transfer a raw `new T(...)`
pointer only once; if C++ keeps owning it, pick a borrowing policy below.

## Return value policies

Pass a policy from `anybind::return_value_policy` directly after the callable (and after
an optional `anybind::doc`), before any `arg` names. For a writable property, put it after
the setter; it applies to the getter.

```cpp
using policy = anybind::return_value_policy;

anybind::class_<Document, std::shared_ptr<Document>>(m, "Document")
    .def_property_readonly("root", &Document::root, policy::reference_internal);

m.def("activeDocument", &active_document, policy::reference);
m.def("cloneDocument", &active_document, policy::copy);
```

| Policy | Applies to | Behavior |
| --- | --- | --- |
| `automatic` | Any bound class return | Default table above. |
| `take_ownership` | `T*` | JS adopts and deletes the pointer. |
| `copy` | `T*`, `T&`, `const T&` | Constructs a fresh copy owned by JS. |
| `move` | `T*`, `T&` | Moves the pointee into a fresh JS-owned instance. |
| `reference` | `T*`, `T&`, `const T*`, `const T&` | Borrows without deleting; native owner must outlive JS uses. |
| `reference_internal` | Instance method / getter returning pointer or lvalue ref | Borrows and keeps the JS receiver alive until the returned wrapper is collected. |

Invalid combinations fail to compile, including:

- applying a return policy to a non-class return or a `void` function,
- borrowing a temporary (`return Foo{};` with `reference` or `reference_internal`),
- using `reference_internal` on a free function or static method with no receiver.

## Borrowing (`reference` and `reference_internal`)

- Use **`reference`** for a singleton, static or long-lived object whose native owner is
  guaranteed to outlive every JavaScript reference.
- Use **`reference_internal`** on an instance method or getter that returns a pointer or
  reference to a sub-object owned by `this`. The child wrapper holds a hidden property
  pointing to the receiver, so JavaScript's garbage collector will not collect the parent
  while the child is reachable — including through chains of `reference_internal` returns.
  The C++ member must still stay at a stable address (for example, do not return a
  `reference_internal` into a `std::vector` that may reallocate).
- Borrowing a **`const T*` or `const T&`** produces a **read-only view**. Calling a
  non-`const` method, property setter, or passing it to a mutable `T&` / `T*` parameter
  raises a JavaScript `TypeError`.

## Holders: `unique_ptr` and `shared_ptr`

By default, `anybind::class_<T>` stores JS-constructed instances in `std::unique_ptr<T>`.
You can choose `std::shared_ptr<T>` as the second template argument when C++ also needs to
keep the object alive after a JavaScript call returns (for instance, across
[async thread-pool work](async.md)):

```cpp
struct Engine : std::enable_shared_from_this<Engine> {
  // ...
};

anybind::class_<Engine, std::shared_ptr<Engine>>(m, "Engine")
    .def("runAsync", [](Engine& self, anybind::bytes input) {
      auto keep = self.shared_from_this();
      return anybind::async([keep = std::move(keep), input = std::move(input)] {
        return keep->run(input);
      });
    });
```

- A `std::shared_ptr<T>` parameter accepts any JS instance whose holder is a `shared_ptr`
  (or `null`), and rejects `unique_ptr`-held or borrowed wrappers with a `TypeError`.
- A `std::unique_ptr<T>` parameter is rejected at compile time because JavaScript cannot
  relinquish ownership of a live wrapper; take `T&`, `const T&` or `std::shared_ptr<T>`
  instead.
- Returning `std::unique_ptr<T, D>` transfers ownership from C++ to JS, including inside
  containers (`std::vector<std::unique_ptr<T>>`) and `std::optional`.
- Raw pointer elements in containers and raw pointers passed to JS callbacks are always
  borrowed; use smart pointers when transferring ownership there.

## Object identity

While a JavaScript wrapper is alive, returning the same native instance with compatible
access and ownership reuses the existing wrapper:

- A method returning `*this` with `policy::reference` returns the exact JS receiver
  (`obj.self() === obj`), including for JavaScript subclasses.
- Returning a derived object through a registered base pointer or reference reuses the
  derived JS wrapper.
- The identity cache is weak (it does not prevent garbage collection) and local to each
  Node-API environment (Worker threads stay isolated).

A new wrapper is created when reuse would change semantics:

- read-only views and mutable wrappers keep separate identities,
- a return requiring a more derived class than an existing wrapper gets its own wrapper,
- two `std::shared_ptr`s with distinct control blocks keep separate identities,
- `copy` and `move` always produce fresh objects with independent identities.

## Environment shutdown

When a Node.js process or `Worker` exits, Node-API runs finalizers for all remaining JS
wrappers and destroys per-environment `anybind::env_data<T>` in reverse creation order.
Each native instance is destroyed at most once.
