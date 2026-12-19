#pragma once
#include "short.hpp"
#include <atomic>
namespace learn {
class Learner {
  static constexpr int N = 256, H = 128;
  kl::ShortMask fft;
  std::array<float, N> ring{};
  Model model{};
  struct Pool {
    Template sum{};
    int frames[phases]{}, n = 0;
    void merge(const Pool &other) {
      n += other.n;
      sum.level += other.sum.level;
      for (int j = 0; j < phases; j++) {
        frames[j] += other.frames[j];
        sum.strength[j] += other.sum.strength[j];
        for (int k = 0; k < bins; k++)
          sum.shape[j][k] += other.sum.shape[j][k];
      }
    }
  };
  // 3 dB bins. Only short-lived aggregate spectra, never a list of hits.
  std::array<Pool, 32> histogram{};
  Pool onset{};
  int bucket = 0;
  float background = 0, base = 0;
  int elapsed = 0, age = 99999, hits = 0, clipped = 0;
  void wipe() {
    histogram = {};
    onset = {};
    bucket = 0;
    ring.fill(0);
    std::fill_n(fft.z, N, kl::Z{});
    background = base = 0;
    elapsed = hits = clipped = 0;
    age = 99999;
  }
  void analyse() {
    float energy = 0;
    for (int i = 0; i < N; i++) {
      float v = ring[(elapsed + i) & 255] * fft.win[i];
      fft.z[i] = {v, 0};
      energy += v * v;
    }
    age += H;
    if (age >= 1920 && energy > std::max(.000015f, background * 3.5f)) {
      age = 0;
      base = energy;
      onset = {};
    }
    background += (energy < background ? .21f : .035f) * (energy - background);
    if (age >= 4608)
      return;
    fft.fft(fft.z);
    int j = phase(age);
    float norm = 0;
    for (int k = 0; k < bins; k++)
      norm += std::norm(fft.z[k]);
    if (j == 0)
      onset.sum.level = std::max(onset.sum.level, std::sqrt(norm));
    auto &a = j == 0 ? onset : histogram[bucket];
    if (norm > 1e-9f) {
      float scale = 1.f / std::sqrt(norm);
      for (int k = 0; k < bins; k++)
        a.sum.shape[j][k] += std::abs(fft.z[k]) * scale;
      a.sum.strength[j] += std::min(2.f, std::sqrt(energy / base));
      ++a.frames[j];
    }
    if (age == 256) {
      bucket = std::clamp(
          int(22 + 6.66667f * std::log10(onset.sum.level + 1e-9f)), 0, 31);
      onset.n = 1;
      histogram[bucket].merge(onset);
      ++hits;
    }
  }
  void finish() {
    Model next{};
    Pool group{};
    // Minimum within-group variance in log level, with a minimum support
    // of five attacks per group. Prefix sums keep the scan bounded.
    int n[33]{}, sum[33]{}, square[33]{};
    for (int i = 0; i < 32; i++) {
      int h = histogram[i].n;
      n[i + 1] = n[i] + h;
      sum[i + 1] = sum[i] + h * i;
      square[i + 1] = square[i] + h * i * i;
    }
    auto cost = [&](int i, int j) {
      int size = n[j] - n[i];
      if (size < 5)
        return 1e10f;
      float d = sum[j] - sum[i];
      return square[j] - square[i] - d * d / size;
    };
    float best = cost(0, 32);
    int low = 32, high = 32;
    for (int i = 1; i < 32; i++) {
      for (int j = i + 1; j <= 32; j++) {
        float value = cost(0, i) + cost(i, j) + (j == 32 ? 0 : cost(j, 32));
        if (value < best) {
          low = i;
          high = j;
          best = value;
        }
      }
    }
    for (int i = 1; i <= 32; i++) {
      if (histogram[i - 1].n)
        group.merge(histogram[i - 1]);
      if (i != low && i != high && i != 32)
        continue;
      if (group.n < 5)
        continue;
      bool valid = true;
      for (int j = 0; j < phases; j++) {
        float norm = 0;
        auto &row = group.sum.shape[j];
        for (float v : row)
          norm += v * v;
        if (norm <= 0 || group.frames[j] < 4) {
          valid = false;
          break;
        }
        for (float &v : row)
          v /= std::sqrt(norm);
        group.sum.strength[j] /= group.frames[j];
      }
      if (valid) {
        group.sum.level /= group.n;
        float start = std::max(group.sum.strength[0], 1e-5f);
        for (float &v : group.sum.strength)
          v = std::min(v / start, 1.f);
        next.bands[next.count++] = group.sum;
      }
      group = {};
    }
    bool ok = hits >= 15 && clipped < duration / 100 && next.count > 0;
    if (ok) {
      model = next;
      levels = next.count;
      has = true;
      enabled = true;
    }
    wipe();
    status = ok ? Ready : Retry;
  }

public:
  static constexpr int duration = 25 * 48000;
  enum Command { None, Start, Cancel, Forget, Toggle };
  enum Status { Idle, Learning, Ready, Retry };
  std::atomic<int> levels{0}, command{None}, status{Idle}, progress{0};
  std::atomic<bool> has{false}, enabled{false};
  bool running() const { return status == Learning; }
  const Model *active() const { return has && enabled ? &model : nullptr; }
  void interrupt() {
    if (running()) {
      wipe();
      progress = 0;
      status = has ? Ready : Idle;
    }
  }
  void beginBlock() {
    switch (command.exchange(None)) {
    case Start:
      wipe();
      progress = 0;
      status = Learning;
      break;
    case Cancel:
      interrupt();
      break;
    case Forget:
      wipe();
      model = {};
      levels = 0;
      has = false;
      enabled = false;
      progress = 0;
      status = Idle;
      break;
    case Toggle:
      if (has && !running())
        enabled = !enabled;
      break;
    default:
      break;
    }
  }
  void feed(float x) noexcept {
    ring[elapsed & 255] = x;
    clipped += std::abs(x) >= .999f;
    if (++elapsed % H == 0) {
      analyse();
      progress = elapsed;
    }
    if (elapsed == duration) {
      progress = duration;
      finish();
    }
  }
};
} // namespace learn
