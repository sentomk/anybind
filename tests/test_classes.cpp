#include <anybind/anybind.h>

#include <atomic>
#include <stdexcept>
#include <string>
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

struct Sample {
  std::string selected;

  explicit Sample(int value) : selected("int") {
    if (value < 0) throw anybind::type_error("negative sample");
  }
  explicit Sample(double) : selected("double") {}
  Sample(std::string_view name, int size)
      : selected(std::string(name) + "/" + std::to_string(size)) {}
  Sample(int, int) : selected("pair") {}
};

struct Wide {
  int ninth;
  Wide(int, int, int, int, int, int, int, int, int n) : ninth(n) {}
};

/* Registered after functions and constructors that use it in their signatures. */
struct Later {
  Later() = default;
  Later(const Later&) = default;
};

}  // namespace

namespace anybind::detail {

/* Stands in for the class caster (not implemented yet) to put the class in signatures. */
template <>
struct type_caster<Later> {
  using ts = anybind::ts::bound<Later>;
  static Later from_js(napi_env env, napi_value value) {
    expect_type(env, value, napi_object, "Later");
    return {};
  }
  static napi_value to_js(napi_env env, const Later&) {
    napi_value object = nullptr;
    check(env, napi_create_object(env, &object));
    return object;
  }
};

}  // namespace anybind::detail

namespace {

template <typename T>
T& unwrap_instance(anybind::object object) {
  napi_env env = object.env();
  const auto* info = anybind::detail::type_registry::get(env).find<T>();
  bool matches = false;
  anybind::detail::check(env, napi_check_object_type_tag(env, object.raw(), &info->tag, &matches));
  if (!matches) throw anybind::type_error("invalid test class instance");
  void* raw = nullptr;
  anybind::detail::check(env, napi_unwrap(env, object.raw(), &raw));
  return *static_cast<T*>(raw);
}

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
  m.def("counterId", [](anybind::object object) { return unwrap_instance<Counter>(object).id; });

  using namespace anybind::literals;
  anybind::class_<Sample> sample(m, "Sample", anybind::init<int>{}, "value"_a);
  sample.def(anybind::init<double>{}, "value"_a)
      .def(anybind::init<std::string_view, int>{}, "name"_a, "size"_a = 8);
  m.def("selected",
        [](anybind::object object) { return unwrap_instance<Sample>(object).selected; });
  // The builder can add a signature after subsequent module registrations.
  sample.def(anybind::init<int, int>{}, "first"_a, "second"_a);

  anybind::class_<Wide>(m, "Wide", anybind::init<int, int, int, int, int, int, int, int, int>{});

  // Signatures that use a class before it is registered still get its name.
  m.def("useLater", [](const Later& later) { return later; }, "later"_a);
  m.def("pick", [](const Later&) { return 1; }, "later"_a);
  m.def("pick", [](const std::string&) { return 2; }, "text"_a);
  anybind::class_<Later>(m, "Later").def(anybind::init<const Later&>{}, "other"_a);
  m.def("ninth", [](anybind::object object) { return unwrap_instance<Wide>(object).ninth; });
}
