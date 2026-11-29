import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { setImmediate } from "node:timers/promises";
import { isMainThread, Worker } from "node:worker_threads";

const classes = createRequire(import.meta.url)(
  "../build/tests/test_classes.node",
);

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
  const worker = new Worker(new URL(import.meta.url), { execArgv: [] });
  await new Promise((resolve, reject) => {
    worker.once("error", reject);
    worker.once("exit", (code) =>
      code === 0
        ? resolve()
        : reject(new Error(`worker exited with code ${code}`)),
    );
  });
  assert.equal(classes.created(), 4);
  assert.equal(classes.destroyed(), 3);
  assert.equal(id.call(kept), 1);
  set.call(kept, 9);
  assert.equal(get.call(kept), 9);
} else {
  // Keep both wrappers reachable until the worker environment is destroyed.
  globalThis.counters = [new classes.Counter(), new classes.Counter()];
}
