#include <anybind/anybind.h>

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

struct Item {
  explicit Item(int n) : value(n) {}
  int get() const { return value; }
  void set(int n) { value = n; }
  int value;
};

/* A virtual base exercises pointer adjustment, including through a second binding edge. */
struct DerivedItem : virtual Item {
  DerivedItem() : Item(6) {}
  int doubled() const { return 2 * value; }
};

struct LeafItem : DerivedItem {
  LeafItem() : Item(8) {}
};

struct LateItem : Item {
  LateItem() : Item(10) {}
};

struct LeftItem : DerivedItem {
  LeftItem() : Item(5) {}
};
struct RightItem : DerivedItem {
  RightItem() : Item(5) {}
};
struct TwinItems : LeftItem, RightItem {
  TwinItems() : Item(5) {}
  DerivedItem& left() { return static_cast<LeftItem&>(*this); }
  DerivedItem& right() { return static_cast<RightItem&>(*this); }
};

/* C++ hides base members freely, even with types TypeScript would reject as overrides. */
struct LabeledItem : Item {
  LabeledItem() : Item(3) {}
  std::string label() const { return "item"; }
};

/* Bound only through callables that take the instance first, not member functions. */
struct Gauge : Item {
  Gauge() : Item(10) {}
};
int gauge_scaled(const Gauge* gauge, int factor) { return gauge->get() * factor; }

/* Storage reused for a less derived object while JS still holds the old borrowed view. */
struct PooledItem : Item {
  PooledItem() : Item(4) {}
  int pooled() const { return 1; }
};
alignas(PooledItem) unsigned char item_slot[sizeof(PooledItem)];

std::atomic<int> parents_alive{0};
std::atomic<int> custom_deletions{0};
struct Parent {
  Parent() { ++parents_alive; }
  ~Parent() { --parents_alive; }
  Parent(const Parent&) = delete;
  Item& child() { return item; }
  Item& keep(Item& other) { return other; }
  const Item* view() const { return &item; }
  Item item{7};
};

struct Cleanup {
  void operator()(Item* item) const {
    ++custom_deletions;
    delete item;
  }
};

struct Shared : std::enable_shared_from_this<Shared> {
  explicit Shared(int n) : value(n) {}
  std::shared_ptr<Shared> share() { return shared_from_this(); }
  int get() const { return value; }
  void set(int n) { value = n; }
  int value;
};

struct CopyOnly {
  CopyOnly() = default;
  CopyOnly(const CopyOnly&) = default;
  CopyOnly(CopyOnly&&) = delete;
};

struct Unique {
  static std::atomic<int> alive;
  explicit Unique(int n) : value(n) { ++alive; }
  ~Unique() { --alive; }
  Unique(const Unique&) = delete;
  Unique(Unique&& other) noexcept : Unique(std::exchange(other.value, -1)) {}
  int get() const { return value; }
  int value;
};
std::atomic<int> Unique::alive{0};
struct Batch {
  std::map<std::string, std::vector<std::array<std::variant<int, std::unique_ptr<Unique>>, 1>>>
      items;
  std::optional<std::unique_ptr<Unique>> last;
};
}  // namespace

ANYBIND_STRUCT(Batch, items, last);

