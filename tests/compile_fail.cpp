/*
 * Each ANYBIND_CF_CASE 1..12 must fail to compile. Cases 1..6: converting JS
 * into a std::string_view that is not a top-level parameter would dangle.
 * Case 7: borrowing from a temporary bound-class value. Case 8: an rvalue-reference
 * parameter of a bound class. Cases 9 and 10: a missing parent for a borrowed
 * view and an attempt to take unique ownership from JS. Case 11: an anybind::doc
 * after the arg specifications instead of directly after the callable. Case 12: a
 * callable bound as an instance method without taking the instance first. Cases
 * 13 and 14: returning a JS handle from `anybind::async` and taking an
 * `anybind::async_task` as a parameter. Cases 15 and 16: passing a non-owning
 * view through `anybind::threadsafe_function` and returning one to JS. Case 17:
 * a `typed_array` of `bool`, which no typed array holds. Case 18:
 * `value::as<const std::string&>()` (dangling reference to non-class type).
 * Case 19: default value on a mutable bound-class reference parameter (`T&`).
 * Case 20: `return_value_policy::move` on a `const T&`. Cases 21 and 22:
 * returning a `std::string_view` or nested `bytes_view` from `anybind::async`.
 * Cases 23 and 24: passing a raw pointer or returning `std::function` through
 * `anybind::threadsafe_function`. Cases 25 and 26: returning nested scoped JS
 * handles or a non-owning binary view from a `std::function` callback. Case 27:
 * binding `char` as a JS number. Case 28: binding an `ANYBIND_STRUCT` type with
 * `class_<T>`. Cases 29 and 30: cv-qualified types in `env_data<T>` and `ref<T>`.
 * Case 0 is the control: the same bindings with owning std::string compile.
 * Built on demand by tests/compile_fail.test.mjs (targets are EXCLUDE_FROM_ALL).
 */
#include <anybind/anybind.h>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#if ANYBIND_CF_CASE == 0
using text_t = std::string;
#else
using text_t = std::string_view;
#endif

struct Bound {};
struct Text {
  std::string value;
};

#if ANYBIND_CF_CASE == 0 || ANYBIND_CF_CASE == 5 || ANYBIND_CF_CASE == 28
struct Holder {
  std::vector<text_t> parts;
};
ANYBIND_STRUCT(Holder, parts);
#endif

