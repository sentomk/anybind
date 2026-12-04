# zstd (Compression)

Source: [`examples/zstd`](https://github.com/sentomk/anybind/tree/main/examples/zstd)

A binding for [Zstandard](https://github.com/facebook/zstd) (`1.5.6`, single-threaded,
with the dictionary builder). It exercises zero-copy binary views, 64-bit `bigint` sizes,
streaming classes, `shared_ptr` holders, `anybind::async` thread-pool work, structs and
enums.

## Build and run

From the repository root (after `npm ci`):

```sh
cmake -S examples/zstd -B examples/zstd/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/zstd/build --parallel
node examples/zstd/demo.mjs
```

The build writes TypeScript declarations to `examples/zstd/build/zstd.d.ts`.

## Highlights from `zstd_binding.cpp`

### Zero-copy input and caller-owned output buffers

One-shot compression, decompression, streaming `update()` calls and frame inspection read
input in place through `anybind::bytes_view`. `compressInto` also writes straight into a
caller-allocated destination via `anybind::mutable_bytes_view`:

```ts
export function compress(src: ArrayBufferView | ArrayBuffer, level?: number): Uint8Array;
export function compressInto(
  src: ArrayBufferView | ArrayBuffer,
  dst: ArrayBufferView | ArrayBuffer,
  level?: number,
): number;
```

### 64-bit frame sizes as `bigint` and `undefined` sentinels

zstd's C API reports 64-bit content and window sizes, using sentinel constants
(`ZSTD_CONTENTSIZE_UNKNOWN`, `ZSTD_CONTENTSIZE_ERROR`) when a frame omits its size. The
binding maps those into `std::optional<anybind::bigint<uint64_t>>`:

```cpp
struct FrameHeader {
  std::optional<anybind::bigint<uint64_t>> contentSize;
  anybind::bigint<uint64_t> windowSize;
  uint32_t blockSizeMax;
  bool skippable;
  uint32_t headerSize;
  uint32_t dictId;
  bool hasChecksum;
};
ANYBIND_STRUCT(FrameHeader, contentSize, windowSize, blockSizeMax, skippable, headerSize,
               dictId, hasChecksum);
```

### Async work with `std::shared_ptr`-held contexts

`compressAsync`, `decompressAsync` and `trainDictionaryAsync` accept owning
`anybind::bytes` (because zero-copy views are only valid during a synchronous call) and
run on the Node-API thread pool via `anybind::async`.

`Compressor` and `Decompressor` are bound as `class_<T, std::shared_ptr<T>>` and inherit
from `std::enable_shared_from_this<T>`. Their async methods capture `shared_from_this()`
so the zstd context stays alive while the worker runs, and a `std::mutex` serializes
concurrent calls on the same context. A failed call resets the zstd session so subsequent
frames start cleanly.

### Isolating zstd symbols from Node.js

Node.js 22.15+ links and exports its own copy of libzstd. On Linux, zstd's default
`visibility("default")` attributes would let the dynamic linker resolve the addon's zstd
calls against Node's copy instead of the addon's static library. `examples/zstd/CMakeLists.txt`
defines `ZSTDLIB_VISIBLE=`, `ZSTDERRORLIB_VISIBLE=` and `ZDICTLIB_VISIBLE=` alongside
`C_VISIBILITY_PRESET hidden` so every zstd symbol stays private to the addon.
