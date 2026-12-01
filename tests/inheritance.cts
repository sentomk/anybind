import {
  type Color,
  "color-record" as ColorRecord,
} from "../build/tests/test_enums";
import {
  type Item,
  LabeledItem,
  LeafItem,
  read,
} from "../build/tests/test_ownership";

const leaf = new LeafItem();
const base: Item = leaf;
leaf.value = LeafItem.identity(LeafItem.unit);
const _value: number = leaf.get() + read(base);
// @ts-expect-error LeafItem has its own zero-argument constructor.
new LeafItem(1);

// A derived member may change an inherited member's type, as C++ name hiding allows.
const labeled = new LabeledItem();
labeled.value = read(base);
const _label: string = labeled.get() + LabeledItem.identity("x");
const _unit: number = LabeledItem.unit;
// @ts-expect-error get() returns a string, so a LabeledItem is not an Item.
const _item: Item = labeled;

// The base class is exported as Record and uses a local alias in declarations.
const _colors: Record<string, Color> = ColorRecord.colors();
