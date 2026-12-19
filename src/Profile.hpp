#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace learn {
constexpr int bins = 129, phases = 4;
using Spectrum = std::array<float, bins>;
inline int phase(int samples) {
  return samples < 384 ? 0 : samples < 1152 ? 1 : samples < 2304 ? 2 : 3;
}
struct Template {
  std::array<Spectrum, phases> shape{};
  std::array<float, phases> strength{};
  float level{};
  bool operator==(const Template &) const = default;
};
struct Model {
  std::array<Template, 3> bands{};
  int count{};
  bool operator==(const Model &) const = default;
  // Compare the estimated noise and dry magnitudes. Level is a soft prior:
  // gain and mic distance can change between training and inference.
  void weights(const Spectrum &residual, const Spectrum &observed, int age,
               Spectrum &gate, Spectrum &noise, float &peak) const noexcept {
    if (age < -128 || age >= 4608 || !count)
      return;
    const int j = phase(age);
    float energy = 0, power = 0;
    for (int k = 0; k < bins; k++) {
      energy += residual[k] * residual[k];
      power += observed[k] * observed[k];
    }
    if (power < 1e-9f)
      return;
    float best = -1, sim = 0, drySim = 0, scale = 0;
    int index = 0;
    for (int i = 0; i < count; i++) {
      auto &b = bands[i];
      float r = 0, d = 0;
      for (int k = 0; k < bins; k++) {
        r += residual[k] * b.shape[j][k];
        d += observed[k] * b.shape[j][k];
      }
      float a = r / std::sqrt(energy + 1e-12f), v = d / std::sqrt(power);
      float estimate = std::max(r, .7f * d);
      float level = std::max(peak, estimate);
      float score =
          .55f * a + .45f * v +
          .16f * std::min(level, b.level) / (std::max(level, b.level) + 1e-9f);
      if (score > best) {
        best = score;
        sim = a;
        drySim = v;
        index = i;
        scale = estimate;
      }
    }
    float confidence =
        std::clamp((std::max(sim, drySim) - .32f) / .22f, 0.f, 1.f);
    if (confidence <= 0)
      return;
    if (j == 0)
      peak = std::max(peak, scale);
    auto &b = bands[index];
    // A strong speech projection alone is not evidence of a tap.
    const float ratioAI = std::sqrt(energy / power);
    const float match = std::clamp((drySim - .52f) / .22f, 0.f, 1.f) *
                        std::clamp((sim - .38f) / .22f, 0.f, 1.f);
    const float support = std::clamp((ratioAI - .035f) / .18f, 0.f, 1.f);
    const float direct = std::clamp((drySim - .86f) / .11f, 0.f, 1.f);
    confidence *= .55f + .45f * support;
    const float envelope = std::min(1.f, 8.f * b.strength[j]);
    for (int k = 0; k < bins; k++) {
      float ref = b.shape[j][k];
      if (ref < .001f)
        continue;
      float predicted = ref * scale;
      float ratio = observed[k] / (predicted + 1e-10f);
      // Leave narrow peaks far above the keyboard estimate untouched.
      gate[k] =
          confidence * envelope * std::clamp((14.f - ratio) / 9.f, 0.f, 1.f);
      noise[k] = gate[k] * std::max(std::min(predicted, 1.5f * residual[k]) *
                                        match * support,
                                    predicted * direct * .8f);
    }
  }
};
} // namespace learn
