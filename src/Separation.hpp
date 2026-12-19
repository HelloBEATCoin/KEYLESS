#pragma once
#include "Profile.hpp"
#include <complex>
#include <cstdint>
#ifndef KL_EXTRACT
#include "GRUWeights.hpp"
#endif
namespace separation {
using C = std::complex<float>;
constexpr int N = 1024, H = 256, B = 513;
using Row = std::array<float, B>;
struct Transform {
  C tw[N / 2];
  int rev[N]{};
  float window[N];
  Transform() {
    constexpr double pi = 3.141592653589793;
    for (int i = 0; i < N; i++) {
      window[i] = float(std::sin(pi * (i + .5) / N) / std::sqrt(2.));
      for (int k = 0; k < 10; k++)
        rev[i] |= ((i >> k) & 1) << (9 - k);
      if (i < N / 2)
        tw[i] = std::polar(1.f, float(-2 * pi * i / N));
    }
  }
  void fft(C *v) const {
    for (int i = 0; i < N; i++)
      if (i < rev[i])
        std::swap(v[i], v[rev[i]]);
    for (int h = 1; h < N; h *= 2)
      for (int i = 0; i < N; i += 2 * h)
        for (int k = 0; k < h; k++) {
          C t = v[i + h + k] * tw[k * N / (2 * h)], u = v[i + k];
          v[i + k] = u + t;
          v[i + h + k] = u - t;
        }
  }
};
using Bands = std::array<float, 96>;
using Input = std::array<float, 288>;
inline float sigmoid(float x) { return 1.f / (1.f + std::exp(-x)); }
template <int rows, int cols>
inline void dense(float *out, const float *x, const float *w,
                  const float *bias) {
  // Transposed weights keep output lanes contiguous for SIMD.
  std::copy_n(bias, rows, out);
  for (int j = 0; j < cols; j++) {
    const float v = x[j];
    for (int r = 0; r < rows; r++)
      out[r] += v * w[j * rows + r];
  }
}
struct GRU {
  Bands state{};
  Bands infer(const Input &features) {
    float h[192], u[288], v[288];
    dense<96, 288>(h, features.data(), enc_weight, enc_bias);
    for (int i = 0; i < 96; i++)
      h[i] = std::max(h[i], 0.f);
    dense<288, 96>(u, h, gru_weight_ih_l0, gru_bias_ih_l0);
    dense<288, 96>(v, state.data(), gru_weight_hh_l0, gru_bias_hh_l0);
    // PyTorch gate order r,z,n. Reset multiplies the recurrent affine term.
    for (int i = 0; i < 96; i++) {
      float r = sigmoid(u[i] + v[i]), z = sigmoid(u[i + 96] + v[i + 96]);
      float n = std::tanh(u[i + 192] + r * v[i + 192]);
      h[i + 96] = state[i] = n + z * (state[i] - n);
    }
    Bands logits, gains;
    dense<96, 192>(logits.data(), h, out_weight, out_bias);
    for (int i = 0; i < 96; i++) {
      float avg = 0;
      for (int j = std::max(0, i - 2); j <= std::min(95, i + 2); j++)
        avg += features[j] * .2f;
      float x[] = {features[i], features[i + 96], features[i + 192],
                   features[i] - avg, logits[i]},
            local[8];
      dense<8, 5>(local, x, local_weight, local_bias);
      float s = final_bias[0];
      for (int j = 0; j < 8; j++)
        s += std::max(0.f, local[j]) * final_weight[j];
      gains[i] = sigmoid(s);
    }
    return gains;
  }
};
constexpr int band(int k) {
  return k < 64    ? k
         : k < 128 ? 64 + (k - 64) / 4
                   : std::min(95, 80 + (k - 128) / 24);
}
struct Neural {
  static constexpr int R = 2048;
  Transform tr;
  GRU gru;
  C spectra[2][N]{};
  float dry[R]{}, delta[R]{};
  Bands prev{}, templates[3]{};
  int count = 0;
  int64_t onset = -100000;
  void set(const learn::Model *model) {
    gru = {};
    prev = {};
    onset = -100000;
    count = model ? model->count : 0;
    for (int t = 0; t < count; t++) {
      auto &p = model->bands[t].shape[0];
      Bands &b = templates[t];
      b.fill(0);
      float sum = 0;
      for (int k = 0; k < B; k++) {
        int i = k / 4;
        float v = p[i] + (p[std::min(128, i + 1)] - p[i]) * (k % 4) * .25f;
        b[band(k)] += v * v;
        sum += v * v;
      }
      for (float &v : b)
        v = std::sqrt(v / (sum + 1e-12f));
    }
    if (!count)
      for (auto &b : templates)
        b.fill(0);
  }
  void frame(int64_t t, bool quality) {
    int index = (t / H) & 1;
    C *z = spectra[index];
    C *old = spectra[1 - index];
    for (int j = 0; j < N; j++)
      z[j] = tr.window[j] * dry[(t - N + 1 + j + R) & (R - 1)];
    tr.fft(z);
    Bands current{};
    for (int k = 0; k < B; k++)
      current[band(k)] += std::norm(z[k]);
    float norm = 0;
    for (int i = 0; i < 96; i++) {
      current[i] = std::sqrt(current[i]);
      norm += prev[i] * prev[i];
    }
    norm = std::sqrt(norm) + 1e-6f;
    int selected = 0;
    float similarity = 0;
    for (int j = 0; j < count; j++) {
      float dot = 0;
      for (int i = 0; i < 96; i++)
        dot += prev[i] * templates[j][i];
      if (dot > similarity) {
        selected = j;
        similarity = dot;
      }
    }
    Input in;
    for (int i = 0; i < 96; i++) {
      float ref = templates[selected][i] * similarity;
      in[i] = std::log1p(50 * prev[i] / norm);
      in[i + 96] = (prev[i] - ref) / (prev[i] + ref + 1e-6f);
      in[i + 192] = (current[i] - prev[i]) / (current[i] + prev[i] + 1e-6f);
    }
    // Advance memory even between events, without applying any gain there.
    auto gains = gru.infer(in);
    const int64_t start = t + 1 - H - N;
    const auto age = start + N / 2 - onset;
    float gate = std::clamp((similarity / norm - .17f) / .2f, 0.f, 1.f) *
                 std::clamp(float(6720 - age) / 1440.f, 0.f, 1.f);
    if (gate > 0) {
      for (int k = 0; k < B; k++) {
        float g = gains[band(k)];
        // Restore bins with high estimated speech gain. Quality adds
        // stronger rejection only below the speech-preservation knee.
        const float preserve = std::clamp((g - .72f) / .22f, 0.f, 1.f);
        const float shaped = quality ? g * std::sqrt(g) : g;
        g = shaped + (1.f - shaped) * preserve * preserve;
        old[k] = std::conj(old[k]) * ((g - 1) * gate);
        if (k && k < B - 1)
          old[N - k] = std::conj(old[k]);
      }
      tr.fft(old);
      for (int j = 0; j < N; j++)
        delta[(start + j + R) & (R - 1)] += old[j].real() * (tr.window[j] / N);
    }
    prev = current;
  }
  float step(float v, bool hit, int64_t t, int delay, bool quality) {
    int o = (t + R - delay) & (R - 1);
    float y = dry[o] + delta[o];
    delta[o] = 0;
    dry[t & (R - 1)] = v;
    if (count) {
      if (hit)
        onset = t - 384;
      // Quality waits another 128 samples for event delivery.
      int64_t end = t - (delay - N - H);
      if (end >= 0 && (end + 1) % H == 0)
        frame(end, quality);
    }
    return y;
  }
};
} // namespace separation