ANYBIND_MODULE(compile_fail, m) {
#if ANYBIND_CF_CASE == 0
  m.def("f1", [](std::vector<text_t> v) { return v.size() > 0; });
  m.def("f2", [](std::variant<text_t, int> v) { return v.index(); });
  m.def("f3", [](const std::map<std::string, text_t>& v) { return v.empty(); });
  m.def("f4", [](std::array<std::optional<text_t>, 2> v) { return v[0].has_value(); });
  m.def("f5", [](const Holder& h) { return h.parts.empty(); });
  m.def("f6", [](anybind::value v) { return v.as<text_t>().size() > 0; });
  anybind::class_<Bound>(m, "Bound");
  m.def("f7", [](Bound& b) -> Bound& { return b; });
  m.def("f8", [](const Bound&) {});
  m.def("f9", [](int x) { return x; }, anybind::doc("Returns x."), anybind::arg("x"));
  anybind::class_<Text>(m, "Text").def("size", [](const Text& t) { return t.value.size(); });
  m.def("f10", [] { return anybind::async([] { return 42; }); });
  m.def("f11", [](anybind::threadsafe_function<void(anybind::bytes)>) {});
#elif ANYBIND_CF_CASE == 1
  m.def("f", [](std::vector<std::string_view> v) { return v.size() > 0; });
#elif ANYBIND_CF_CASE == 2
  m.def("f", [](std::variant<std::string_view, int> v) { return v.index(); });
#elif ANYBIND_CF_CASE == 3
  m.def("f", [](const std::map<std::string, std::string_view>& v) { return v.empty(); });
#elif ANYBIND_CF_CASE == 4
  m.def("f", [](std::array<std::optional<std::string_view>, 2> v) { return v[0].has_value(); });
#elif ANYBIND_CF_CASE == 5
  m.def("f", [](const Holder& h) { return h.parts.empty(); });
#elif ANYBIND_CF_CASE == 6
  m.def("f", [](anybind::value v) { return v.as<std::string_view>().size() > 0; });
#elif ANYBIND_CF_CASE == 7
  anybind::class_<Bound>(m, "Bound");
  m.def("f", [] { return Bound{}; }, anybind::return_value_policy::reference);
#elif ANYBIND_CF_CASE == 8
  anybind::class_<Bound>(m, "Bound");
  m.def("f", [](Bound&&) {});
#elif ANYBIND_CF_CASE == 9
  m.def(
      "f", [](Bound& b) -> Bound& { return b; }, anybind::return_value_policy::reference_internal);
#elif ANYBIND_CF_CASE == 10
  m.def("f", [](std::unique_ptr<Bound>) {});
#elif ANYBIND_CF_CASE == 11
  m.def("f", [](int x) { return x; }, anybind::arg("x"), anybind::doc("Returns x."));
#elif ANYBIND_CF_CASE == 12
  anybind::class_<Text>(m, "Text").def("size", [](int x) { return x; });
#elif ANYBIND_CF_CASE == 13
  m.def("f", [] { return anybind::async([] { return anybind::value{}; }); });
#elif ANYBIND_CF_CASE == 14
  m.def("f", [](anybind::async_task<int>) {});
#elif ANYBIND_CF_CASE == 15
  m.def("f", [](anybind::threadsafe_function<void(anybind::bytes_view)>) {});
#elif ANYBIND_CF_CASE == 16
  m.def("f", [] { return anybind::threadsafe_function<void(int)>{}; });
#elif ANYBIND_CF_CASE == 17
  m.def("f", [](anybind::typed_array<bool> v) { return v.size(); });
#elif ANYBIND_CF_CASE == 18
  m.def("f", [](anybind::value v) { return v.as<const std::string&>().size(); });
#elif ANYBIND_CF_CASE == 19
  anybind::class_<Bound>(m, "Bound");
  m.def("f", [](Bound&) {}, anybind::arg("b") = Bound{});
#elif ANYBIND_CF_CASE == 20
  anybind::class_<Bound>(m, "Bound");
  m.def("f", [](const Bound& b) -> const Bound& { return b; }, anybind::return_value_policy::move);
#elif ANYBIND_CF_CASE == 21
  m.def("f", [] { return anybind::async([]() -> std::string_view { return "hi"; }); });
#elif ANYBIND_CF_CASE == 22
  m.def("f",
        [] { return anybind::async([]() -> std::vector<anybind::bytes_view> { return {}; }); });
#elif ANYBIND_CF_CASE == 23
  m.def("f", [](anybind::threadsafe_function<void(Bound*)>) {});
#elif ANYBIND_CF_CASE == 24
  m.def("f", [](anybind::threadsafe_function<std::function<void()>()>) {});
#elif ANYBIND_CF_CASE == 25
  m.def("f", [](std::function<std::vector<anybind::value>()>) {});
#elif ANYBIND_CF_CASE == 26
  m.def("f", [](std::function<anybind::bytes_view()>) {});
#elif ANYBIND_CF_CASE == 27
  m.def("f", [](char c) { return c; });
#elif ANYBIND_CF_CASE == 28
  anybind::class_<Holder>(m, "Holder");
#elif ANYBIND_CF_CASE == 29
  (void)anybind::env_data<const Bound>(m.env());
#elif ANYBIND_CF_CASE == 30
  anybind::ref<const anybind::value> r;
  (void)r;
#else
#error "ANYBIND_CF_CASE must be 0..30"
#endif
}
