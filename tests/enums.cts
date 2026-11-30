import {
  Record as BoundRecord,
  Color,
  combine,
  type Empty,
  echoColor,
  echoFlag,
  echoKeyof,
  echoLimit,
  default as Flag,
  keyof as Key,
  "size-limit" as Limit,
  Perm,
} from "../build/tests/test_enums";

const _colors: Record<string, Color> = BoundRecord.colors();
const _key: Key = echoKeyof(Key.First);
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
// Flag enums accept any combination of their values.
const _rw: Perm = combine(Perm.Read, Perm.Write | Perm.Exec);
