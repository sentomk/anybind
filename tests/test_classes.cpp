#include <anybind/anybind.h>

#include <atomic>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

std::atomic<int> constructed{0};
std::atomic<int> destroyed{0};

/* Registered after bindings that use it in their signatures. */
struct Later {
  Later() = default;
  Later(const Later&) = default;
};

struct Counter {
  int id = ++constructed;
  int count = 0;

  int get_id() const { return id; }
  void add(int delta) { count += delta; }
  int value() const noexcept { return count; }
  void set_count(int next) {
    if (next < 0) throw anybind::type_error("negative count");
    count = next;
  }
  void set_text(std::string_view text) { set_count(std::stoi(std::string(text))); }
  Later get_later() const { return {}; }
  std::string pick(int value) const {
    if (value < 0) throw anybind::type_error("negative counter argument");
    return "int";
  }
  std::string pick(double) const { return "double"; }
  std::string pick(const Later&) const { return "Later"; }
  Later echo(const Later& later) const { return later; }
  static int identity(int value) { return value; }
  static int created_count() { return constructed.load(); }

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

  const std::string& value() const { return selected; }
};

struct Wide {
  int ninth;
  Wide(int, int, int, int, int, int, int, int, int n) : ninth(n) {}
  int value() const { return ninth; }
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

ANYBIND_MODULE(test_classes, m) {
  using namespace anybind::literals;
  anybind::class_<Counter> counter(m, "Counter");
  counter.def("id", &Counter::get_id)
      .def("add", &Counter::add, "delta"_a = 1)
      .def("value", &Counter::value)
      .def("pick", static_cast<std::string (Counter::*)(int) const>(&Counter::pick), "value"_a)
      .def("echo-later", &Counter::echo, "later"_a)
      .def_property_readonly("serial", &Counter::get_id)
      .def_property("count", &Counter::value, &Counter::set_count)
      .def_property("count-text", &Counter::value, &Counter::set_text)
      .def_property_readonly("later", &Counter::get_later);
  auto& builder = counter.def_static("pick", &Counter::identity, "value"_a = 0)
                      .def_static("pick", [](std::string text) { return text; }, "text"_a);
  if (&builder != &counter) throw std::logic_error("def_static returned another builder");
  builder.def_static("pick", [](const std::function<void()>& fn) { fn(); }, "fn"_a);
  auto count = std::make_shared<int>(0);
  auto get_count = [count] { return *count; };
  auto set_count = [count](int next) {
    if (next < 0) throw anybind::type_error("negative static count");
    *count = next;
  };
  counter.def_property_readonly_static("created", &Counter::created_count)
      .def_property_static("count", get_count, set_count)
      .def_property_static("count-text", get_count, [set_count](std::string_view text) {
        set_count(std::stoi(std::string(text)));
      });
  // A rejected binding must leave both the exports and the declarations usable.
  for (const char* name : {"constructor", "prototype", "caller", "arguments"}) {
    try {
      counter.def_static(name, &Counter::identity);
      throw std::logic_error("reserved static method name accepted");
    } catch (const std::invalid_argument&) {
    }
  }
  for (const char* name : {"created", "pick", "prototype"}) {
    try {
      counter.def_property_readonly_static(name, get_count);
      throw std::logic_error("static property replaced an existing class member");
    } catch (const std::invalid_argument&) {
    }
  }
  try {
    counter.def_static("count", &Counter::identity);
    throw std::logic_error("static method replaced a property");
  } catch (const std::invalid_argument&) {
  }
  try {
    int (*missing)() = nullptr;
    counter.def_property_readonly_static("missingGetter", missing);
    throw std::logic_error("null static getter accepted");
  } catch (const std::invalid_argument&) {
  }
  try {
    void (*missing)(int) = nullptr;
    counter.def_property_static("missingSetter", get_count, missing);
    throw std::logic_error("null static setter accepted");
  } catch (const std::invalid_argument&) {
  }
  try {
    decltype(&Counter::identity) missing = nullptr;
    counter.def_static("missing", missing);
    throw std::logic_error("null static method pointer accepted");
  } catch (const std::invalid_argument&) {
  }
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
  try {
    counter.def("constructor", &Counter::value);
    throw std::logic_error("method replaced the class constructor");
  } catch (const std::invalid_argument&) {
  }
  for (const char* name : {"count", "add", "constructor"}) {
    try {
      counter.def_property_readonly(name, &Counter::get_id);
      throw std::logic_error("property replaced an existing class member");
    } catch (const std::invalid_argument&) {
    }
  }
  try {
    counter.def("serial", &Counter::value);
    throw std::logic_error("method replaced a property");
  } catch (const std::invalid_argument&) {
  }
  anybind::class_<Broken>(m, "broken-class");

  m.def("created", [] { return constructed.load(); });
  m.def("destroyed", [] { return destroyed.load(); });

  anybind::class_<Sample> sample(m, "Sample", anybind::init<int>{}, "value"_a);
  sample.def(anybind::init<double>{}, "value"_a)
      .def(anybind::init<std::string_view, int>{}, "name"_a, "size"_a = 8)
      .def("value", &Sample::value);
  anybind::class_<Wide>(m, "Wide", anybind::init<int, int, int, int, int, int, int, int, int>{})
      .def("value", &Wide::value);
  // The builder can add a signature after subsequent module registrations.
  sample.def(anybind::init<int, int>{}, "first"_a, "second"_a);

  // Signatures that use a class before it is registered still get its name.
  m.def("useLater", [](const Later& later) { return later; }, "later"_a);
  counter
      .def("pick", static_cast<std::string (Counter::*)(double) const>(&Counter::pick), "value"_a)
      .def("pick", static_cast<std::string (Counter::*)(const Later&) const>(&Counter::pick),
           "later"_a);
  m.def("pick", [](const Later&) { return 1; }, "later"_a);
  m.def("pick", [](const std::string&) { return 2; }, "text"_a);
  // The last registration must resolve both earlier signatures and its own constructor.
  anybind::class_<Later>(m, "Later", anybind::init<const Later&>{}, "other"_a = Later{});
}
