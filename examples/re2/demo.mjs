import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const require = createRequire(import.meta.url);
const re2 = require(
  fileURLToPath(new URL("./build/re2.node", import.meta.url)),
);
const { RE2, RE2Set, Options, Anchor, CannedOptions, ErrorCode } = re2;

// Matching returns every group; unmatched optional groups are undefined.
const date = new RE2("(?P<year>\\d{4})-(?P<month>\\d{2})(-(?P<day>\\d{2}))?");
assert.ok(date.ok);
assert.equal(date.numberOfCapturingGroups, 4);
assert.deepEqual(date.namedCapturingGroups, { day: 4, month: 2, year: 1 });
assert.deepEqual(date.capturingGroupNames, { 1: "year", 2: "month", 4: "day" });
assert.deepEqual(date.match("due 2024-07"), [
  "2024-07",
  "2024",
  "07",
  undefined,
  undefined,
]);
assert.equal(date.match("no date"), undefined);
assert.equal(
  date.match("2024-07", 0, undefined, Anchor.ANCHOR_BOTH)?.[0],
  "2024-07",
);
assert.equal(
  date.match("x2024-07", 0, undefined, Anchor.ANCHOR_START),
  undefined,
);
assert.ok(date.partialMatch("on 2024-07-02"));
assert.ok(!date.fullMatch("on 2024-07-02"));

// Rewrites use \1-style references.
const word = new RE2("(\\w+)@(\\w+)");
assert.equal(word.replace("a@b c@d", "\\2@\\1"), "b@a c@d");
assert.deepEqual(word.globalReplace("a@b c@d", "<\\0>"), {
  text: "<a@b> <c@d>",
  count: 2,
});
assert.equal(word.extract("mail: x@y", "\\1 at \\2"), "x at y");
assert.equal(word.extract("nothing", "\\1"), undefined);
assert.match(word.checkRewriteString("\\3"), /requests 3 matches/);
assert.equal(RE2.quoteMeta("1.5*2"), "1\\.5\\*2");

// Invalid patterns do not throw: RE2 reports them through ok and error.
const quiet = new Options(CannedOptions.Quiet);
assert.equal(quiet.logErrors, false);
const bad = new RE2("a(b", quiet);
assert.ok(!bad.ok);
assert.equal(bad.errorCode, ErrorCode.ErrorMissingParen);
assert.match(bad.error, /missing \)/);

// Options are copied into the RE2; the options property is a read-only view of them.
const caseless = new Options();
caseless.caseSensitive = false;
const hello = new RE2("hello", caseless);
caseless.caseSensitive = true;
assert.ok(hello.fullMatch("HELLO"));
const view = hello.options;
assert.equal(view.caseSensitive, false);
assert.throws(() => {
  view.caseSensitive = true;
}, /mutable/);

// The view keeps its RE2 alive after the last other reference is dropped.
const orphan = new RE2("x", caseless).options;
globalThis.gc?.();
assert.equal(orphan.caseSensitive, true);

// A set reports which patterns match, in one pass.
const set = new RE2Set(quiet, Anchor.UNANCHORED);
assert.equal(set.add("foo"), 0);
assert.equal(set.add("ba[rz]"), 1);
assert.throws(() => set.add("("), /missing \)/);
assert.ok(set.compile());
assert.deepEqual(set.match("foo baz").sort(), [0, 1]);
assert.deepEqual(set.match("nothing"), []);

// Wrong argument types are TypeErrors, as for any bound function.
assert.throws(() => date.match(42), TypeError);

console.log("RE2 demo passed.");
