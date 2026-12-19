#include "Bridge.hpp"
#include "Separation.hpp"
#include "engine.hpp"
namespace {
class Direct final : public Core {
  kl::Engine fallback{false, -1, 48};
  separation::Neural net{};
  const learn::Model *profile = nullptr;
  const bool quality;
  int64_t t = 0;
  float baseline[144]{}, blend = 0;

public:
  explicit Direct(bool high) : quality(high) {}
  void useProfile(const learn::Model *m) override {
    if (m != profile) {
      net.set(m);
      profile = m;
    }
  }
  void clear() noexcept override {
    fallback.clearInline();
    net = {};
    profile = nullptr;
    t = 0;
    blend = 0;
    std::fill_n(baseline, 144, 0.f);
  }
  void process(const float *x, const unsigned char *e, float *y,
               int n) noexcept override {
    const int pad = delay() - fallback.latency;
    fallback.process(x, e, y, n);
    for (int i = 0; i < n; i++, t++) {
      float b = baseline[t % pad];
      baseline[t % pad] = y[i];
      float v = net.step(std::isfinite(x[i]) ? x[i] : 0.f, e && e[i], t,
                         delay(), quality);
      blend = std::clamp(blend + (profile ? 1.f : -1.f) / 512.f, 0.f, 1.f);
      y[i] = blend == 1 ? v : b + blend * (v - b);
    }
  }
  int delay() const noexcept override { return quality ? 1408 : 1280; }
};
} // namespace
std::unique_ptr<Core> makeFast() { return std::make_unique<Direct>(false); }
std::unique_ptr<Core> makeHigh() { return std::make_unique<Direct>(true); }
