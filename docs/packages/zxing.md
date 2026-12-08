# @anybind/zxing

Source: [`packages/zxing`](https://github.com/sentomk/anybind-packages/tree/main/packages/zxing) ·
npm: [`@anybind/zxing`](https://www.npmjs.com/package/@anybind/zxing)

A native C++20 barcode and QR code reader and generator built on
[zxing-cpp](https://github.com/zxing-cpp/zxing-cpp) (`v3.2.1`, with its bundled `zint`
writer backend). It decodes directly from zero-copy raw pixel buffers (grayscale, RGB, RGBA,
BGR, BGRA, etc. — ready to pair with `sharp` or Canvas `ImageData`) and generates grayscale
bitmaps, crisp SVGs and Unicode terminal art.

## Install

```sh
npm install @anybind/zxing
```

## Quick start

```js
import {
  Binarizer,
  ImageFormat,
  TextMode,
  readBarcodes,
  readBarcodesAsync,
  supportedFormats,
  writeBarcode,
  writeBarcodeAsync,
} from "@anybind/zxing";

// 1. Generate a QR code (returns grayscale pixels, SVG string, and terminal UTF-8 art).
const qr = writeBarcode("https://github.com/sentomk/anybind", {
  format: "QRCode",
  options: "ecLevel=M",
  scale: 6,
});

// 2. Decode from a zero-copy raw pixel buffer.
const results = readBarcodes(qr.data, qr.width, qr.height, ImageFormat.Lum, {
  formats: ["QRCode"],
  binarizer: Binarizer.LocalAverage,
  textMode: TextMode.HRI,
});
console.log(results[0].text, results[0].format, results[0].position);

// 3. Encode arbitrary binary payloads directly via Uint8Array.
const binQr = writeBarcode(new Uint8Array([0x00, 0x01, 0x7f, 0xff]), {
  format: "QRCode",
  scale: 6,
});

// 4. Run decoding or encoding off the event loop on the Node-API thread pool.
const dm = await writeBarcodeAsync("ANYBIND-2026", { format: "DataMatrix", scale: 6 });
const asyncResults = await readBarcodesAsync(dm.data, dm.width, dm.height, ImageFormat.Lum);

// 5. Inspect all supported formats (e.g. "AllReadable", "AllCreatable", "AllLinear").
console.log(supportedFormats("AllReadable"));
```

### Pairing with `sharp` to scan PNG / JPEG files

`@anybind/zxing` operates on raw pixel buffers without bundling image codecs, keeping the
binary small and zero-copy when paired with `sharp`:

```js
import sharp from "sharp";
import { ImageFormat, readBarcodes } from "@anybind/zxing";

const { data, info } = await sharp("photo.png")
  .greyscale()
  .raw()
  .toBuffer({ resolveWithObject: true });

const barcodes = readBarcodes(data, info.width, info.height, ImageFormat.Lum);
```

## API reference

### Enums

```ts
export declare const ImageFormat: {
  readonly Lum: 16777216;
  readonly LumA: 33554432;
  readonly RGB: 50331906;
  readonly BGR: 50462976;
  readonly RGBA: 67109122;
  readonly ARGB: 67174915;
  readonly BGRA: 67240192;
  readonly ABGR: 67305985;
};

export declare const Binarizer: {
  readonly LocalAverage: 0;
  readonly GlobalHistogram: 1;
  readonly FixedThreshold: 2;
  readonly BoolCast: 3;
};

export declare const TextMode: {
  readonly Plain: 0;
  readonly ECI: 1;
  readonly HRI: 2;
  readonly Escaped: 3;
  readonly Hex: 4;
  readonly HexECI: 5;
};
```

### Functions

```ts
export function readBarcodes(
  pixels: ArrayBufferView | ArrayBuffer,
  width: number,
  height: number,
  format?: ImageFormat,
  options?: {
    formats?: string[];
    tryHarder?: boolean;
    tryRotate?: boolean;
    tryInvert?: boolean;
    tryDownscale?: boolean;
    tryDenoise?: boolean;
    isPure?: boolean;
    maxNumberOfSymbols?: number;
    returnErrors?: boolean;
    binarizer?: Binarizer;
    textMode?: TextMode;
  },
): BarcodeResult[];

export function readBarcodesAsync(
  pixels: ArrayBufferView | ArrayBuffer,
  width: number,
  height: number,
  format?: ImageFormat,
  options?: ReadOptions,
): Promise<BarcodeResult[]>;

export function writeBarcode(content: string, options?: WriteOptions): WriteResult;
export function writeBarcode(
  content: ArrayBufferView | ArrayBuffer,
  options?: WriteOptions,
): WriteResult;

export function writeBarcodeAsync(content: string, options?: WriteOptions): Promise<WriteResult>;
export function writeBarcodeAsync(
  content: ArrayBufferView | ArrayBuffer,
  options?: WriteOptions,
): Promise<WriteResult>;

export function supportedFormats(filter?: string): string[];
```

### Result shapes

```ts
interface Point {
  x: number;
  y: number;
}

interface BarcodeResult {
  isValid: boolean;
  format: string;
  text: string;
  bytes: Uint8Array;
  contentType: string;
  position: {
    topLeft: Point;
    topRight: Point;
    bottomRight: Point;
    bottomLeft: Point;
  };
  rotation: number;
  isMirrored: boolean;
  isInverted: boolean;
  symbologyIdentifier: string;
  error?: string;
}

interface WriteOptions {
  format?: string; // default: "QRCode"
  options?: string; // zxing-cpp creator options, e.g. "ecLevel=M" or "ecLevel=30%, gs1"
  scale?: number; // module pixel size (default: 4)
  rotate?: number; // 0, 90, 180, or 270 (default: 0)
  invert?: boolean; // default: false
  addHRT?: boolean; // human-readable text for linear codes (default: false)
  addQuietZones?: boolean; // default: true
}

interface WriteResult {
  format: string;
  width: number;
  height: number;
  data: Uint8Array; // grayscale Lum bitmap (width * height bytes)
  svg: string;
  utf8: string;
}
```

## Benchmarks

Measured on Apple M5 Pro, macOS 26.6.2, Node.js `v22.23.5` on a 600×600 RGBA buffer
(1,406 KB) containing a centered 328×328 QR code, comparing `@anybind/zxing@0.1.0` against
`zxing-wasm@3.1.8`:

| Workload | `@anybind/zxing` | `zxing-wasm` (`3.1.8`) | Speedup |
| --- | --- | --- | --- |
| Decode 600×600 RGBA (all formats) | **2.24 ms/op** (447 ops/s) | 4.23 ms/op (237 ops/s) | **1.89×** |
| Decode 600×600 RGBA (`QRCode` only) | **0.40 ms/op** (2,528 ops/s) | 0.95 ms/op (1,054 ops/s) | **2.40×** |
| Encode QR code (`scale: 6`, bitmap + SVG) | **0.23 ms/op** (4,368 ops/s) | 1.07 ms/op (937 ops/s) | **4.66×** |

Because `@anybind/zxing` reads the caller's `Uint8Array` directly via `anybind::bytes_view`,
large pixel buffers avoid copying across WASM linear memory, and `readBarcodesAsync` /
`writeBarcodeAsync` scale across multiple cores via the Node-API thread pool.
