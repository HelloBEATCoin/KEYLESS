#pragma once
#include "Profile.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
namespace kl {
using Z = std::complex<float>;
struct ShortMask {
  static constexpr int N = 256, H = 128, D = 256, R = 4096;
  const learn::Model *profile = nullptr;
  int64_t now = 0, end = -10000;
  float x[R]{}, a[R]{}, out[R]{}, win[N]{};
  Z z[N]{}, tw[H]{}, diff[N]{};
  int rev[N]{};
  ShortMask() {
    constexpr double pi = 3.141592653589793;
    for (int j = 0; j < N; j++) {
      win[j] = float(std::sin(pi * (j + .5) / N));
      for (int k = 0; k < 8; k++)
        rev[j] |= ((j >> k) & 1) << (7 - k);
      if (j < H)
        tw[j] = Z(std::cos(-2 * pi * j / N), std::sin(-2 * pi * j / N));
    }
  }
  void fft(Z *b) {
    for (int j = 0; j < N; j++)
      if (j < rev[j])
        std::swap(b[j], b[rev[j]]);
    for (int h = 1; h < N; h *= 2)
      for (int j = 0; j < N; j += 2 * h)
        for (int k = 0; k < h; k++) {
          Z t = b[j + h + k] * tw[k * (H / h)], u = b[j + k];
          b[j + k] = u + t;
          b[j + h + k] = u - t;
        }
  }
  // target on the source clock. Late events can only affect unrendered frames.
  float peak = 0, f0 = 0, voicing = 0;
  int64_t nextPitch = 0;
  // Normalised autocorrelation on aligned RNNoise output over 16 ms.
  void pitch() {
    float best = 0;
    int period = 0;
    for (int lag = 120; lag <= 640; lag += 4) {
      float xy = 0, xx = 0, yy = 0;
      for (int i = 0; i < 768; i += 4) {
        float u = a[(now - i + R) & (R - 1)],
              v = a[(now - i - lag + R) & (R - 1)];
        xy += u * v;
        xx += u * u;
        yy += v * v;
      }
      float score = 2 * xy / (xx + yy + 1e-7f);
      if (score > best + .012f) {
        best = score;
        period = lag;
      }
    }
    voicing = std::clamp((best - .48f) / .37f, 0.f, 1.f);
    f0 = period ? 48000.f / period : 0.f;
  }
  float protection(int k, float wetPower, float errorPower) const {
    if (!k || !voicing || k > 32 || f0 <= 0)
      return 0;
    float freq = k * 187.5f;
    float distance = std::abs(freq - std::max(1.f, std::round(freq / f0)) * f0);
    float tune = std::clamp(1.f - distance / (94.f + freq * .016f), 0.f, 1.f);
    return voicing * tune *
           std::min(1.f, 2 * wetPower / (wetPower + errorPower + 1e-12f));
  }
  void event(int64_t target) {
    if (target >= 0 && target <= now && now - target <= 2880)
      if (target + 4800 > end) {
        end = target + 4800;
        peak = 0;
      }
  }
  void frame(int64_t start) {
    auto center = start + H;
    float amount = std::clamp(float(end + 1920 - center) / 1920.f, 0.f, 1.f);
    if (amount == 0)
      return;
    for (int j = 0; j < N; j++) {
      int q = (start + j + R) & (R - 1);
      z[j] = Z(x[q], a[q]) * win[j];
    }
    fft(z); // pack dry and aligned AI into one complex transform
    learn::Spectrum gate{}, extra{};
    if (profile) {
      learn::Spectrum residual{}, observed{};
      for (int k = 0; k <= H; k++) {
        const Z u = z[k], v = std::conj(z[(N - k) % N]);
        observed[k] = std::abs((u + v) * .5f);
        residual[k] = std::abs((u + v) * .5f - (u - v) * Z(0, -.5f));
      }
      profile->weights(residual, observed, int(center - (end - 4800)), gate,
                       extra, peak);
      if (now >= nextPitch) {
        pitch();
        nextPitch = now + 512;
      }
    }
    for (int k = 0; k <= H; k++) {
      Z u = z[k], v = std::conj(z[(N - k) % N]);
      Z dry = (u + v) * .5f, wet = (u - v) * Z(0, -.5f);
      float p = std::norm(wet), r = std::norm(dry - wet);
      // Apply full residual subtraction in noise-dominated bins.
      // Protect near-identical bins using a bounded soft mask.
      float mask = std::min(1.f, 6.f * r / (p + r + 1e-15f));
      if (!profile) {
        diff[k] = std::conj(wet - dry) * (amount * mask);
      } else {
        const float protect = protection(k, p, r);
        const float fraction = r / (p + r + 1e-12f);
        Z base = dry + (wet - dry) * (mask * gate[k] * (1 - .55f * protect));
        // Direct magnitude subtraction, preserving phase. Weight by residual
        // evidence but allow subtraction even when the AI passes a click.
        float subtract = extra[k] *
                         (.30f + 1.85f * std::min(1.f, 5.f * fraction)) *
                         (1 - protect);
        float gain =
            std::max(.065f, 1.f - subtract / (std::abs(base) + 1.e-9f));
        diff[k] = std::conj(base * gain - dry) * amount;
      }
      if (k > 0 && k < H)
        diff[N - k] = std::conj(diff[k]);
    }
    fft(diff);
    for (int j = 0; j < N; j++)
      if (start + j >= 0)
        out[(start + j) & (R - 1)] += diff[j].real() * (win[j] / N);
  }
  float step(float dry, float wet) {
    int q = now & (R - 1);
    x[q] = std::isfinite(dry) ? dry : 0;
    a[q] = std::isfinite(wet) ? wet : x[q];
    if (now >= D - H - 1 && (now + 1 + R - D) % H == 0)
      frame(now + 1 - D);
    int o = (now + R - D) & (R - 1);
    float y = now < D ? 0 : x[o] + out[o];
    out[o] = 0;
    ++now;
    return y;
  }
};
} // namespace kl
