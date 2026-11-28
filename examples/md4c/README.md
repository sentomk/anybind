# md4c example

A minimal [anybind](../../README.md) integration wrapping [md4c](https://github.com/mity/md4c)
(`release-0.5.2`) as a Node-API addon.

## Build and run

From the repository root (after `npm ci`):

```sh
cmake -S examples/md4c -B examples/md4c/build
cmake --build examples/md4c/build
node examples/md4c/demo.mjs
```

The build also writes the TypeScript declarations to `examples/md4c/build/md4c.d.ts`
(`anybind_generate_dts(md4c)` in `CMakeLists.txt`).

## Benchmark

Build in `Release` mode and compare against pure-JS Markdown parsers (`marked`, `markdown-it`):

```sh
cmake -S examples/md4c -B examples/md4c/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/md4c/build
npm install --no-save --prefix examples/md4c marked markdown-it
node examples/md4c/bench.mjs
```
