#include <anybind/anybind.h>

#include <string>

namespace {

struct Shape {
  explicit Shape(double size = 1) : size(size) {}
  double size;

  double area() const { return size * size; }
  double scaled(double factor) const { return size * factor; }
  std::string scaled(const std::string& unit) const { return std::to_string(size) + unit; }
  double get_size() const { return size; }
  void set_size(double next) { size = next; }
  std::string label() const { return "shape"; }
  void set_label(int) {}
  const Shape& self() const { return *this; }
};

struct Square : Shape {
  Square() : Shape(2) {}
  double side() const { return size; }
};

struct Plain {};

int units = 1;

}  // namespace

ANYBIND_MODULE(test_docs, m) {
  using namespace anybind::literals;
  using anybind::doc;
  using policy = anybind::return_value_policy;

  m.def(
      "add", [](int a, int b) { return a + b; }, doc("Adds two integers."),
      "a"_a.doc("The first addend."), "b"_a.doc("The second addend.") = 1);
  // Only the parameters are documented, and one parameter is not.
  m.def(
      "pad", [](const std::string& s, int width) { return s + std::to_string(width); },
      "text"_a.doc("Text to pad."), "width"_a);
  // Each overload has its own comment. The duplicate TypeScript signature keeps the first one.
  m.def("describe", [](int) { return std::string("int"); }, doc("Describes an integer."));
  m.def("describe", [](double) { return std::string("double"); }, doc("Hidden duplicate."));
  m.def(
      "describe", [](const std::string&) { return std::string("string"); },
      doc("Describes a string.\nSecond line.\r\n\r\nNew paragraph."));
  // Text that would end the comment is escaped; an empty or null doc adds no comment.
  m.def("escape", [] { return 0; }, doc("Never ends early: */ stays inside."));
  m.def("empty", [] { return 0; }, doc(""));
  m.def("none", [] { return 0; }, doc(nullptr));
  // A reserved export name is declared under a local alias, with the comment on it.
  m.def("delete", [] { return true; }, doc("Deletes nothing."));

  anybind::class_<Shape>(m, "Shape", doc("A shape with a size."), anybind::init<double>{},
                         doc("Creates a shape."), "size"_a.doc("Side length."))
      .def(anybind::init<>{}, doc("Creates a unit shape."))
      .def("area", &Shape::area, doc("Returns the area."))
      .def("scaled", static_cast<double (Shape::*)(double) const>(&Shape::scaled),
           doc("Scales by a factor."), "factor"_a.doc("Multiplier."))
      .def("scaled", static_cast<std::string (Shape::*)(const std::string&) const>(&Shape::scaled),
           "unit"_a.doc("Unit suffix."))
      .def_static(
          "unit", [] { return Shape(); }, doc("Returns a unit shape."))
      .def_property("size", &Shape::get_size, &Shape::set_size, doc("Side length."))
      .def_property("label", &Shape::label, &Shape::set_label, doc("Label of the shape."))
      .def_property_readonly("perimeter", &Shape::area, doc("Read-only value."))
      .def_property_readonly("self", &Shape::self, doc("This shape."), policy::reference_internal)
      .def_property_readonly_static(
          "sides", [] { return 4; }, doc("Number of sides."))
      .def_property_static(
          "units", [] { return units; }, [](int next) { units = next; }, doc("Unit count."));

  anybind::class_<Square>(m, "Square", doc("A square."))
      .def("side", &Square::side, doc("Side of the square."))
      .base<Shape>();

  // No comments at all when nothing is documented.
  anybind::class_<Plain>(m, "Plain");
}
