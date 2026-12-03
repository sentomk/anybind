import { createRequire } from "node:module";
import { workerData } from "node:worker_threads";

const require = createRequire(import.meta.url);
const tsfn = require(workerData.tsfnPath);

// Store an unref'd threadsafe_function: the worker must still exit cleanly without hanging.
tsfn.storeUnref(() => {});
