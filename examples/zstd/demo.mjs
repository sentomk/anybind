import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const require = createRequire(import.meta.url);
const zstd = require(
  fileURLToPath(new URL("./build/zstd.node", import.meta.url)),
);
const { Compressor, Decompressor, CParameter, Strategy, ResetDirective } = zstd;

const encoder = new TextEncoder();
const decoder = new TextDecoder();
const text = "anybind binds C++ to every Node-API runtime. ".repeat(2000);
const input = encoder.encode(text);

assert.match(zstd.versionString(), /^1\.5\./);
assert.ok(zstd.minLevel() < 0 && zstd.maxLevel() >= 19);

// One-shot: any typed array, Buffer or ArrayBuffer is read in place.
const packed = zstd.compress(input, 3);
assert.ok(packed instanceof Uint8Array);
assert.ok(packed.length < input.length / 20);
assert.equal(decoder.decode(zstd.decompress(packed)), text);
assert.equal(decoder.decode(zstd.decompress(packed.slice().buffer)), text);
assert.equal(
  decoder.decode(zstd.decompress(zstd.compress(input.subarray(10, 20)))),
  text.slice(10, 20),
);

// The frame records its 64-bit content size, which comes back as a bigint.
assert.equal(zstd.getFrameContentSize(packed), BigInt(input.length));
const header = zstd.getFrameHeader(packed);
assert.equal(header.contentSize, BigInt(input.length));
assert.equal(typeof header.windowSize, "bigint");
assert.equal(header.skippable, false);
assert.equal(header.hasChecksum, false);
assert.ok(zstd.isFrame(packed));
assert.ok(!zstd.isFrame(input));
assert.throws(() => zstd.getFrameContentSize(input), /not a valid zstd frame/);

// Zero-copy output: compress into a caller-owned buffer.
const dst = Buffer.allocUnsafe(zstd.compressBound(input.length));
const written = zstd.compressInto(input, dst);
assert.equal(decoder.decode(zstd.decompress(dst.subarray(0, written))), text);
assert.throws(
  () => zstd.compressInto(input, new Uint8Array(8)),
  /Destination buffer is too small/,
);

// Corrupt and truncated input, and the output limit.
assert.throws(
  () => zstd.decompress(packed.subarray(0, packed.length - 4)),
  /middle of a frame/,
);
assert.throws(() => zstd.decompress(input), /Unknown frame descriptor/);
assert.throws(() => zstd.decompress(new Uint8Array(0)), /input is empty/);
assert.throws(() => zstd.decompress(packed, 1000), /exceeds maxOutputSize/);

// Concatenated frames decompress together; findFrameCompressedSize splits them.
const a = zstd.compress(encoder.encode("first;"));
const b = zstd.compress(encoder.encode("second"));
const both = new Uint8Array([...a, ...b]);
assert.equal(decoder.decode(zstd.decompress(both)), "first;second");
assert.equal(zstd.findFrameCompressedSize(both), a.length);

// Async work runs on the thread pool and resolves with a new Uint8Array.
const [asyncPacked, ...parallel] = await Promise.all([
  zstd.compressAsync(input, 19),
  ...Array.from({ length: 8 }, (_, i) =>
    zstd.compressAsync(encoder.encode(`${i}:${text}`)),
  ),
]);
assert.ok(asyncPacked.length <= packed.length);
assert.equal(decoder.decode(await zstd.decompressAsync(asyncPacked)), text);
for (const [i, frame] of parallel.entries()) {
  assert.equal(decoder.decode(zstd.decompress(frame)), `${i}:${text}`);
}
await assert.rejects(zstd.decompressAsync(input), /Unknown frame descriptor/);
// Async takes a copy, so changing the input afterwards does not race the work.
const scratch = encoder.encode(text);
const pending = zstd.compressAsync(scratch);
scratch.fill(0);
assert.equal(decoder.decode(zstd.decompress(await pending)), text);

