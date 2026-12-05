#include <anybind/anybind.h>
#include <stdint.h>

#include <cmath>
#include <stdexcept>
#include <string>

static int add(int a, int b) { return a + b; }

ANYBIND_MODULE(test_basic, m) {
  using namespace anybind::literals;
  m.def(
      "power", [](double base, int exp) { return std::pow(base, exp); }, anybind::arg("base"),
      anybind::arg("exp") = 2);
  m.def(
      "welcome",
      [](const std::string& who, const std::string& prefix) { return prefix + ", " + who; },
      "who"_a = "world", "prefix"_a = "hello");
  m.def(
      "formatTag",
      [](const std::string& prefix, int id, const std::string& suffix) {
        return prefix + std::to_string(id) + suffix;
      },
      "prefix"_a = "item-", "id"_a, "suffix"_a = "");
  m.def("add", &add);
  m.def("scale", [](double x, float k) { return x * k; });
  m.def("greet", [](const std::string& who) { return "hello, " + who; });
  m.def("negate", [](bool b) { return !b; });
  m.def("twice64", [](int64_t v) { return v * 2; });
  m.def("noop", [] {});
  m.def("fail", [] { throw std::runtime_error("boom"); });
  m.def("rejectArg", [](int) -> int { throw anybind::type_error("custom type error"); });
  m.def("next", [counter = 0]() mutable { return ++counter; });
  m.def(
      "keywords", [](int a, int b, int c, int d) { return a + b + c + d; }, "default"_a, "this"_a,
      "my-arg"_a, "2d"_a);
  // Export names that are reserved words or not identifiers get an aliased declaration.
  try {
    m.def("__anybind_dts__", [] {});
    throw std::logic_error("reserved declaration metadata name was accepted");
  } catch (const std::runtime_error& err) {
    if (std::string(err.what()).find("__anybind_dts__") == std::string::npos) throw;
  }
  m.def("__proto__", &add);
  m.def("delete", [](int v) { return v + 1; });
  m.def("my-fn", [](int v) { return v * 2; });
  m.def("my.fn", [](int v) { return v * 3; });
  m.def(
      "dupParams", [](int a, int b, int c, int d) { return a - b + c - d; }, "x"_a, "x"_a,
      "my-arg"_a, "my_arg"_a);
  m.def(
      "fits", [](float a, uint8_t b, int64_t c) { return a + b + c; }, "a"_a = 2, "b"_a = 255,
      "c"_a = -1);
  // Strict-mode ES reserved words must also be escaped in generated `.d.ts`.
  m.def("strictParams", [](int a, int b) { return a + b; }, "public"_a, "interface"_a);
  // `type_error` and `js_error` inherit from `std::runtime_error`; `bytes` ergonomics.
  static_assert(std::is_base_of_v<std::runtime_error, anybind::type_error>);
  static_assert(std::is_base_of_v<std::runtime_error, anybind::js_error>);
  static_assert(std::is_nothrow_copy_constructible_v<anybind::js_error>);
  static_assert(!std::is_copy_constructible_v<anybind::module_>);
  static_assert(!std::is_move_constructible_v<anybind::module_>);
  m.def("bytesFromView", [](anybind::bytes_view v) {
    anybind::bytes copy(v);
    if (copy.byte_length() != copy.size()) throw std::logic_error("byte_length mismatch");
    if (!copy.empty()) copy[0] = static_cast<uint8_t>(copy[0] + 1);
    return copy;
  });
}
