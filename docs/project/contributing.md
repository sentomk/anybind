# Contributing

## Development setup

Use the Node.js version listed in `.nvmrc` (for example with `nvm install && nvm use`).
With Python 3 available, run:

```sh
npm run setup:dev
```

This checks Node.js and npm, creates `.venv` with the pinned native tools in
`requirements-dev.txt` (`cmake` and `clang-format`), runs `npm ci`, and enables the
repository's pre-commit hook.

Activate `.venv` in your shell:

::: code-group

```sh [macOS / Linux]
. .venv/bin/activate
```

```powershell [Windows PowerShell]
.venv\Scripts\Activate.ps1
```

:::

For Visual Studio 2026 with CMake 3.31 on Windows, use a Developer PowerShell and set
`$env:CMAKE_GENERATOR = 'NMake Makefiles'` before configuring a fresh build.

## Running checks

```sh
npm test              # builds every test addon and runs the runtime + compile-fail suites
npm run check:dts     # type-checks build-time generated .d.ts files
npm run lint          # runs Biome formatting and lint checks
npm run check:format  # checks C/C++ formatting with the pinned clang-format
npm run format:cpp    # formats C/C++ files with the pinned clang-format
```

Before committing, make sure `npm test`, `npm run check:format` and `npx biome ci .` all
pass.

## Building the documentation locally

The documentation site uses VitePress with its own isolated `docs/package.json`:

```sh
npm --prefix docs ci
npm --prefix docs run dev      # live-reload dev server
npm --prefix docs run build    # production build (checks dead links)
npm --prefix docs run preview  # serve the built site
```

## C++ style conventions

- **C++17 baseline:** keep C++17 as the baseline; gate any C++20 features behind
  feature-test macros.
- **Integer and size types:** include `<stdint.h>` and `<stddef.h>` and write unqualified
  `size_t`, `int*_t`, `uint*_t`, `uintptr_t`, `intmax_t` and `uintmax_t` (avoid
  `<cstdint>`, `<cstddef>` and `std::`-qualified integer/size types).
- **Comments:** `/** ... */` for public API documentation, `/* ... */` for section and
  outer block comments, and `// ...` for inside-block and namespace-closing comments.
- **Zero compiler warnings:** all code must compile cleanly under
  `-Wall -Wextra -Wpedantic -Werror` (GCC / Clang / AppleClang) and `/W4 /WX` (MSVC).
- **Formatting:** always format C++ with `npm run format:cpp` so it matches the pinned
  `clang-format` version enforced by CI.
