import {
  Color,
  type Empty,
  default as Flag,
  "size-limit" as Limit,
} from "../build/tests/test_enums";

const green: Color = Color["also-green"];
const _flag: Flag = Flag.Off;
const limit: Limit = Limit["max-safe"];
const _max: 9007199254740991 = limit;
// @ts-expect-error Only registered values belong to Color.
const _missing: Color = 1;
// @ts-expect-error Enum members are read-only.
Color.Green = green;
// @ts-expect-error An empty enum has no values.
const _empty: Empty = 0;
