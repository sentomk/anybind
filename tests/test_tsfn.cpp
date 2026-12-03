#include <anybind/anybind.h>
#include <stddef.h>
#include <stdint.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct StoredCallbacks {
  std::vector<anybind::threadsafe_function<void()>> kept;
};

}  // namespace

ANYBIND_MODULE(test_tsfn, m) {
  using namespace anybind::literals;

  napi_env env = m.env();

  // Fire-and-forget calls from a detached OS thread.
  m.def(
      "emitFromThread",
      [](int count, anybind::threadsafe_function<void(int)> on_tick,
         anybind::threadsafe_function<void()> on_done) {
        std::thread([count, on_tick = std::move(on_tick), on_done = std::move(on_done)]() mutable {
          for (int i = 1; i <= count; ++i) {
            on_tick.call(i);
          }
          on_done.call();
        }).detach();
      },
      "count"_a, "onTick"_a, "onDone"_a);

  // Concurrent calls from multiple OS threads sharing copies of one handle.
  m.def(
      "emitParallel",
      [](int threads, int per_thread, anybind::threadsafe_function<void(int)> on_tick,
         anybind::threadsafe_function<void()> on_done) {
        std::thread([threads, per_thread, on_tick = std::move(on_tick),
                     on_done = std::move(on_done)]() mutable {
          std::vector<std::thread> workers;
          workers.reserve(static_cast<size_t>(threads));
          for (int t = 0; t < threads; ++t) {
            workers.emplace_back([per_thread, cb = on_tick] {
              for (int i = 0; i < per_thread; ++i) cb(1);
            });
          }
          for (auto& w : workers) w.join();
          on_done();
        }).detach();
      },
      "threads"_a, "perThread"_a, "onTick"_a, "onDone"_a);

  // Blocking call with a return value from a thread-pool worker (propagates JS errors too).
  m.def(
      "mapFromWorker",
      [](std::vector<int> values, anybind::threadsafe_function<int(int)> transform) {
        return anybind::async([values = std::move(values), transform = std::move(transform)] {
          std::vector<int> out;
          out.reserve(values.size());
          for (int v : values) out.push_back(transform.call(v));
          return out;
        });
      },
      "values"_a, "transform"_a);

  // Waiting for each void callback via call_async guarantees strict completion before resolve.
  m.def(
      "streamBytes",
      [](std::vector<std::string> chunks,
         anybind::threadsafe_function<void(anybind::bytes)> on_chunk) {
        return anybind::async([chunks = std::move(chunks), on_chunk = std::move(on_chunk)] {
          for (const auto& chunk : chunks) {
            on_chunk.call_async(anybind::bytes(chunk)).get();
          }
        });
      },
      "chunks"_a, "onChunk"_a);

  // Deadlock guard: blocking call() for a return value on the JS thread must throw.
  m.def(
      "blockOnJsThread", [](anybind::threadsafe_function<int(int)> fn) { return fn.call(1); },
      "fn"_a);

  // Bounded queue created via threadsafe_function::create() and non-blocking try_call().
  m.def(
      "boundedTryCall",
      [](anybind::function fn) {
        auto tsfn = anybind::threadsafe_function<void(int)>::create(fn, 1, "boundedTryCall");
        std::vector<bool> accepted;
        accepted.push_back(tsfn.try_call(1));
        accepted.push_back(tsfn.try_call(2));
        accepted.push_back(tsfn.try_call(3));
        tsfn.release();
        return accepted;
      },
      "fn"_a);

  // A JS exception reaches C++ as anybind::js_error with its name, message and stack.
  m.def(
      "describeThrow",
      [](anybind::threadsafe_function<void()> fn) {
        return anybind::async([fn = std::move(fn)] {
          try {
            fn.call_async().get();
          } catch (const anybind::js_error& e) {
            return std::vector<std::string>{e.name(), e.message(),
                                            e.stack().empty() ? "" : "stack"};
          }
          return std::vector<std::string>{};
        });
      },
      "fn"_a);

  // Blocking calls on the JS thread must not wait for a full bounded queue: only the JS
  // thread drains it, so they fail instead of deadlocking.
  m.def(
      "boundedCallOnJsThread",
      [](anybind::function fn) {
        auto tsfn = anybind::threadsafe_function<void(int)>::create(fn, 1, "boundedCall");
        std::vector<bool> accepted;
        accepted.push_back(tsfn.call(1));
        accepted.push_back(tsfn.call(2));
        bool future_failed = false;
        try {
          tsfn.call_async(3).get();
        } catch (const std::runtime_error&) {
          future_failed = true;
        }
        accepted.push_back(!future_failed);
        tsfn.release();
        return accepted;
      },
      "fn"_a);

  // Explicit release() and abort() mark the handle closed and reject further calls.
  m.def(
      "releaseAndCall",
      [](anybind::threadsafe_function<void(int)> fn) {
        const bool before = static_cast<bool>(fn);
        fn.release();
        fn.release();  // Idempotent.
        const bool after = static_cast<bool>(fn);
        const bool queued = fn.call(42);
        bool future_rejected = false;
        try {
          fn.call_async(42).get();
        } catch (const std::runtime_error&) {
          future_rejected = true;
        }
        return before && !after && !queued && future_rejected;
      },
      "fn"_a);

  m.def(
      "abortAndCall",
      [](anybind::threadsafe_function<void(int)> fn) {
        fn.abort();
        fn.abort();  // Idempotent.
        return !static_cast<bool>(fn) && !fn.call(1);
      },
      "fn"_a);

  // unref() / ref() thread safety and event-loop exit behavior.
  m.def(
      "storeUnref",
      [env](anybind::threadsafe_function<void()> fn) {
        fn.unref();
        fn.ref();
        fn.unref();
        anybind::env_data<StoredCallbacks>(env).kept.push_back(std::move(fn));
      },
      "fn"_a);

  m.def(
      "unrefOffThread",
      [](anybind::threadsafe_function<void()> fn) {
        return anybind::async([fn = std::move(fn)] { fn.unref(); });
      },
      "fn"_a);

  // Optional threadsafe callback parameter.
  m.def(
      "maybeNotify",
      [](int value, std::optional<anybind::threadsafe_function<void(int)>> on_value) {
        return anybind::async([value, on_value = std::move(on_value)] {
          if (on_value) on_value->call_async(value).get();
          return on_value.has_value();
        });
      },
      "value"_a, "onValue"_a);
}
