/*
 * Example anybind binding for zstd (Zstandard compression).
 * SPDX-License-Identifier: MIT
 */
#define ZSTD_STATIC_LINKING_ONLY  // ZSTD_getFrameHeader
#include <anybind/anybind.h>
#include <stddef.h>
#include <stdint.h>
#include <zdict.h>
#include <zstd.h>

#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using anybind::bigint;
using anybind::bytes;
using anybind::bytes_view;

/* Returns `code`, or throws zstd's description of it when it is an error. */
size_t check(size_t code) {
  if (ZSTD_isError(code)) throw std::runtime_error(std::string("zstd: ") + ZSTD_getErrorName(code));
  return code;
}

struct CCtxDeleter {
  void operator()(ZSTD_CCtx* p) const noexcept { ZSTD_freeCCtx(p); }
};
struct DCtxDeleter {
  void operator()(ZSTD_DCtx* p) const noexcept { ZSTD_freeDCtx(p); }
};
using cctx_ptr = std::unique_ptr<ZSTD_CCtx, CCtxDeleter>;
using dctx_ptr = std::unique_ptr<ZSTD_DCtx, DCtxDeleter>;

cctx_ptr make_cctx() {
  cctx_ptr ctx(ZSTD_createCCtx());
  if (!ctx) throw std::bad_alloc();
  return ctx;
}

dctx_ptr make_dctx() {
  dctx_ptr ctx(ZSTD_createDCtx());
  if (!ctx) throw std::bad_alloc();
  return ctx;
}

/*
 * Feeds `src` to a compression stream and returns the compressed bytes it produced.
 * `ZSTD_e_continue` may buffer input; `ZSTD_e_flush` and `ZSTD_e_end` drain everything.
 */
bytes compress_stream(ZSTD_CCtx* ctx, const uint8_t* src, size_t size, ZSTD_EndDirective mode) {
  std::vector<uint8_t> out;
  std::vector<uint8_t> chunk(ZSTD_CStreamOutSize());
  ZSTD_inBuffer in{src, size, 0};
  for (;;) {
    ZSTD_outBuffer o{chunk.data(), chunk.size(), 0};
    const size_t remaining = check(ZSTD_compressStream2(ctx, &o, &in, mode));
    out.insert(out.end(), chunk.data(), chunk.data() + o.pos);
    const bool done = mode == ZSTD_e_continue ? in.pos == in.size : remaining == 0;
    if (done) break;
  }
  return bytes(std::move(out));
}

/*
 * Decompresses every frame in `src` (concatenated frames are allowed), failing if the
 * output would exceed `max_size`. Frames that record their content size reserve it up
 * front; others grow as they decode.
 */
bytes decompress_stream(ZSTD_DCtx* ctx, const uint8_t* src, size_t size,
                        std::optional<size_t> max_size) {
  if (size == 0) throw std::runtime_error("zstd: input is empty");
  std::vector<uint8_t> out;
  const unsigned long long hint = ZSTD_getFrameContentSize(src, size);
  if (hint != ZSTD_CONTENTSIZE_UNKNOWN && hint != ZSTD_CONTENTSIZE_ERROR &&
      hint <= max_size.value_or(SIZE_MAX)) {
    out.reserve(static_cast<size_t>(hint));
  }
  std::vector<uint8_t> chunk(ZSTD_DStreamOutSize());
  ZSTD_inBuffer in{src, size, 0};
  size_t pending = 0;
  while (in.pos < in.size || pending > 0) {
    ZSTD_outBuffer o{chunk.data(), chunk.size(), 0};
    const size_t before = in.pos;
    pending = check(ZSTD_decompressStream(ctx, &o, &in));
    if (max_size && out.size() + o.pos > *max_size)
      throw std::runtime_error("zstd: decompressed data exceeds maxOutputSize");
    out.insert(out.end(), chunk.data(), chunk.data() + o.pos);
    // No input consumed and no output produced: the frame is cut short.
    if (in.pos == before && o.pos == 0) break;
  }
  if (pending > 0) throw std::runtime_error("zstd: input ends in the middle of a frame");
  return bytes(std::move(out));
}

/* Fields of a zstd frame header, read without decompressing. */
struct FrameHeader {
  /* Size of the decompressed content, when the frame records it. */
  std::optional<bigint<uint64_t>> contentSize;
  bigint<uint64_t> windowSize;
  uint32_t blockSizeMax;
  bool skippable;
  uint32_t headerSize;
  uint32_t dictId;
  bool hasChecksum;
};

