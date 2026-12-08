#include <anybind/anybind.h>

#include <string>

using namespace anybind::literals;

enum class Color { Red = 1, Green = 2 };

struct Point {
  double x;
  double y;
};
ANYBIND_STRUCT(Point, x, y);

class Base {
 public:
  virtual ~Base() = default;
  int id() const { return id_; }

 protected:
  explicit Base(int id) : id_(id) {}
  int id_;
};

class Counter : public Base {
 public:
  explicit Counter(int start = 0) : Base(1), value_(start) {}

  int value() const { return value_; }
  void set_value(int v) { value_ = v; }
  int add(int delta = 1) {
    value_ += delta;
    return value_;
  }
  static int zero() { return 0; }

 private:
  int value_;
};

ANYBIND_MODULE(test_no_dts, m) {
  m.def("add", [](int a, int b) { return a + b; }, anybind::doc("Add two ints."), "a"_a, "b"_a = 1);

  m.def("format", [](int n) { return "int:" + std::to_string(n); }, "n"_a);
  m.def("format", [](const std::string& s) { return "str:" + s; }, "s"_a);

  m.def("sumPoint", [](const Point& p) { return p.x + p.y; }, "p"_a);

  anybind::enum_<Color>(m, "Color").value("Red", Color::Red).value("Green", Color::Green);
  m.def("colorValue", [](Color c) { return static_cast<int>(c); }, "c"_a);

  anybind::class_<Base>(m, "Base", anybind::no_init).def("id", &Base::id);

  anybind::class_<Counter>(m, "Counter", anybind::doc("A simple counter."), anybind::init<int>(),
                           anybind::doc("Create a counter."), "start"_a = 0)
      .base<Base>()
      .def("add", &Counter::add, anybind::doc("Increment by delta."), "delta"_a = 1)
      .def_static("zero", &Counter::zero, anybind::doc("Return zero."))
      .def_property("value", &Counter::value, &Counter::set_value,
                    anybind::doc("Current counter value."));
}
