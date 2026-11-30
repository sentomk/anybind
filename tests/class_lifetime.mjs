import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { setImmediate } from "node:timers/promises";
import { isMainThread, Worker } from "node:worker_threads";

const classes = createRequire(import.meta.url)(
  "../build/tests/test_classes.node",
);

const ownership = createRequire(import.meta.url)(
  "../build/tests/test_ownership.node",
);

async function collectUntil(predicate) {
  for (let i = 0; i < 40 && !predicate(); ++i) {
    globalThis.gc();
    await setImmediate();
  }
  assert.ok(predicate());
}

function childOfTemporary() {
  const parent = new ownership.Parent();
  const child = parent.child();
  parent.keptChild = child;
  return child;
}

if (isMainThread) {
  // This process starts with fresh counters and GC enabled.
  const kept = new classes.Counter();
  const id = new classes.Counter().id;
  const { get, set } = Object.getOwnPropertyDescriptor(
    classes.Counter.prototype,
    "count",
  );
  delete classes.Counter.prototype.count;
  for (let i = 0; i < 20 && classes.destroyed() === 0; ++i) {
    globalThis.gc();
    await setImmediate();
  }
  assert.equal(classes.destroyed(), 1);
  let child = childOfTemporary();
  ownership.unique(true);
  ownership.allocate(7);
  ownership.adopt(8);
  ownership.custom();
  ownership.saveShared(new ownership.Shared(42));
  await collectUntil(
    () => ownership.uniqueAlive() === 0 && ownership.customDeletions() === 1,
  );
  assert.equal(ownership.parentsAlive(), 1);
  assert.equal(child.value, 7);
  assert.equal(ownership.savedShared().value, 42);
  ownership.saveShared(null);
  child = null;
  await collectUntil(() => ownership.parentsAlive() === 0);
  const worker = new Worker(new URL(import.meta.url), { execArgv: [] });
  await new Promise((resolve, reject) => {
    worker.once("error", reject);
    worker.once("exit", (code) =>
      code === 0
        ? resolve()
        : reject(new Error(`worker exited with code ${code}`)),
    );
  });
  assert.equal(ownership.parentsAlive(), 0);
  assert.equal(ownership.uniqueAlive(), 0);
  assert.equal(ownership.customDeletions(), 2);
  assert.equal(classes.created(), 4);
  assert.equal(classes.destroyed(), 3);
  assert.equal(id.call(kept), 1);
  set.call(kept, 9);
  assert.equal(get.call(kept), 9);
} else {
  // Keep both wrappers reachable until the worker environment is destroyed.
  globalThis.owners = [
    childOfTemporary(),
    ownership.unique(true),
    ownership.custom(),
  ];
  globalThis.counters = [new classes.Counter(), new classes.Counter()];
}