FrameHeader frame_header(bytes_view frame) {
  ZSTD_frameHeader h{};
  const size_t need = check(ZSTD_getFrameHeader(&h, frame.data(), frame.size()));
  if (need > 0) {
    throw std::runtime_error("zstd: frame header needs " + std::to_string(need) + " bytes, got " +
                             std::to_string(frame.size()));
  }
  FrameHeader out{};
  if (h.frameContentSize != ZSTD_CONTENTSIZE_UNKNOWN) out.contentSize = h.frameContentSize;
  out.windowSize = h.windowSize;
  out.blockSizeMax = h.blockSizeMax;
  out.skippable = h.frameType == ZSTD_skippableFrame;
  out.headerSize = h.headerSize;
  out.dictId = h.dictID;
  out.hasChecksum = h.checksumFlag != 0;
  return out;
}

/* Decompressed size recorded in the first frame, or `undefined` if it does not record one. */
std::optional<bigint<uint64_t>> content_size(bytes_view frame) {
  const unsigned long long size = ZSTD_getFrameContentSize(frame.data(), frame.size());
  if (size == ZSTD_CONTENTSIZE_ERROR) throw std::runtime_error("zstd: not a valid zstd frame");
  if (size == ZSTD_CONTENTSIZE_UNKNOWN) return std::nullopt;
  return bigint<uint64_t>(size);
}

bytes compress_once(const uint8_t* src, size_t size, int level) {
  std::vector<uint8_t> out(ZSTD_compressBound(size));
  out.resize(check(ZSTD_compress(out.data(), out.size(), src, size, level)));
  return bytes(std::move(out));
}

/* Trains a dictionary of at most `capacity` bytes from samples, concatenated as ZDICT expects. */
bytes train_dictionary(const std::vector<bytes>& samples, size_t capacity) {
  std::vector<uint8_t> joined;
  std::vector<size_t> sizes;
  sizes.reserve(samples.size());
  for (const auto& s : samples) {
    joined.insert(joined.end(), s.begin(), s.end());
    sizes.push_back(s.size());
  }
  if (sizes.size() > UINT32_MAX) throw std::runtime_error("zstd: too many samples");
  std::vector<uint8_t> dict(capacity);
  const size_t n = ZDICT_trainFromBuffer(dict.data(), dict.size(), joined.data(), sizes.data(),
                                         static_cast<unsigned>(sizes.size()));
  if (ZDICT_isError(n)) throw std::runtime_error(std::string("zstd: ") + ZDICT_getErrorName(n));
  dict.resize(n);
  return bytes(std::move(dict));
}

/* Inclusive range of values a compression parameter accepts. */
struct Bounds {
  int lowerBound;
  int upperBound;
};

/*
 * A reusable compression context: parameters, an optional dictionary and a streaming
 * session. Held in a `shared_ptr` so async work keeps it alive; the mutex serializes
 * calls from JavaScript and from the thread pool.
 */
class Compressor : public std::enable_shared_from_this<Compressor> {
 public:
  explicit Compressor(int level) : ctx_(make_cctx()) {
    set_parameter(ZSTD_c_compressionLevel, level);
  }

  void set_parameter(ZSTD_cParameter param, int value) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_CCtx_setParameter(ctx_.get(), param, value));
  }

  int get_parameter(ZSTD_cParameter param) const {
    std::lock_guard<std::mutex> lock(mutex_);
    int value = 0;
    check(ZSTD_CCtx_getParameter(ctx_.get(), param, &value));
    return value;
  }

  /* Uses `dict` (raw content or a trained dictionary) for every following frame. */
  void load_dictionary(bytes_view dict) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_CCtx_loadDictionary(ctx_.get(), dict.data(), dict.size()));
  }

  /* Declares the total size of the next streamed frame, so its header records it. */
  void set_pledged_size(bigint<uint64_t> size) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_CCtx_setPledgedSrcSize(ctx_.get(), size));
  }

  void reset(ZSTD_ResetDirective directive) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_CCtx_reset(ctx_.get(), directive));
  }

  /* One complete frame, with the current parameters and dictionary. */
  bytes compress(bytes_view src) {
    std::lock_guard<std::mutex> lock(mutex_);
    return guarded([&] {
      std::vector<uint8_t> out(ZSTD_compressBound(src.size()));
      out.resize(check(ZSTD_compress2(ctx_.get(), out.data(), out.size(), src.data(), src.size())));
      return bytes(std::move(out));
    });
  }

  anybind::async_task<bytes> compress_async(bytes src) {
    return anybind::async("Compressor.compressAsync",
                          [self = shared_from_this(), src = std::move(src)] {
                            return self->compress(bytes_view(src));
                          });
  }

  bytes stream(bytes_view chunk, ZSTD_EndDirective mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    return guarded([&] { return compress_stream(ctx_.get(), chunk.data(), chunk.size(), mode); });
  }

 private:
  /* Runs `fn`; if it throws, drops the broken frame so the context is usable again. */
  template <typename Fn>
  bytes guarded(Fn&& fn) {
    try {
      return fn();
    } catch (...) {
      ZSTD_CCtx_reset(ctx_.get(), ZSTD_reset_session_only);
      throw;
    }
  }

  mutable std::mutex mutex_;
  cctx_ptr ctx_;
};