ANYBIND_MODULE(test_ownership, m) {
  using namespace anybind::literals;
  using policy = anybind::return_value_policy;

  anybind::class_<Item>(m, "Item", anybind::init<int>{})
      .def("get", &Item::get)
      .def_static("identity", [](int n) { return n; })
      .def_property_readonly_static("unit", [] { return 1; })
      .def_property("value", &Item::get, &Item::set);
  anybind::class_<DerivedItem>(m, "DerivedItem").def("get", &DerivedItem::doubled).base<Item>();
  anybind::class_<LeafItem, std::shared_ptr<LeafItem>>(m, "LeafItem").base<DerivedItem>();
  anybind::class_<LabeledItem>(m, "LabeledItem")
      .def("get", &LabeledItem::label)
      .def_static("identity", [](const std::string& s) { return s; })
      .base<Item>();
  anybind::class_<PooledItem>(m, "PooledItem").def("pooled", &PooledItem::pooled).base<Item>();
  m.def("lendPooled", [] { return new (item_slot) PooledItem(); }, policy::reference);
  m.def(
      "reusePooled",
      [] {
        std::launder(reinterpret_cast<PooledItem*>(item_slot))->~PooledItem();
        return new (item_slot) Item(5);
      },
      policy::reference);
  anybind::class_<TwinItems>(m, "TwinItems")
      .def("left", &TwinItems::left, policy::reference_internal)
      .def("right", &TwinItems::right, policy::reference_internal);
  // The build-time recorder must expose the same inherited members during initialization.
  anybind::object exports(m.env(), m.exports());
  anybind::object leaf_ctor(m.env(), exports.get("LeafItem").raw());
  if (!leaf_ctor.has("identity") || !leaf_ctor.get<anybind::object>("prototype").has("value"))
    throw std::logic_error("missing inherited Item members");
  m.def("registerLateItem", [](anybind::object target, const std::function<void()>& prepare,
                               const std::function<void()>& recover) {
    anybind::module_ bindings(target.env(), target.raw());
    anybind::class_<LateItem> child(bindings, "LateItem");
    prepare();
    const auto previous = bindings.dts();
    try {
      child.base<Item>();
    } catch (const anybind::type_error&) {
      if (bindings.dts() != previous) throw std::logic_error("failed base changed declarations");
      recover();
      child.base<Item>();
    }
  });
  m.def("sameOwner", [](std::shared_ptr<LeafItem> leaf, std::shared_ptr<Item> base) {
    return !leaf.owner_before(base) && !base.owner_before(leaf);
  });
  m.def("leafValue", [](const LeafItem& leaf) { return leaf.value; });
  m.def(
      "viewLeaf", [](const LeafItem& leaf) -> const LeafItem& { return leaf; }, policy::reference);
  anybind::class_<Gauge>(m, "Gauge")
      .def(
          "bump",
          [](Gauge& gauge, int by) {
            gauge.set(gauge.get() + by);
            return gauge.get();
          },
          "by"_a = 1)
      .def("peek", [](const Item& base) { return base.get(); })
      .def("scaled", &gauge_scaled, "factor"_a)
      .def(
          "scaled",
          [](const Gauge& gauge, const std::string& unit) {
            return std::to_string(gauge.get()) + unit;
          },
          "unit"_a)
      .def_property_readonly("half", [](const Gauge& gauge) { return gauge.get() / 2; })
      .def_property(
          "level", [](const Gauge* gauge) { return gauge->get(); },
          [](Gauge& gauge, int level) { gauge.set(level); })
      .base<Item>();
  m.def("viewGauge", [](const Gauge& gauge) -> const Gauge& { return gauge; }, policy::reference);
  anybind::class_<Parent>(m, "Parent")
      .def("child", &Parent::child, policy::reference_internal)
      .def("unretainedChild", &Parent::child, policy::reference)
      .def("keep", &Parent::keep, policy::reference_internal)
      .def_property_readonly("view", &Parent::view, policy::reference_internal);
  anybind::class_<Unique, std::unique_ptr<Unique>>(m, "Unique", anybind::init<int>{})
      .def("get", &Unique::get);
  anybind::class_<Shared, std::shared_ptr<Shared>>(m, "Shared", anybind::init<int>{})
      .def_property("value", &Shared::get, &Shared::set)
      .def("share", &Shared::share);
  anybind::class_<CopyOnly>(m, "CopyOnly");
  m.def("copyOnly", [] { return CopyOnly{}; });
  m.def("moveOut", [](Unique& item) -> Unique& { return item; }, policy::move);
  m.def("moveReturn", [](Unique& item) -> Unique&& { return std::move(item); });
  m.def("allocate", [](int n) -> Unique* { return n ? new Unique(n) : nullptr; }, "n"_a);
  m.def("adopt", [](int n) { return new Unique(n); }, policy::take_ownership, "n"_a);
  m.def("unique", [](bool present) { return present ? std::make_unique<Unique>(3) : nullptr; });
  m.def("batch", [] {
    Batch batch;
    batch.items["group"].push_back({std::make_unique<Unique>(8)});
    batch.last = std::make_unique<Unique>(9);
    return batch;
  });
  m.def("custom", [] { return std::unique_ptr<Item, Cleanup>(new Item(9)); });
  m.def("borrow", [](Item& i) -> Item& { return i; }, policy::reference);
  m.def("itemPointers", [](Item* i) { return std::vector<Item*>{i, i}; });
  m.def("returnOwnedItem", [](Item* i) { return i; }, policy::take_ownership);
  m.def(
      "staticItem",
      []() -> const Item& {
        static const Item item(3);
        return item;
      },
      policy::reference);
  auto& pending = anybind::env_data<std::unique_ptr<Item, Cleanup>>(m.env());
  m.def(
      "lendItem",
      [&pending] {
        if (!pending) pending.reset(new Item(24));
        return pending.get();
      },
      policy::reference);
  m.def("takeItem", [&pending] { return std::move(pending); });
  m.def("copy", [](Item* i) { return i; }, policy::copy);
  m.def("read", [](const Item& i) { return i.get(); });
  m.def("change", [](Item& i) { i.set(77); });
  m.def("changeHandle", [](anybind::value value) { value.as<Item&>().set(15); });
  m.def("changePtr", [](Item* i) {
    if (i) i->set(77);
  });
  m.def("inspect", [](Item&) { return false; });
  m.def("inspect", [](const Item&) { return true; });
  m.def("alias", [](std::shared_ptr<Shared> item) { return item; }, "item"_a);
  m.def("otherOwner", [](std::shared_ptr<Shared> item) {
    return std::shared_ptr<Shared>(std::make_shared<std::shared_ptr<Shared>>(item), item.get());
  });
  m.def("constAlias", [](std::shared_ptr<const Shared> item) { return item; });
  m.def("allocateShared", [] { return new Shared(12); });
  m.def("sharedItem", [](std::shared_ptr<Item> item) { return item; });
  auto& saved = anybind::env_data<std::shared_ptr<Shared>>(m.env());
  m.def("saveShared", [&saved](std::shared_ptr<Shared> item) { saved = std::move(item); });
  m.def("savedShared", [&saved] { return saved; });
  m.def("newSharedItem", [] { return std::make_shared<Item>(19); });
  m.def("parentsAlive", [] { return parents_alive.load(); });
  m.def("uniqueAlive", [] { return Unique::alive.load(); });
  m.def("customDeletions", [] { return custom_deletions.load(); });
}
