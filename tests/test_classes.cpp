#include <anybind/anybind.h>

#include <atomic>
#include <stdexcept>
#include <string_view>

namespace {

std::atomic<int> constructed{0};
std::atomic<int> destroyed{0};

struct Counter {
  int id = ++constructed;

  Counter() = default;
  Counter(const Counter&) = delete;
  Counter& operator=(const Counter&) = delete;
  ~Counter() { ++destroyed; }
};

struct Broken {
  Broken() { throw std::runtime_error("Counter construction failed"); }
};

}  // namespace

ANYBIND_MODULE(test_classes, m) {
  anybind::class_<Counter>(m, "Counter");
  // A rejected binding must leave both the exports and the declarations usable.
  try {
    anybind::class_<Counter>(m, "broken-class");
    throw std::logic_error("duplicate C++ type accepted");
  } catch (const std::runtime_error& e) {
    if (std::string_view(e.what()).find("already registered") == std::string_view::npos) throw;
  }
  try {
    m.def("Counter", [] {});
    throw std::logic_error("function replaced a class");
  } catch (const std::runtime_error& e) {
    if (std::string_view(e.what()).find("is a class") == std::string_view::npos) throw;
  }
  anybind::class_<Broken>(m, "broken-class");

  m.def("created", [] { return constructed.load(); });
  m.def("destroyed", [] { return destroyed.load(); });
  m.def("counterId", [](anybind::object object) {
    napi_env env = object.env();
    const auto* info = anybind::detail::type_registry::get(env).find<Counter>();
    bool matches = false;
    anybind::detail::check(env,
                           napi_check_object_type_tag(env, object.raw(), &info->tag, &matches));
    if (!matches) throw anybind::type_error("expected a Counter instance");
    void* raw = nullptr;
    anybind::detail::check(env, napi_unwrap(env, object.raw(), &raw));
    return static_cast<Counter*>(raw)->id;
  });
}