/* A reusable decompression context, the counterpart of `Compressor`. */
class Decompressor : public std::enable_shared_from_this<Decompressor> {
 public:
  Decompressor() : ctx_(make_dctx()) {}

  /* Rejects frames that need a window larger than 2^log bytes (default 2^27). */
  void set_window_log_max(int log) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_DCtx_setParameter(ctx_.get(), ZSTD_d_windowLogMax, log));
  }

  void load_dictionary(bytes_view dict) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_DCtx_loadDictionary(ctx_.get(), dict.data(), dict.size()));
  }

  void reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_DCtx_reset(ctx_.get(), ZSTD_reset_session_only));
  }

  /* All frames in `src`, which must end on a frame boundary. */
  bytes decompress(bytes_view src, std::optional<size_t> max_size) {
    std::lock_guard<std::mutex> lock(mutex_);
    check(ZSTD_DCtx_reset(ctx_.get(), ZSTD_reset_session_only));
    return guarded([&] { return decompress_stream(ctx_.get(), src.data(), src.size(), max_size); });
  }

  anybind::async_task<bytes> decompress_async(bytes src, std::optional<size_t> max_size) {
    return anybind::async("Decompressor.decompressAsync",
                          [self = shared_from_this(), src = std::move(src), max_size] {
                            return self->decompress(bytes_view(src), max_size);
                          });
  }

  /* Decodes the next piece of a stream; frames may span several calls. */
  bytes update(bytes_view chunk) {
    std::lock_guard<std::mutex> lock(mutex_);
    return guarded([&] {
      std::vector<uint8_t> out;
      std::vector<uint8_t> buf(ZSTD_DStreamOutSize());
      ZSTD_inBuffer in{chunk.data(), chunk.size(), 0};
      for (;;) {
        ZSTD_outBuffer o{buf.data(), buf.size(), 0};
        check(ZSTD_decompressStream(ctx_.get(), &o, &in));
        out.insert(out.end(), buf.data(), buf.data() + o.pos);
        // Done once all input is consumed and the output buffer was not filled.
        if (in.pos == in.size && o.pos < o.size) break;
      }
      return bytes(std::move(out));
    });
  }

 private:
  /* Runs `fn`; if it throws, drops the broken frame so the context is usable again. */
  template <typename Fn>
  bytes guarded(Fn&& fn) {
    try {
      return fn();
    } catch (...) {
      ZSTD_DCtx_reset(ctx_.get(), ZSTD_reset_session_only);
      throw;
    }
  }

  std::mutex mutex_;
  dctx_ptr ctx_;
};

}  // namespace

ANYBIND_STRUCT(FrameHeader, contentSize, windowSize, blockSizeMax, skippable, headerSize, dictId,
               hasChecksum);
ANYBIND_STRUCT(Bounds, lowerBound, upperBound);

