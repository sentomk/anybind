# md4c (Markdown)

Source: [`examples/md4c`](https://github.com/sentomk/anybind/tree/main/examples/md4c)

A minimal binding for [md4c](https://github.com/mity/md4c) (`release-0.5.2`) that
converts Markdown to HTML in about 40 lines of C++.

## Binding (`md4c_binding.cpp`)

```cpp
#include <anybind/anybind.h>
#include <md4c-html.h>

#include <limits>
#include <stdexcept>
#include <string>

namespace {

void append_chunk(const MD_CHAR* text, MD_SIZE size, void* userdata) {
  static_cast<std::string*>(userdata)->append(text, size);
}

std::string to_html(const std::string& markdown, bool gfm, bool xhtml) {
  if (markdown.size() > std::numeric_limits<MD_SIZE>::max()) {
    throw std::runtime_error("markdown input exceeds md4c size limit");
  }

  const unsigned parser_flags = gfm ? MD_DIALECT_GITHUB : MD_DIALECT_COMMONMARK;
  const unsigned renderer_flags = xhtml ? MD_HTML_FLAG_XHTML : 0;

  std::string out;
  out.reserve(markdown.size());
  const int rc = md_html(markdown.data(), static_cast<MD_SIZE>(markdown.size()), &append_chunk,
                         &out, parser_flags, renderer_flags);
  if (rc != 0) {
    throw std::runtime_error("md_html failed with status " + std::to_string(rc));
  }
  return out;
}

}  // namespace

ANYBIND_MODULE(md4c, m) {
  using namespace anybind::literals;

  m.def("toHtml", &to_html, "markdown"_a, "gfm"_a = true, "xhtml"_a = false);
}
```

Generated `build/md4c.d.ts`:

```ts
export function toHtml(markdown: string, gfm?: boolean, xhtml?: boolean): string;
```

## Build, run and benchmark

From the repository root (after `npm ci`):

```sh
cmake -S examples/md4c -B examples/md4c/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/md4c/build --config Release
node examples/md4c/demo.mjs
```

To compare against pure-JavaScript Markdown parsers (`marked` and `markdown-it`):

```sh
npm install --no-save --prefix examples/md4c marked markdown-it
node examples/md4c/bench.mjs
```

## What to notice

- **Hidden static library:** `CMakeLists.txt` compiles `md4c.c`, `md4c-html.c` and
  `entity.c` into a PIC static library with `C_VISIBILITY_PRESET hidden` and links it
  privately into `md4c`.
- **Single-line export:** `m.def("toHtml", &to_html, "markdown"_a, "gfm"_a = true, "xhtml"_a = false)`
  handles UTF-8 conversion, default values, argument checking and `.d.ts` generation.
