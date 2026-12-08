# @anybind/lexbor

Source: [`packages/lexbor`](https://github.com/sentomk/anybind-packages/tree/main/packages/lexbor) ·
npm: [`@anybind/lexbor`](https://www.npmjs.com/package/@anybind/lexbor)

A native C99 HTML5 parser and CSS selector engine built on
[Lexbor](https://github.com/lexbor/lexbor) (`v3.0.1`). It gives Node.js, Bun, Deno and
Electron a native equivalent of Python's `selectolax`, with zero-copy UTF-8 buffer parsing
and thread-pool async parsing for large pages.

## Install

```sh
npm install @anybind/lexbor
```

## Quick start

```js
import { parse, parseAsync } from "@anybind/lexbor";

const doc = parse(`
  <!DOCTYPE html>
  <html>
    <head><title>Article</title></head>
    <body>
      <script>track()</script>
      <main id="content">
        <article class="post" data-id="101">
          <h1>Hello Lexbor</h1>
          <p class="lead">Fast <strong>C99</strong> HTML5 parser.</p>
          <a href="https://example.com" rel="noopener">Read more</a>
        </article>
      </main>
    </body>
  </html>
`);

// Strip unwanted tags before extracting clean text (useful for scrapers and RAG pipelines).
for (const el of doc.querySelectorAll("script, style, noscript")) {
  el.remove();
}

const post = doc.querySelector("article.post");
post?.getAttribute("data-id"); // "101"
post?.querySelector("h1")?.text; // "Hello Lexbor"
post?.querySelector("p.lead")?.innerHTML; // "Fast <strong>C99</strong> HTML5 parser."
post?.matches("article[data-id='101']"); // true

// Update attributes or document title and serialize back to HTML.
post?.setAttribute("data-parsed", "true");
doc.title = "Cleaned Article";
const html = doc.html();
```

### Zero-copy buffer parsing and async parsing

When fetching pages over HTTP or reading files from disk, pass the raw UTF-8 `Uint8Array`,
`Buffer` or `ArrayBuffer` straight into `parse()` or `parseAsync()` to avoid decoding the
full document into a UTF-16 JavaScript string first:

```js
const res = await fetch("https://example.com");
const bytes = new Uint8Array(await res.arrayBuffer());

// Synchronous zero-copy parse
const doc = parse(bytes);

// Off-thread parse on the Node-API thread pool
const asyncDoc = await parseAsync(bytes);
```

## API reference

### Top-level functions

```ts
export function parse(html: string): Document;
export function parse(html: ArrayBufferView | ArrayBuffer): Document;
export function parseAsync(html: string): Promise<Document>;
export function parseAsync(html: ArrayBufferView | ArrayBuffer): Promise<Document>;
```

### `Document`

```ts
export class Document {
  protected constructor();
  title: string;
  readonly head: Element | null;
  readonly body: Element | null;
  readonly root: Element | null;
  querySelector(selector: string): Element | null;
  querySelectorAll(selector: string): Element[];
  html(): string;
  text(): string;
}
```

### `Element`

```ts
export class Element {
  protected constructor();
  readonly tagName: string;
  readonly id: string;
  readonly className: string;
  readonly text: string;
  readonly innerHTML: string;
  readonly outerHTML: string;
  getAttribute(name: string): string | undefined;
  setAttribute(name: string, value: string): void;
  removeAttribute(name: string): void;
  hasAttribute(name: string): boolean;
  attributes(): Record<string, string>;
  querySelector(selector: string): Element | null;
  querySelectorAll(selector: string): Element[];
  matches(selector: string): boolean;
  readonly parent: Element | null;
  readonly children: Element[];
  readonly firstElementChild: Element | null;
  readonly lastElementChild: Element | null;
  readonly nextElementSibling: Element | null;
  readonly previousElementSibling: Element | null;
  remove(): void;
}
```

### Lifetime and selector notes

- Every `Element` holds a shared reference to its owning document pool, so holding an
  `Element` after `Document` is garbage-collected or after `el.remove()` stays memory-safe.
- `querySelectorAll()` enables `LXB_SELECTORS_OPT_MATCH_FIRST`, deduplicating elements that
  match multiple comma-separated selectors (matching browser DOM semantics).
- Invalid CSS selectors throw an `Error` instead of silently returning empty results.

## Benchmarks

Measured on Apple M5 Pro, macOS 26.6.2, Node.js `v22.23.5` on a 210.6 KB HTML page
containing 500 article cards, navigation, styles and scripts, comparing
`@anybind/lexbor@0.1.0` against `cheerio@1.2.0`, `linkedom@0.18.15` and `jsdom@31.0.1`:

### Parse + CSS query (`article.card a[href]`) + extract 500 links

| Library | Time / op | Throughput | Relative speed |
| --- | --- | --- | --- |
| **`@anybind/lexbor` (`string`)** | **1.42 ms** | **702 ops/s** | **1.0× (baseline)** |
| **`@anybind/lexbor` (`Uint8Array` zero-copy)** | **1.45 ms** | **691 ops/s** | **0.98×** |
| `cheerio` (`1.2.0`) | 8.23 ms | 121 ops/s | 5.8× slower |
| `linkedom` (`0.18.15`) | 12.71 ms | 79 ops/s | 9.0× slower |
| `jsdom` (`31.0.1`) | 33.58 ms | 30 ops/s | 23.6× slower |

### RAG cleanup: parse + strip `<script>`/`<style>` + extract `body.text`

| Library | Time / op | Throughput | Speedup |
| --- | --- | --- | --- |
| **`@anybind/lexbor` (`Uint8Array`)** | **1.17 ms** | **857 ops/s** | **7.6× faster** |
| `cheerio` (`1.2.0`) | 8.87 ms | 113 ops/s | 1.0× |
