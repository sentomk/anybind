#include <anybind/anybind.h>
#include <stdint.h>

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct Job {
  explicit Job(int id) : id(id) {}
  int id;
};

struct Hasher : std::enable_shared_from_this<Hasher> {
  explicit Hasher(uint64_t seed) : seed(seed) {}

  anybind::async_task<anybind::bigint<uint64_t>> hash_async(anybind::bytes data) const {
    auto self = shared_from_this();
    return anybind::async("Hasher::hashAsync", [self = std::move(self), data = std::move(data)] {
      uint64_t acc = self->seed;
      for (uint8_t b : data) acc = acc * 131ULL + b;
      return anybind::bigint<uint64_t>(acc);
    });
  }

  uint64_t seed;
};

/* A user class may share the name `Promise` without hiding built-in `Promise<T>`. */
struct CustomPromise {};

}  // namespace

ANYBIND_MODULE(test_async, m) {
  using namespace anybind::literals;

  // Verify the task actually executes off the JS thread.
  m.def("runsOffJsThread", [] {
    const auto js_thread = std::this_thread::get_id();
    return anybind::async([js_thread] { return std::this_thread::get_id() != js_thread; });
  });

  // Basic async values, void, binary data, and move-only captures.
  m.def(
      "delayedAdd",
      [](int a, int b, int delay_ms) {
        return anybind::async("delayedAdd", [a, b, delay_ms] {
          if (delay_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
          return a + b;
        });
      },
      "a"_a, "b"_a, "delayMs"_a = 0);

  m.def("doNothing", [] { return anybind::async([] {}); });

  m.def(
      "xorAsync",
      [](anybind::bytes data, uint8_t mask) {
        return anybind::async([data = std::move(data), mask]() mutable {
          for (uint8_t& b : data) b ^= mask;
          return data;
        });
      },
      "data"_a, "mask"_a);

  m.def(
      "moveOnlyCapture",
      [](int x) {
        auto ptr = std::make_unique<int>(x);
        return anybind::async([p = std::move(ptr)] { return *p * 3; });
      },
      "x"_a);

  // Returning bound class instances from worker tasks (by value and unique_ptr).
  anybind::class_<Job>(m, "Job", anybind::init<int>{}, "id"_a)
      .def_property_readonly("id", [](const Job& job) { return job.id; });

  m.def("makeJob", [](int id) { return anybind::async([id] { return Job(id); }); }, "id"_a);
  m.def(
      "maybeJob",
      [](int id) {
        return anybind::async([id]() -> std::unique_ptr<Job> {
          if (id < 0) return nullptr;
          return std::make_unique<Job>(id);
        });
      },
      "id"_a);

  // Instance method keeping a shared_ptr-held object alive across the thread pool.
  anybind::class_<Hasher, std::shared_ptr<Hasher>>(m, "Hasher", anybind::init<uint64_t>{}, "seed"_a)
      .def("hashAsync", &Hasher::hash_async, "data"_a);

  // Exception translation: worker exceptions and JS-thread to_js conversion errors reject.
  m.def(
      "failWith",
      [](const std::string& kind) {
        return anybind::async([kind]() -> int {
          if (kind == "type") throw anybind::type_error("bad async arg");
          if (kind == "unknown") throw 42;
          throw std::runtime_error("worker failed");
        });
      },
      "kind"_a);

  m.def("unsafeResult", [] { return anybind::async([] { return uint64_t{1} << 60; }); });

  m.def("emptyTask", [] { return anybind::async_task<int>{}; });

  // Exported class named Promise must not hide built-in Promise<T> in `.d.ts`.
  anybind::class_<CustomPromise>(m, "Promise");
  m.def(
      "withCustomPromise", [](const CustomPromise&) { return anybind::async([] { return 7; }); },
      "tag"_a);
}
