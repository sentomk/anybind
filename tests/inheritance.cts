import {
  type Color,
  "color-record" as ColorRecord,
} from "../build/tests/test_enums";
import { type Item, LeafItem, read } from "../build/tests/test_ownership";

const leaf = new LeafItem();
const base: Item = leaf;
leaf.value = LeafItem.identity(LeafItem.unit);
const _value: number = leaf.get() + read(base);
// @ts-expect-error LeafItem has its own zero-argument constructor.
new LeafItem(1);

// The base class is exported as Record and uses a local alias in declarations.
const _colors: Record<string, Color> = ColorRecord.colors();
