#include <anybind/anybind.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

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

/* Passed between functions and methods by reference, pointer and value. */
struct Vec2 {
  double x = 0;
  double y = 0;
  Vec2(double x_, double y_) : x(x_), y(y_) {}
  double dot(const Vec2& other) const { return x * other.x + y * other.y; }
  Vec2 scaled(double k) const { return {x * k, y * k}; }
  double get_x() const { return x; }
  double get_y() const { return y; }
};

/* Move-only: returned by value without a copy. */
std::atomic<int> tokens_alive{0};

struct Token {
  std::unique_ptr<int> value;
  explicit Token(int v) : value(std::make_unique<int>(v)) { ++tokens_alive; }
  Token(Token&& other) noexcept : value(std::move(other.value)) { ++tokens_alive; }
  Token(const Token&) = delete;
  Token& operator=(const Token&) = delete;
  ~Token() { --tokens_alive; }
};

/* Abstract base class bound with `anybind::no_init`. */
struct AbstractShape {
  virtual ~AbstractShape() = default;
  virtual double area() const = 0;
  int tag() const& { return 7; }
};

struct Disk : AbstractShape {
  double radius = 0.0;
  explicit Disk(double r) : radius(r) {}
  double area() const override { return 3.0 * radius * radius; }
  double scale(double k) & {
    radius *= k;
    return radius;
  }
};

/* Copyable but not default-constructible: exercises std::array<T, N>::from_js. */
struct NonDefaultItem {
  int value;
  explicit NonDefaultItem(int v) : value(v) {}
};

}  // namespace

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
  // Instances of bound classes as parameters and return values.
  anybind::class_<Vec2>(m, "Vec2", anybind::init<double, double>{}, "x"_a, "y"_a)
      .def("dot", &Vec2::dot, "other"_a)
      .def("scaled", &Vec2::scaled, "k"_a)
      .def_property_readonly("x", &Vec2::get_x)
      .def_property_readonly("y", &Vec2::get_y);
  m.def(
      "addVec", [](const Vec2& a, const Vec2& b) { return Vec2(a.x + b.x, a.y + b.y); }, "a"_a,
      "b"_a);
  m.def("scaleInPlace", [](Vec2& v, double k) { v.x *= k, v.y *= k; }, "v"_a, "k"_a);
  m.def(
      "zeroCopy",
      [](Vec2 v) {
        v.x = 0;
        return v.x;
      },
      "v"_a);
  m.def("xOrMinus", [](const Vec2* v) { return v ? v->x : -1.0; }, "v"_a);
  m.def("same", [](const Vec2& a, const Vec2* b) { return &a == b; }, "a"_a, "b"_a);
  m.def("identityRef", [](Vec2& v) -> Vec2& { return v; }, "v"_a);
  m.def(
      "sumX",
      [](const std::vector<Vec2>& vs) {
        double total = 0;
        for (const auto& v : vs) total += v.x;
        return total;
      },
      "vs"_a);
  m.def("row", [](int n) { return std::vector<Vec2>(static_cast<size_t>(n), Vec2(1, 2)); }, "n"_a);
  m.def(
      "maybeVec", [](bool make) { return make ? std::optional<Vec2>(Vec2(3, 4)) : std::nullopt; },
      "make"_a);
  m.def("originX", [](const Vec2& v) { return v.x; }, "v"_a = Vec2(7, 0));
  m.def("describe", [](const Vec2&) { return std::string("Vec2"); }, "v"_a);
  m.def("describe", [](const Sample&) { return std::string("Sample"); }, "s"_a);
  // Non-copyable classes work by reference, and move when returned by value.
  m.def("counterById", [](const Counter& c) { return c.id; }, "counter"_a);
  anybind::class_<Token>(m, "Token", anybind::init<int>{}, "value"_a);
  m.def("makeToken", [](int v) { return Token(v); }, "value"_a);
  m.def("tokenValue", [](const Token& t) { return *t.value; }, "token"_a);
  m.def("tokensAlive", [] { return tokens_alive.load(); });

  // Abstract base with `no_init`, derived class with `.base<>()`, ref-qualified
  // methods, move-only lambdas in `def` / `def_property*`, and `std::array` of
  // non-default-constructible bound classes.
  anybind::class_<AbstractShape>(m, "AbstractShape", anybind::doc("An abstract shape."),
                                 anybind::no_init)
      .def("area", &AbstractShape::area)
      .def("tag", &AbstractShape::tag);
  anybind::class_<Disk>(m, "Disk", anybind::init<double>{}, "radius"_a)
      .base<AbstractShape>()
      .def("scale", &Disk::scale, "k"_a)
      .def("bonus",
           [bias = std::make_unique<double>(1.5)](const Disk& d) { return d.radius + *bias; })
      .def_property_readonly("diameter", [factor = std::make_unique<double>(2.0)](
                                             const Disk& d) { return d.radius * *factor; })
      .def_property(
          "r", [scale = std::make_unique<double>(1.0)](const Disk& d) { return d.radius * *scale; },
          [scale = std::make_unique<double>(1.0)](Disk& d, double next) {
            d.radius = next / *scale;
          });
  m.def(
      "makeDisk",
      [](double r) -> std::unique_ptr<AbstractShape> { return std::make_unique<Disk>(r); },
      "radius"_a);
  m.def("shapeArea", [](const AbstractShape& s) { return s.area(); }, "shape"_a);

  anybind::class_<NonDefaultItem>(m, "NonDefaultItem", anybind::init<int>{}, "value"_a);
  m.def(
      "sumPairItems",
      [](const std::array<NonDefaultItem, 2>& items) { return items[0].value + items[1].value; },
      "items"_a);

  // The last registration must resolve both earlier signatures and its own constructor.
  anybind::class_<Later>(m, "Later", anybind::init<const Later&>{}, "other"_a = Later{});
}
