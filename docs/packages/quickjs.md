# @anybind/quickjs

Source: [`packages/quickjs`](https://github.com/sentomk/anybind-packages/tree/main/packages/quickjs) ·
npm: [`@anybind/quickjs`](https://www.npmjs.com/package/@anybind/quickjs)

A sandboxed [QuickJS-NG](https://github.com/quickjs-ng/quickjs) (`v0.13.0`) engine for
Node.js, Bun, Deno and Electron. Unlike `node:vm`, it runs in a completely separate JS heap
with no access to `process`, `fs` or `require`; unlike `isolated-vm`, it uses Node-API only
so one prebuilt `.node` works across V8 and JavaScriptCore runtimes; unlike WASM builds, it
runs native C code and can execute scripts off the event loop on the Node-API thread pool.

## Install

```sh
npm install @anybind/quickjs
```

## Quick start

```js
import { Sandbox, evalCode, evalCodeAsync } from "@anybind/quickjs";

// 1. One-shot isolated evaluation with memory and timeout caps.
const total = evalCode("1 + 2 * 3", {
  memoryLimit: 8 * 1024 * 1024,
  timeoutMs: 100,
});

// 2. Persistent sandbox with injected globals and synchronous host callbacks.
const sb = new Sandbox({
  memoryLimit: 16 * 1024 * 1024,
  maxStackSize: 512 * 1024,
  timeoutMs: 250,
});

sb.setGlobal("config", { factor: 10, bytes: new Uint8Array([4, 5]) });
sb.defineFunction("add", (a, b) => a + b);

const result = sb.eval("add(config.factor, config.bytes[1])"); // 15

// 3. Pending microtasks are drained and settled Promises are unwrapped.
const doubled = sb.eval("Promise.resolve(21).then((x) => x * 2)"); // 42

// 4. Precompile frequently executed rules to bytecode and run via zero-copy view.
const bytecode = sb.compile("add(20, 22)");
const fromBytecode = sb.evalBytecode(bytecode); // 42

// 5. Offload heavy or untrusted work to the Node-API thread pool.
const asyncResult = await sb.evalAsync(
  "let s = 0; for (let i = 1; i <= 10000; i++) s += i; ({ s })",
);

// 6. Inspect memory and release deterministically when finished.
const stats = sb.memoryUsage();
sb.dispose();
```

## Sandbox safety guarantees

- **No host capabilities by default:** Prototype-escape payloads such as
  `this.constructor.constructor("return process.env")()` throw
  `ReferenceError: process is not defined`.
- **Hard memory ceiling:** `memoryLimit` caps allocations inside the QuickJS runtime and
  raises an `InternalError: out of memory` instead of crashing the host process.
- **Deterministic timeout interruption:** `timeoutMs` (on the `Sandbox` constructor or per
  `eval` call) and `sb.interrupt()` abort infinite loops such as `while (true) {}` through
  QuickJS's interrupt handler.
- **Clean error propagation:** Host exceptions thrown inside `defineFunction` callbacks can
  be caught with `try / catch` inside the sandbox; uncaught sandbox exceptions rethrow in
  the host with their original error name and QuickJS stack trace.

## API reference

### `Sandbox`

```ts
export interface SandboxOptions {
  memoryLimit?: number; // default: 16 * 1024 * 1024 (16 MiB)
  maxStackSize?: number; // default: 512 * 1024 (512 KiB)
  timeoutMs?: number; // default: 0 (disabled)
}

export interface EvalOptions {
  filename?: string; // default: "<eval>"
  module?: boolean; // evaluate as ES module (default: false)
  strict?: boolean; // force strict mode (default: false)
  timeoutMs?: number; // overrides SandboxOptions.timeoutMs for this call
}

export class Sandbox {
  constructor(options?: SandboxOptions);
  eval(code: string, options?: EvalOptions): unknown;
  evalAsync(code: string, options?: EvalOptions): Promise<unknown>;
  evalJsonAsync(code: string, options?: EvalOptions): Promise<string | undefined>;
  compile(code: string, filename?: string, module?: boolean): Uint8Array;
  evalBytecode(bytecode: ArrayBufferView | ArrayBuffer, timeoutMs?: number): unknown;
  setGlobal(name: string, value: unknown): void;
  getGlobal(name: string): unknown;
  defineFunction(name: string, fn: (...args: never[]) => unknown): void;
  gc(): void;
  memoryUsage(): {
    mallocSize: number;
    mallocLimit?: number;
    memoryUsedSize: number;
    objCount: number;
    strCount: number;
  };
  interrupt(): void;
  dispose(): void;
  readonly disposed: boolean;
}
```

### One-shot helpers

```ts
export function evalCode(
  code: string,
  sandboxOptions?: SandboxOptions,
  evalOptions?: EvalOptions,
): unknown;

export function evalCodeAsync(
  code: string,
  sandboxOptions?: SandboxOptions,
  evalOptions?: EvalOptions,
): Promise<unknown>;
```

### Value conversions and threading notes

- Synchronous `eval()`, `evalBytecode()`, `setGlobal()`, `getGlobal()` and `defineFunction()`
  convert `undefined`, `null`, `boolean`, `number`, `bigint` (int64 range), `string`,
  `Uint8Array` (and any host `TypedArray` / `ArrayBuffer`), `Array` and plain `Object`
  directly without JSON round-tripping (capped at depth 64 to guard against cycles).
- `evalAsync()` and `evalCodeAsync()` execute on the Node-API thread pool and return
  JSON-serializable values. Callbacks registered with `defineFunction()` are synchronous
  JS-thread callbacks and throw a `TypeError` if invoked from `evalAsync()`.

## Benchmarks

Measured on Apple M5 Pro, macOS 26.6.2, Node.js `v22.23.5`, comparing
`@anybind/quickjs@0.1.0` against `quickjs-emscripten@0.32.0` (WASM):

| Workload | `@anybind/quickjs` | `quickjs-emscripten` (WASM) | Speedup |
| --- | --- | --- | --- |
| One-shot sandbox (`create + eval + dispose`) | **78.3 µs/op** (12,778 ops/s) | 116.7 µs/op (8,571 ops/s) | **1.49×** |
| Persistent sandbox `fib(24)` | **2.28 ms/op** (439 ops/s) | 3.76 ms/op (266 ops/s) | **1.65×** |
| Precompiled bytecode `fib(24)` | **2.25 ms/op** (444 ops/s) | — | — |
| Object transform (200 structured items) | **255.6 µs/op** (3,912 ops/s) | 367.5 µs/op (2,721 ops/s) | **1.44×** |
| Parallel batch: `16 × fib(26)` (`evalCodeAsync` vs sequential WASM) | **25.7 ms** | 161.4 ms | **6.27×** |

Besides lower latency, `@anybind/quickjs` does not require manual `.dispose()` calls on
every intermediate value handle and keeps the host event loop responsive during `evalAsync`.
