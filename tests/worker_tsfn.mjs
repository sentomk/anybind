import { createRequire } from "node:module";
import { parentPort, workerData } from "node:worker_threads";

const require = createRequire(import.meta.url);
const tsfn = require(workerData.tsfnPath);

if (workerData.emitParallel) {
  // Keep native threads calling into this Worker's callbacks while it is terminated.
  tsfn.emitParallel(
    8,
    1e6,
    () => {},
    () => {},
  );
  parentPort.postMessage("started");
} else {
  // Store an unref'd threadsafe_function: the worker must still exit cleanly without hanging.
  tsfn.storeUnref(() => {});
}
