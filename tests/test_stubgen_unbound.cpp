/*
 * A module whose signatures use a class that is never bound with class_<T>:
 * build-time stub generation must fail, while the addon itself loads.
 */
#include <anybind/anybind.h>

namespace {

struct Ghost {};

enum class Bound { Value };
enum class Missing { Value };

}  // namespace

namespace anybind::detail {

template <>
struct type_caster<Ghost> {
  using ts = anybind::detail::ts::bound<Ghost>;
  static Ghost from_js(napi_env, napi_value) { return {}; }
  static napi_value to_js(napi_env env, Ghost) {
    napi_value u = nullptr;
    check(env, napi_get_undefined(env, &u));
    return u;
  }
};

}  // namespace anybind::detail

ANYBIND_MODULE(test_stubgen_unbound, m) {
  using namespace anybind::literals;
  m.def("note", [] {}, anybind::doc("A 12\" quote in docs must not hide unbound types below."));
  m.def("haunt", [](Ghost g) { return g; }, "ghost"_a);
  anybind::enum_<Bound>(m, "Bound").value("/* anybind: type not registered */", Bound::Value);
  m.def("missing", [] { return Missing::Value; });
  m.def("ping", [] { return 1; });
}
