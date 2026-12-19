#include "../src/Learn.hpp"
#include <cstdio>
#include <stdexcept>
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
using namespace learn;
static float tap(int n, int key) {
  int t = n % 6000;
  return .28f * std::sin(float(6.2831853 * key * t / 256.)) *
         std::exp(-t / 940.f);
}
static void train(Learner &l, int key) {
  l.command = Learner::Start;
  l.beginBlock();
  for (int i = 0; i < Learner::duration; i++) {
    l.feed(key < 0 ? 1.f : tap(i, key));
    if (i < Learner::duration - 1)
      CHECK(l.running());
  }
  CHECK(!l.running());
}
static double removed(const Model *model, int key, bool events) {
  kl::ShortMask mask;
  mask.profile = model;
  double p = 0, d = 0;
  for (int i = 0; i < 48000; i++) {
    if (events && i % 6000 == 0)
      mask.event(mask.now);
    float y = mask.step(tap(i, key), 0.f);
    if (i < 256)
      continue;
    float x = tap(i - 256, key);
    p += x * x;
    d += (x - y) * (x - y);
  }
  return d / p;
}
int main() {
  Learner a, b;
  train(a, 0);
  CHECK(!a.has && a.status == Learner::Retry);
  train(a, 12);
  train(b, 51);
  CHECK(a.active() && b.active());
  for (int key : {12, 51}) {
    double x = removed(key == 12 ? a.active() : b.active(), key, true);
    double y = removed(key == 12 ? b.active() : a.active(), key, true);
    double z = removed(a.active(), key, false);
    std::printf("synthetic band %d relative change power matched %.8f swapped "
                "%.8f idle %.8f\n",
                key, x, y, z);
    CHECK(x > .2 && y < .0001 && z == 0);
  }
  // Test that a loud unrelated band at the same moment is not masked.
  float peak = 0;
  Spectrum both{}, weights{}, extra{};
  both[12] = 1;
  both[51] = .8f;
  a.active()->weights(both, both, 150, weights, extra, peak);
  CHECK(weights[12] > .5f && weights[51] == 0 && extra[51] == 0);
  weights.fill(0);
  extra.fill(0);
  a.active()->weights(both, both, 5000, weights, extra, peak);
  CHECK(weights[12] == 0 && extra[12] == 0);
  std::puts("PASS simultaneous nonmatching frequency, post-event exclusion");
  Learner dynamic;
  dynamic.command = Learner::Start;
  dynamic.beginBlock();
  for (int i = 0; i < Learner::duration; i++) {
    int band = (i / 6000) % 3;
    dynamic.feed(tap(i, 12 + band * 10) * (.0625f * (1 << (2 * band))));
  }
  CHECK(dynamic.active() && dynamic.levels == 3);
  float prev = 0;
  for (int i = 0; i < 3; i++) {
    auto &b = dynamic.active()->bands[i];
    CHECK(b.level > prev);
    prev = b.level;
    auto &row = b.shape[0];
    printf("band %d %.3f peak %ld\n", i, b.level,
           long(std::max_element(row.begin(), row.end()) - row.begin()));
    CHECK(std::max_element(row.begin(), row.end()) - row.begin() ==
          12 + i * 10);
    CHECK(removed(dynamic.active(), 12 + i * 10, true) > .2);
  }
  CHECK(removed(dynamic.active(), 51, true) < .0001);
  std::puts("PASS three ordered levels and three distinct spectral signatures");
  kl::ShortMask h;
  for (int i = 0; i < 4096; i++) {
    float v = .3f * std::sin(6.2831853f * i / 240);
    h.step(v, v);
  }
  h.pitch();
  CHECK(std::abs(h.f0 - 200) < 5 && h.protection(1, 1, 0) > .8f);
  CHECK(h.protection(1, 0, 1) == 0 && h.protection(62, 1, 0) == 0);
  std::printf("PASS F0 %.2f Hz, voiced protection %.3f\n", h.f0,
              h.protection(1, 1, 0));
  // No AI difference. This isolates the new direct subtraction path.
  kl::ShortMask direct;
  direct.profile = a.active();
  double input = 0, output = 0;
  for (int i = 0; i < 48000; i++) {
    if (i % 6000 == 0)
      direct.event(i);
    float v = tap(i, 12), y = direct.step(v, v);
    if (i >= 256) {
      input += std::pow(tap(i - 256, 12), 2);
      output += y * y;
    }
  }
  CHECK(output < input * .95);
  std::printf("PASS direct subtraction %.3f dB with wet equal to dry\n",
              10 * std::log10(input / output));
  // Same harmonic stack with pitch estimation disabled in the control.
  // Keep the input, wet path, event timing and template identical.
  Learner harmonic;
  train(harmonic, 4);
  kl::ShortMask protectedPath, control;
  protectedPath.profile = control.profile = harmonic.active();
  control.nextPitch = 1000000;
  auto voiced = [](int i) {
    return float(.12 * std::sin(i * 6.283185307 / 256) +
                 .18 * std::sin(i * 6.283185307 / 64));
  };
  double errOn = 0, errOff = 0;
  for (int i = 0; i < 48000; i++) {
    if (i % 6000 == 3000) {
      protectedPath.event(i);
      control.event(i);
    }
    float v = voiced(i);
    float u = protectedPath.step(v, v), w = control.step(v, v);
    if (i >= 256) {
      errOn += std::pow(u - voiced(i - 256), 2);
      errOff += std::pow(w - voiced(i - 256), 2);
    }
  }
  CHECK(errOff > 0 && errOn < errOff);
  std::printf(
      "PASS harmonic stack error power reduction with protection %.3f dB\n",
      10 * std::log10(errOff / errOn));
  auto first = *a.active();
  train(a, -1);
  CHECK(a.status == Learner::Retry && *a.active() == first);
  a.command = Learner::Start;
  a.beginBlock();
  for (int j = 0; j < 24000; j++)
    a.feed(tap(j, 30));
  a.command = Learner::Cancel;
  a.beginBlock();
  CHECK(!a.running() && *a.active() == first);
  a.command = Learner::Toggle;
  a.beginBlock();
  CHECK(!a.active() && a.has);
  a.command = Learner::Toggle;
  a.beginBlock();
  CHECK(a.active());
  a.command = Learner::Forget;
  a.beginBlock();
  CHECK(!a.active() && !a.has);
  std::puts("PASS duration, silence, clipping, cancellation, toggle, forget, "
            "isolation, swapped profiles, no event");
}