ANYBIND_MODULE(zstd, m) {
  using namespace anybind::literals;
  using anybind::doc;

  anybind::enum_<ZSTD_strategy>(m, "Strategy")
      .value("fast", ZSTD_fast)
      .value("dfast", ZSTD_dfast)
      .value("greedy", ZSTD_greedy)
      .value("lazy", ZSTD_lazy)
      .value("lazy2", ZSTD_lazy2)
      .value("btlazy2", ZSTD_btlazy2)
      .value("btopt", ZSTD_btopt)
      .value("btultra", ZSTD_btultra)
      .value("btultra2", ZSTD_btultra2);

  anybind::enum_<ZSTD_cParameter>(m, "CParameter")
      .value("compressionLevel", ZSTD_c_compressionLevel)
      .value("windowLog", ZSTD_c_windowLog)
      .value("hashLog", ZSTD_c_hashLog)
      .value("chainLog", ZSTD_c_chainLog)
      .value("searchLog", ZSTD_c_searchLog)
      .value("minMatch", ZSTD_c_minMatch)
      .value("targetLength", ZSTD_c_targetLength)
      .value("strategy", ZSTD_c_strategy)
      .value("targetCBlockSize", ZSTD_c_targetCBlockSize)
      .value("enableLongDistanceMatching", ZSTD_c_enableLongDistanceMatching)
      .value("ldmHashLog", ZSTD_c_ldmHashLog)
      .value("ldmMinMatch", ZSTD_c_ldmMinMatch)
      .value("ldmBucketSizeLog", ZSTD_c_ldmBucketSizeLog)
      .value("ldmHashRateLog", ZSTD_c_ldmHashRateLog)
      .value("contentSizeFlag", ZSTD_c_contentSizeFlag)
      .value("checksumFlag", ZSTD_c_checksumFlag)
      .value("dictIDFlag", ZSTD_c_dictIDFlag);

  anybind::enum_<ZSTD_ResetDirective>(m, "ResetDirective")
      .value("sessionOnly", ZSTD_reset_session_only)
      .value("parameters", ZSTD_reset_parameters)
      .value("sessionAndParameters", ZSTD_reset_session_and_parameters);

  m.def("versionString", [] { return std::string(ZSTD_versionString()); });
  m.def("versionNumber", [] { return ZSTD_versionNumber(); });
  m.def("minLevel", [] { return ZSTD_minCLevel(); });
  m.def("maxLevel", [] { return ZSTD_maxCLevel(); });
  m.def("defaultLevel", [] { return ZSTD_defaultCLevel(); });
  m.def(
      "paramBounds",
      [](ZSTD_cParameter param) {
        const ZSTD_bounds b = ZSTD_cParam_getBounds(param);
        check(b.error);
        return Bounds{b.lowerBound, b.upperBound};
      },
      doc("Range of values `Compressor.setParameter` accepts for `param`."), "param"_a);

  m.def(
      "compressBound", [](size_t size) { return ZSTD_compressBound(size); },
      doc("Largest compressed size of `size` input bytes: a safe size for `compressInto`."),
      "size"_a);

  m.def(
      "compress",
      [](bytes_view src, int level) { return compress_once(src.data(), src.size(), level); },
      doc("Compresses `src` into one frame. The input is read in place, without a copy."), "src"_a,
      "level"_a = ZSTD_CLEVEL_DEFAULT);

  m.def(
      "compressInto",
      [](bytes_view src, anybind::mutable_bytes_view dst, int level) {
        return check(ZSTD_compress(dst.data(), dst.size(), src.data(), src.size(), level));
      },
      doc("Compresses `src` straight into `dst` and returns the number of bytes written. "
          "Size `dst` with `compressBound` to be sure it fits."),
      "src"_a, "dst"_a, "level"_a = ZSTD_CLEVEL_DEFAULT);

  m.def(
      "compressAsync",
      [](bytes src, int level) {
        return anybind::async("compressAsync", [src = std::move(src), level] {
          return compress_once(src.data(), src.size(), level);
        });
      },
      doc("Compresses a copy of `src` on the thread pool."), "src"_a,
      "level"_a = ZSTD_CLEVEL_DEFAULT);

  m.def(
      "decompress",
      [](bytes_view src, std::optional<size_t> max_size) {
        auto ctx = make_dctx();
        return decompress_stream(ctx.get(), src.data(), src.size(), max_size);
      },
      doc("Decompresses every frame in `src`. Frames need not record their size; "
          "`maxOutputSize` bounds the memory a hostile input can claim."),
      "src"_a, "maxOutputSize"_a = std::nullopt);

  m.def(
      "decompressAsync",
      [](bytes src, std::optional<size_t> max_size) {
        return anybind::async("decompressAsync", [src = std::move(src), max_size] {
          auto ctx = make_dctx();
          return decompress_stream(ctx.get(), src.data(), src.size(), max_size);
        });
      },
      doc("Decompresses a copy of `src` on the thread pool."), "src"_a,
      "maxOutputSize"_a = std::nullopt);

  m.def("getFrameContentSize", &content_size,
        doc("Decompressed size recorded in the first frame, or `undefined` if it is not recorded."),
        "frame"_a);
  m.def("getFrameHeader", &frame_header, doc("Reads the header of the first frame in `frame`."),
        "frame"_a);
  m.def(
      "findFrameCompressedSize",
      [](bytes_view src) { return check(ZSTD_findFrameCompressedSize(src.data(), src.size())); },
      doc("Length of the first frame in `src`, to split concatenated frames."), "src"_a);
  m.def(
      "isFrame", [](bytes_view src) { return ZSTD_isFrame(src.data(), src.size()) != 0; },
      doc("Whether `src` starts with a zstd or skippable frame magic number."), "src"_a);

  m.def("trainDictionary", &train_dictionary,
        doc("Trains a dictionary from sample messages. Pass a few hundred samples or more."),
        "samples"_a, "capacity"_a = size_t{112640});
  m.def(
      "trainDictionaryAsync",
      [](std::vector<bytes> samples, size_t capacity) {
        return anybind::async("trainDictionaryAsync", [samples = std::move(samples), capacity] {
          return train_dictionary(samples, capacity);
        });
      },
      doc("Trains a dictionary on the thread pool."), "samples"_a, "capacity"_a = size_t{112640});
  m.def(
      "getDictId",
      [](bytes_view dict) -> std::optional<uint32_t> {
        const unsigned id = ZDICT_getDictID(dict.data(), dict.size());
        if (id == 0) return std::nullopt;
        return id;
      },
      doc("ID of a trained dictionary, or `undefined` for raw content."), "dict"_a);

  anybind::class_<Compressor, std::shared_ptr<Compressor>>(
      m, "Compressor", doc("A reusable compression context with parameters and streaming."),
      anybind::init<int>{}, "level"_a = ZSTD_CLEVEL_DEFAULT)
      .def("setParameter", &Compressor::set_parameter, "param"_a, "value"_a)
      .def("getParameter", &Compressor::get_parameter, "param"_a)
      .def("loadDictionary", &Compressor::load_dictionary,
           doc("Uses `dict` for every following frame; an empty `dict` removes it."), "dict"_a)
      .def("setPledgedSize", &Compressor::set_pledged_size,
           doc("Declares the total size of the next streamed frame so its header records it."),
           "size"_a)
      .def("reset", &Compressor::reset, "directive"_a = ZSTD_reset_session_only)
      .def("compress", &Compressor::compress,
           doc("Compresses `src` into one frame with the current parameters."), "src"_a)
      .def("compressAsync", &Compressor::compress_async, "src"_a)
      .def(
          "update",
          [](Compressor& c, bytes_view chunk) { return c.stream(chunk, ZSTD_e_continue); },
          doc("Adds `chunk` to the current frame; returns whatever output is ready."), "chunk"_a)
      .def(
          "flush", [](Compressor& c) { return c.stream(bytes_view(), ZSTD_e_flush); },
          doc("Returns all data buffered so far, without ending the frame."))
      .def(
          "end", [](Compressor& c, bytes_view chunk) { return c.stream(chunk, ZSTD_e_end); },
          doc("Adds `chunk` and ends the frame; the next `update` starts a new one."), "chunk"_a)
      .def(
          "end", [](Compressor& c) { return c.stream(bytes_view(), ZSTD_e_end); },
          doc("Ends the frame; the next `update` starts a new one."));

  anybind::class_<Decompressor, std::shared_ptr<Decompressor>>(
      m, "Decompressor", doc("A reusable decompression context with streaming."))
      .def("setWindowLogMax", &Decompressor::set_window_log_max, "log"_a)
      .def("loadDictionary", &Decompressor::load_dictionary, "dict"_a)
      .def("reset", &Decompressor::reset, doc("Discards a partly decoded frame."))
      .def("decompress", &Decompressor::decompress, "src"_a, "maxOutputSize"_a = std::nullopt)
      .def("decompressAsync", &Decompressor::decompress_async, "src"_a,
           "maxOutputSize"_a = std::nullopt)
      .def("update", &Decompressor::update,
           doc("Decodes the next piece of a stream; frames may span several calls."), "chunk"_a);
}