// A Compressor keeps its parameters across frames.
const c = new Compressor(5);
assert.equal(c.getParameter(CParameter.compressionLevel), 5);
c.setParameter(CParameter.checksumFlag, 1);
c.setParameter(CParameter.strategy, Strategy.btultra2);
const bounds = zstd.paramBounds(CParameter.windowLog);
assert.ok(bounds.lowerBound >= 10 && bounds.upperBound >= 27);
assert.throws(
  () => c.setParameter(CParameter.windowLog, bounds.upperBound + 1),
  /out of bound/,
);
const checked = c.compress(input);
assert.equal(zstd.getFrameHeader(checked).hasChecksum, true);
assert.equal(decoder.decode(zstd.decompress(checked)), text);
assert.equal(
  decoder.decode(zstd.decompress(await c.compressAsync(input))),
  text,
);
c.reset(ResetDirective.sessionAndParameters);
assert.equal(c.getParameter(CParameter.checksumFlag), 0);

// Streaming: chunks in, chunks out. Without a pledged size the header has none.
const chunks = [];
for (let i = 0; i < input.length; i += 4096) {
  chunks.push(c.update(input.subarray(i, i + 4096)));
}
chunks.push(c.flush());
chunks.push(c.end());
const streamed = Buffer.concat(chunks);
assert.equal(zstd.getFrameContentSize(streamed), undefined);
assert.equal(decoder.decode(zstd.decompress(streamed)), text);

// A pledged size (number or bigint) is written into the next frame.
c.setPledgedSize(BigInt(input.length));
const pledged = Buffer.concat([c.update(input), c.end()]);
assert.equal(zstd.getFrameContentSize(pledged), BigInt(input.length));
// Streaming more than the pledged size fails.
c.setPledgedSize(5);
assert.throws(() => c.update(input), /Src size is incorrect/);
// A failed call drops the broken frame, so the context is ready for the next one.
assert.equal(decoder.decode(zstd.decompress(c.compress(input))), text);

// Streaming decompression, fed a few bytes at a time.
const d = new Decompressor();
const pieces = [];
for (let i = 0; i < streamed.length; i += 7) {
  pieces.push(d.update(streamed.subarray(i, i + 7)));
}
assert.equal(decoder.decode(Buffer.concat(pieces)), text);
assert.equal(decoder.decode(d.decompress(packed)), text);
assert.equal(decoder.decode(await d.decompressAsync(packed)), text);
d.setWindowLogMax(10);
assert.throws(() => d.decompress(streamed), /Frame requires too much memory/);
d.setWindowLogMax(27);
assert.equal(decoder.decode(d.decompress(streamed)), text);

// Dictionaries: small, similar messages compress far better with one.
const samples = Array.from({ length: 2000 }, (_, i) =>
  encoder.encode(
    JSON.stringify({
      id: i,
      user: `user-${i % 97}`,
      action: ["login", "logout", "upload", "delete"][i % 4],
      ok: i % 3 !== 0,
    }),
  ),
);
const dict = await zstd.trainDictionaryAsync(samples, 4096);
assert.ok(dict.length > 0 && dict.length <= 4096);
const dictId = zstd.getDictId(dict);
assert.equal(typeof dictId, "number");
assert.equal(zstd.getDictId(encoder.encode("raw content")), undefined);

const message = samples[123];
const withDict = new Compressor(3);
withDict.loadDictionary(dict);
const small = withDict.compress(message);
assert.ok(small.length < zstd.compress(message).length);
assert.equal(zstd.getFrameHeader(small).dictId, dictId);
assert.throws(() => zstd.decompress(small), /Dictionary mismatch/);
const dd = new Decompressor();
dd.loadDictionary(dict);
assert.deepEqual(dd.decompress(small), message);

console.log(
  `zstd ${zstd.versionString()}: ${input.length} -> ${packed.length} bytes; ` +
    `dictionary ${dictId} shrinks a ${message.length}-byte message to ${small.length} bytes`,
);
