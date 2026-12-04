# zstd example

An [anybind](../../README.md) binding for [zstd](https://github.com/facebook/zstd)
(`1.5.6`, single-threaded, with the dictionary builder). It covers one-shot and streaming
compression, frame inspection and dictionaries, and runs heavy work on the thread pool.

## Build and run

From the repository root (after `npm ci`):

```sh
cmake -S examples/zstd -B examples/zstd/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/zstd/build --parallel
node examples/zstd/demo.mjs
```

The build writes the TypeScript declarations to `examples/zstd/build/zstd.d.ts`.

## What the binding shows

- **Zero-copy input.** `compress`, `decompress`, the streaming `update` methods and the
  frame inspectors take `anybind::bytes_view`, so a `Uint8Array`, `Buffer`, `DataView`
  or `ArrayBuffer` is read in place. `compressInto` also writes into a caller-owned buffer
  through `anybind::mutable_bytes_view` and returns the number of bytes written.
- **64-bit sizes as `bigint`.** A frame's content size and window size are 64-bit values,
  returned as `bigint` through `anybind::bigint<uint64_t>`. "Unknown size" is a sentinel
  value in C, and `undefined` in JavaScript. `setPledgedSize` takes a `number | bigint`.
- **Async work.** `compressAsync`, `decompressAsync` and `trainDictionaryAsync` copy their
  input into `anybind::bytes` and return a `Promise`. `Compressor` and `Decompressor` are
  held in a `std::shared_ptr`, so their async methods keep the context alive while the
  work runs, and a mutex serializes them with calls from JavaScript.
- **Errors.** zstd error codes become JavaScript errors with zstd's message. A failed
  call resets the context's session, so the next frame starts cleanly.
- **Enums and structs.** `CParameter`, `Strategy` and `ResetDirective` are enums, and
  `getFrameHeader` and `paramBounds` return plain objects.

## Limitations

- **Untrusted input.** `decompress` allocates as the frames decode, so pass
  `maxOutputSize` for data from untrusted sources. `Decompressor.setWindowLogMax` limits
  the window a frame may require.
- **No multithreaded compression.** libzstd is built without `ZSTD_MULTITHREAD`, so
  `nbWorkers` is not exposed. Use the async functions to keep the JS thread free.
- **Async copies its input.** A view is only valid during the call, so the async
  functions take a copy of the input. Use the synchronous ones to avoid the copy.
