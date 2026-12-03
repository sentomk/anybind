#include <anybind/anybind.h>
#include <stddef.h>
#include <stdint.h>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace {

/* A user class may share a name with a built-in TypedArray referenced in `.d.ts`. */
struct CustomFloat32 {};

struct ChunkSpec {
  anybind::bytes_view header;
  anybind::bytes_view payload;
};

}  // namespace

ANYBIND_STRUCT(ChunkSpec, header, payload);

ANYBIND_MODULE(test_binary, m) {
  using namespace anybind::literals;

  // Read-only and writable zero-copy raw byte views.
  m.def(
      "sumBytes",
      [](anybind::bytes_view data) {
        uint64_t total = 0;
        for (uint8_t b : data) total += b;
        return total;
      },
      "data"_a);
  m.def(
      "xorInPlace",
      [](anybind::mutable_bytes_view data, uint8_t mask) {
        for (uint8_t& b : data) b ^= mask;
      },
      "data"_a, "mask"_a);
  m.def(
      "sliceBytes",
      [](anybind::bytes_view data, size_t offset, size_t count) {
        return data.subspan(offset, count);
      },
      "data"_a, "offset"_a, "count"_a);
  m.def(
      "totalBytes",
      [](const std::vector<anybind::bytes_view>& chunks) {
        size_t total = 0;
        for (auto chunk : chunks) total += chunk.size();
        return total;
      },
      "chunks"_a);
  m.def(
      "maybeViewSize",
      [](std::optional<anybind::bytes_view> data) -> std::optional<size_t> {
        if (!data) return std::nullopt;
        return data->size();
      },
      "data"_a);
  m.def(
      "chunkTotal", [](const ChunkSpec& spec) { return spec.header.size() + spec.payload.size(); },
      "spec"_a);

  // Zero-copy ArrayBuffer views.
  m.def(
      "fillBuffer",
      [](anybind::array_buffer buf, uint8_t value) {
        for (uint8_t& b : buf) b = value;
      },
      "buf"_a, "value"_a);
  m.def("readBuffer", [](anybind::const_array_buffer buf) { return buf; }, "buf"_a);

  // Zero-copy TypedArray views and overload dispatch.
  m.def(
      "scaleFloat32",
      [](anybind::typed_array<float> values, float factor) {
        for (float& v : values) v *= factor;
      },
      "values"_a, "factor"_a);
  m.def(
      "sumTyped",
      [](anybind::typed_array<const int32_t> values) {
        int64_t sum = 0;
        for (int32_t v : values) sum += v;
        return sum;
      },
      "values"_a);
  m.def(
      "sumTyped",
      [](anybind::typed_array<const float> values) {
        double sum = 0.0;
        for (float v : values) sum += v;
        return sum;
      },
      "values"_a);
  m.def(
      "sumUint8",
      [](anybind::typed_array<const uint8_t> values) {
        uint64_t sum = 0;
        for (uint8_t v : values) sum += v;
        return sum;
      },
      "values"_a);
  m.def(
      "sumBigInt64",
      [](anybind::typed_array<const int64_t> values) {
        int64_t sum = 0;
        for (int64_t v : values) sum += v;
        return anybind::bigint<int64_t>(sum);
      },
      "values"_a);
  // Integer element types map by size and signedness, not by the exact fixed-width alias.
  m.def(
      "sumLongLong",
      [](anybind::typed_array<const long long> values) {
        long long sum = 0;
        for (long long v : values) sum += v;
        return anybind::bigint<long long>(sum);
      },
      "values"_a);
  m.def(
      "countSizes", [](anybind::typed_array<const size_t> values) { return values.size(); },
      "values"_a);
  m.def(
      "negateShorts",
      [](anybind::typed_array<short> values) {
        for (short& v : values) v = static_cast<short>(-v);
      },
      "values"_a);
  m.def("makeFloat64", [] {
    static constexpr std::array<double, 3> kValues = {1.5, -2.25, 4.0};
    return anybind::typed_array<const double>(kValues.data(), kValues.size());
  });
  m.def(
      "valueAsFloat32Sum",
      [](anybind::value v) {
        auto arr = v.as<anybind::typed_array<const float>>();
        double sum = 0.0;
        for (float x : arr) sum += x;
        return sum;
      },
      "v"_a);

  // An exported class named Float32Array must not hide the built-in type in `.d.ts`.
  anybind::class_<CustomFloat32>(m, "Float32Array");
  m.def(
      "useCustom",
      [](const CustomFloat32&, anybind::typed_array<const float> xs) { return xs.size(); }, "tag"_a,
      "xs"_a);
}
