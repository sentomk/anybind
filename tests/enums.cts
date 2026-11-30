import {
  Color,
  type Empty,
  echoColor,
  echoFlag,
  echoLimit,
  default as Flag,
  "size-limit" as Limit,
} from "../build/tests/test_enums";

const green: Color = echoColor(Color["also-green"]);
const _flag: Flag = echoFlag(Flag.Off);
const limit: Limit = echoLimit(Limit["max-safe"]);
const _max: 9007199254740991 = limit;
// @ts-expect-error Only registered values belong to Color.
echoColor(1);
// @ts-expect-error Enum members are read-only.
Color.Green = green;
// @ts-expect-error An empty enum has no values.
const _empty: Empty = 0;
