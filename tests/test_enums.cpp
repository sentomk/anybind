#include <anybind/anybind.h>
#include <stdint.h>

#include <array>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace {

enum class Color : int { Red = -1, Green = 2, Alias = Green };
enum Limit : uint64_t { Max = 9007199254740991ULL, TooLarge = UINT64_MAX };
enum class Flag : bool { Off, On };
enum class Empty {};
struct Other {};
struct Palette {
  Color color = static_cast<Color>(0);
};

// Make a single nested default exercise every built-in container caster.
using Colors = std::unordered_map<
    std::string,
    std::map<std::string, std::vector<std::array<std::variant<int, std::optional<Color>>, 1>>>>;

template <typename Error, typename F>
void expect_rejected(F attempt) {
  try {
    attempt();
  } catch (const Error&) {
    return;
  }
  throw std::logic_error("invalid enum binding accepted");
}

}  // namespace

ANYBIND_STRUCT_DEFAULTS(Palette, color);

ANYBIND_MODULE(test_enums, m) {
  using namespace anybind::literals;
  m.def("echoColor", [](Color color) { return color; }, "color"_a);
  auto read_color = [](Color color) { return static_cast<int>(color); };
  m.def("defaultColor", read_color, "color"_a = Color::Green);
  m.def("invalidDefaultColor", read_color, "color"_a = static_cast<Color>(0));
  Colors colors;
  colors["group"]["shades"].push_back({std::optional<Color>{static_cast<Color>(0)}});
  m.def("paletteSize", [](const Colors& entries) { return entries.size(); }, "entries"_a = colors);
  m.def(
      "paletteColor", [](const Palette& p) { return static_cast<int>(p.color); },
      "palette"_a = Palette{});
  m.def("echoLimit", [](Limit limit) { return limit; }, "limit"_a);
  m.def("echoFlag", [](Flag flag) { return flag; }, "flag"_a);
  m.def("unlistedColor", [] { return static_cast<Color>(0); });
  m.def("invalidLimit", [] { return TooLarge; });
  m.def("pick", [](Color) { return true; });
  m.def("pick", [](int) { return false; });
  anybind::enum_<Color> color(m, "Color");
  color.value("Red", Color::Red).value("Green", Color::Green);
  expect_rejected<std::invalid_argument>([&] { color.value("Red", Color::Green); });
  expect_rejected<std::invalid_argument>([&] { color.value("", Color::Red); });
  expect_rejected<std::runtime_error>([&] { m.def("Color", [] {}); });
  expect_rejected<std::runtime_error>([&] { anybind::class_<Other>(m, "Color"); });
  expect_rejected<std::runtime_error>([&] { anybind::enum_<Color>(m, "OtherColor"); });
  expect_rejected<std::runtime_error>([&] { anybind::enum_<Flag>(m, "Color"); });
  expect_rejected<std::runtime_error>([&] { anybind::enum_<Flag>(m, "__anybind_dts__"); });

  anybind::enum_<Limit> limit(m, "size-limit");
  expect_rejected<std::range_error>([&] { limit.value("tooLarge", TooLarge); });
  limit.value("max-safe", Max).value(R"(a\"/* anybind: type not registered */)", Max);
  anybind::enum_<Flag>(m, "default").value("Off", Flag::Off).value("On", Flag::On);
  anybind::enum_<Empty>(m, "Empty");

  // The builder still refers to its original export after later registrations.
  color.value("also-green", Color::Alias).value("__proto__", Color::Red).value("a\1b", Color::Red);
}
