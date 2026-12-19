#pragma once

#include "short.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <semaphore>
#include <stdexcept>
#include <thread>
extern "C" {
#ifdef KEYLESS_QUALITY
struct DenoiseState;
struct RNNModel;
DenoiseState *rnnoise_create(RNNModel *);
void rnnoise_destroy(DenoiseState *);
int rnnoise_get_frame_size();
int rnnoise_init(DenoiseState *, RNNModel *);
float rnnoise_process_frame(DenoiseState *, float *, const float *);
#else
#include <rnnoise.h>
#endif
}
namespace kl {
using Clock = std::chrono::steady_clock;
constexpr int F = 480;
#ifdef KEYLESS_QUALITY
constexpr int Align = 960;
#else
constexpr int Align = 480;
#endif
constexpr int Warmup = Align / F;
// Choose this before starting audio. Never change the reported latency
// midstream.
inline int reserveFor(int maxBlock, bool threaded) {
  if (maxBlock < 1 || maxBlock > 1824)
    throw std::invalid_argument("host block");
  return threaded ? std::max(224, maxBlock + 96) : 48;
}
struct Frame {
  int64_t id = 0;
  float x[F]{}, dry[F]{};
  bool key[F]{};
};
template <int N> struct Queue {
  Frame q[N]{};
  alignas(64) std::atomic<unsigned> w{0}, r{0};
  bool push(const Frame &v) {
    unsigned i = w.load(std::memory_order_relaxed);
    if (i - r.load(std::memory_order_acquire) >= N)
      return false;
    q[i % N] = v;
    w.store(i + 1, std::memory_order_release);
    return true;
  }
  bool pop(Frame &v) {
    unsigned i = r.load(std::memory_order_relaxed);
    if (i == w.load(std::memory_order_acquire))
      return false;
    v = q[i % N];
    r.store(i + 1, std::memory_order_release);
    return true;
  }
};
static_assert(std::atomic<unsigned>::is_always_lock_free);
struct Pipeline {
  DenoiseState *st;
  ShortMask mask;
  void resetPaths() { mask = ShortMask{}; }
#ifdef KEYLESS_QUALITY
  Pipeline()
      : st(rnnoise_get_frame_size() == F ? rnnoise_create(nullptr) : nullptr) {
    if (!st)
      throw std::runtime_error("RNNoise init");
  }
  void reset() {
    healthy = rnnoise_init(st, nullptr) == 0;
    resetPaths();
  }
#else
  Pipeline() : st(rnnoise_create()) {
    if (!st)
      throw std::runtime_error("RNNoise init");
    // Initialize shared FFT tables once before any concurrent processing.
    static std::once_flag init;
    std::call_once(init, [&] {
      float zero[F]{};
      rnnoise_process_frame(st, zero, zero);
      rnnoise_init(st);
    });
  }
  void reset() {
    rnnoise_init(st);
    resetPaths();
  }
#endif
  bool healthy = true;
  ~Pipeline() { rnnoise_destroy(st); }
  Pipeline(const Pipeline &) = delete;
  void infer(Frame &f) {
    float in[F], out[F];
    for (int i = 0; i < F; i++)
      in[i] = 32768.f * f.x[i];
    rnnoise_process_frame(st, out, in);
    if (f.id < Warmup)
      return;
    for (int i = 0; i < F; i++) {
      if (f.key[i])
        mask.event(mask.now);
      f.x[i] = mask.step(f.dry[i], out[i] / 32768.f);
    }
  }
};
struct Stats {
  uint64_t frames = 0, miss = 0, inLost = 0, outLost = 0, stale = 0, bad = 0,
           down = 0, up = 0, requests = 0;
  uint64_t hist[10001]{};
  double maxUs = 0;
  void record(double us) {
    ++frames;
    ++hist[std::min(10000, int(us))];
    maxUs = std::max(maxUs, us);
  }
  int percentile(double p) const {
    uint64_t sum = 0;
    for (int i = 0; i <= 10000; i++) {
      sum += hist[i];
      if (sum >= p * frames)
        return i;
    }
    return 10000;
  }
};
// Inline mode is for hosts that permit bounded frame DSP on their audio thread.
// Threaded mode uses a single worker, never waiting for results in process().
class Engine {
  static constexpr int Fade = 48;
  Queue<16> input, output;
  Pipeline pipeline;
  Frame block, cur, next;
  float hist[4096]{};
  bool pulses[4096]{};
  int64_t pos = 0, expected = 0, recover = 0;
  bool ready = false, available = false, pending = false, rising = false;
  std::counting_semaphore<32> signal{0};
  std::atomic<bool> stop{false};
  std::thread worker;
  const int fault;
  void run(Frame &f) {
    if (f.id != expected) {
      pipeline.reset();
      recover = f.id + Warmup + 2;
    }
    expected = f.id + 1;
    if (!pipeline.healthy)
      return;
    if (f.id == fault)
      std::this_thread::sleep_for(std::chrono::milliseconds(65));
    auto a = Clock::now();
    pipeline.infer(f);
    stats.record(
        std::chrono::duration<double, std::micro>(Clock::now() - a).count());
    if (f.id >= Warmup && f.id >= recover && !output.push(f))
      ++stats.outLost;
  }
  bool fetch(int64_t id) {
    ++stats.requests;
    for (int z = 0; z <= 16; z++) {
      if (!pending && !output.pop(next))
        break;
      pending = true;
      if (next.id > id)
        break;
      pending = false;
      if (next.id == id)
        return true;
      ++stats.stale;
    }
    ++stats.miss;
    return false;
  }

public:
  Stats stats{};
  const bool threaded;
  const int lead, latency;
  explicit Engine(bool async = true, int stall = -1, int reserve = 224)
      : fault(stall), threaded(async), lead(F + reserve),
        latency(Align + ShortMask::D + lead) {
    if (reserve < Fade || reserve > 1920 || (!async && stall != -1))
      throw std::invalid_argument("settings");
    if (threaded)
      worker = std::thread([this] {
        Frame f;
        for (;;) {
          signal.acquire();
          if (stop.load())
            break;
          if (input.pop(f))
            run(f);
        }
      });
  }
  // Only used on the synchronous path. Both queues belong to this thread.
  void clearInline() noexcept {
    if (threaded)
      return;
    pipeline.reset();
    output.r.store(0);
    output.w.store(0);
    pos = expected = recover = 0;
    ready = available = pending = rising = false;
    std::fill_n(hist, 4096, 0.f);
    std::fill_n(pulses, 4096, false);
  }
  void finish() {
    if (worker.joinable()) {
      stop = true;
      signal.release();
      worker.join();
    }
  }
  ~Engine() { finish(); }
  // Fixed 384-sample event delivery offset. Call on one audio thread.
  void process(const float *x, const unsigned char *keys, float *y,
               int n) noexcept {
    for (int i = 0; i < n; i++, pos++) {
      int j = pos % F;
      int64_t t = pos - lead;
      float v = std::isfinite(x[i]) ? x[i] : 0;
      hist[pos % 4096] = v;
      if (keys && keys[i] && pos >= 384)
        pulses[(pos - 384) % 4096] = true;
      int q = (pos + 4096 - Align) % 4096;
      block.x[j] = v;
      block.dry[j] = hist[q];
      block.key[j] = pulses[q];
      pulses[q] = false;
      if (j == F - 1) {
        block.id = pos / F;
        if (!threaded)
          run(block);
        else if (input.push(block))
          signal.release();
        else
          ++stats.inLost;
      }
      if (t + Fade >= Align && (t + Fade) % F == 0) {
        available = fetch((t + Fade) / F);
        if (ready && !available)
          ++stats.down;
      }
      if (t >= Align && t % F == 0) {
        rising = !ready && available && t > Align;
        if (rising)
          ++stats.up;
        ready = available;
        if (ready)
          cur = next;
      }
      float dry = pos >= latency ? hist[(pos - latency) % 4096] : 0;
      float val = dry;
      if (ready) {
        int k = t % F;
        val = cur.x[k];
        float g = 1;
        if (rising && k < Fade)
          g = float(k) / (Fade - 1);
        if (!available && k >= F - Fade)
          g = float(F - 1 - k) / (Fade - 1);
        if (g < 1)
          val = dry + g * (val - dry);
        if (!std::isfinite(val)) {
          val = dry;
          ++stats.bad;
        }
      }
      y[i] = val;
    }
  }
};
} // namespace kl
