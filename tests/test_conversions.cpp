#include <anybind/anybind.h>
#include <stdint.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

using std::chrono::system_clock;

/* A user class may share a name with a built-in type the declarations refer to. */
struct Moment {};

}  // namespace

ANYBIND_MODULE(test_conversions, m) {
  using namespace anybind::literals;

  // UTF-16 strings: lengths and indices match JavaScript's, code unit for code unit.
  m.def("echo16", [](std::u16string text) { return text; }, "text"_a);
  m.def("length16", [](std::u16string_view text) { return text.size(); }, "text"_a);
  m.def(
      "indexOf16",
      [](std::u16string_view text, std::u16string_view needle) -> std::optional<size_t> {
        const size_t at = text.find(needle);
        if (at == std::u16string_view::npos) return std::nullopt;
        return at;
      },
      "text"_a, "needle"_a);
  m.def("lengths8", [](const std::string& text) { return text.size(); }, "text"_a);
  m.def(
      "join16",
      [](const std::vector<std::u16string>& parts) {
        std::u16string out;
        for (const auto& part : parts) out += part;
        return out;
      },
      "parts"_a);

  // Binary data: copied from any typed array, DataView or ArrayBuffer, returned as Uint8Array.
  m.def("byteLength", [](const anybind::bytes& data) { return data.size(); }, "data"_a);
  m.def(
      "reversed",
      [](anybind::bytes data) {
        std::reverse(data.begin(), data.end());
        return data;
      },
      "data"_a);
  m.def("fromText", [](std::string_view text) { return anybind::bytes(text); }, "text"_a);
  m.def("asText", [](const anybind::bytes& data) { return std::string(data.view()); }, "data"_a);
  m.def("maybeBytes", [](std::optional<anybind::bytes> data) { return data; }, "data"_a);

  // Time: durations are milliseconds, wall-clock times are Dates.
  m.def(
      "later", [](system_clock::time_point at, std::chrono::seconds delay) { return at + delay; },
      "at"_a, "delay"_a);
  m.def("epoch", [] { return system_clock::time_point(); });
  m.def(
      "wholeSeconds",
      [](std::chrono::time_point<system_clock, std::chrono::seconds> at) { return at; }, "at"_a);
  m.def("secondsIn", [](std::chrono::seconds s) { return s.count(); }, "duration"_a);
  m.def("nanosIn", [](std::chrono::nanoseconds ns) { return ns.count(); }, "duration"_a);
  m.def(
      "floatMsIn", [](std::chrono::duration<float, std::milli> d) { return d.count(); },
      "duration"_a);
  m.def(
      "int8MsIn", [](std::chrono::duration<int8_t, std::milli> d) { return +d.count(); },
      "duration"_a);
  m.def("halfSecond", [] { return std::chrono::duration<double>(0.5); });
  // 300,000 years: beyond the +/-8.64e15 ms a Date can hold. std::chrono::hours may count
  // with a 32-bit int (MSVC), which this would overflow, so the count is 64-bit.
  using long_hours = std::chrono::duration<int64_t, std::ratio<3600>>;
  m.def("tooLate", [] {
    return std::chrono::time_point<system_clock, long_hours>(
        long_hours(int64_t{24} * 365 * 300000));
  });

  anybind::class_<Moment>(m, "Date");
  m.def(
      "moment", [](const Moment&, system_clock::time_point at) { return at; }, "moment"_a, "at"_a);
  m.def(
      "momentOrText",
      [](const std::variant<Moment, std::string>& v) {
        return std::holds_alternative<Moment>(v) ? std::string("moment") : std::get<std::string>(v);
      },
      "value"_a);
}
