import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

const buildDir = fileURLToPath(new URL("../build", import.meta.url));

const dangle = /the view would dangle/;
const cases = [
  [1, "std::vector<std::string_view> parameter", dangle],
  [2, "std::variant with a std::string_view alternative", dangle],
  [3, "std::map with std::string_view values", dangle],
  [4, "std::array of std::optional<std::string_view>", dangle],
  [5, "struct field holding std::string_view", dangle],
  [
    6,
    "value::as<std::string_view>()",
    /must not be or contain std::string_view/,
  ],
  [
    7,
    "borrowing a temporary bound class",
    /borrowed return must be a pointer or lvalue reference/,
  ],
  [
    8,
    "an rvalue-reference parameter of a bound class",
    /cannot be an rvalue reference/,
  ],
  [9, "reference_internal without a receiver", /requires an instance receiver/],
  [10, "consuming unique ownership from JS", /unique_ptr cannot be taken/],
  [
    11,
    "a misplaced anybind::doc",
    /must come directly after the bound callable/,
  ],
  [
    12,
    "an instance callable without the instance parameter",
    /must take the instance as its first parameter/,
  ],
  [13, "returning a JS handle from anybind::async", /cannot return JS handles/],
  [
    14,
    "taking anybind::async_task as a parameter",
    /can only be returned to JavaScript as a Promise/,
  ],
  [
    15,
    "passing a non-owning view through threadsafe_function",
    /must be owning C\+\+ types/,
  ],
  [
    16,
    "returning threadsafe_function to JavaScript",
    /can only be converted from a JS function/,
  ],
  [17, "a typed_array of bool", /must be a supported TypedArray element type/],
  [
    18,
    "value::as<const std::string&>()",
    /cannot convert a JS value to a reference of a non-class type/,
  ],
  [
    19,
    "default value on a mutable bound-class reference parameter",
    /mutable bound-class reference parameter \(T&\) cannot have a default value/,
  ],
  [
    20,
    "return_value_policy::move on a const reference",
    /return_value_policy::move cannot move from a const object/,
  ],
  [
    21,
    "returning std::string_view from anybind::async",
    /worker tasks cannot return non-owning views/,
  ],
  [
    22,
    "returning nested bytes_view from anybind::async",
    /worker tasks cannot return non-owning views/,
  ],
  [
    23,
    "passing a raw pointer through threadsafe_function",
    /must be owning C\+\+ types/,
  ],
  [
    24,
    "returning std::function through threadsafe_function",
    /return type must be void or an owning C\+\+ value type/,
  ],
  [
    25,
    "std::function callback returning nested scoped JS handles",
    /cannot return containers or structs holding scoped JS handles/,
  ],
  [
    26,
    "std::function callback returning non-owning binary view",
    /cannot return non-owning binary views/,
  ],
  [
    27,
    "char parameter as JS number",
    /character types .* do not convert as JS numbers/,
  ],
  [
    28,
    "binding an ANYBIND_STRUCT type with class_<T>",
    /already has a specialized type_caster/,
  ],
  [
    29,
    "cv-qualified type in env_data<T>",
    /must be an unqualified object type/,
  ],
  [30, "cv-qualified type in ref<T>", /must be unqualified/],
];

function build(id) {
  return spawnSync(
    "cmake",
    ["--build", buildDir, "--target", `compile_fail_${id}`],
    { encoding: "utf8" },
  );
}

test("control: the same bindings with owning types compile", () => {
  const r = build(0);
  assert.equal(r.status, 0, `${r.stdout}\n${r.stderr}`);
});

for (const [id, label, message] of cases) {
  test(`rejects at compile time: ${label}`, () => {
    const r = build(id);
    assert.notEqual(r.status, 0, `compile_fail_${id} unexpectedly compiled`);
    assert.match(`${r.stdout}\n${r.stderr}`, message);
  });
}
