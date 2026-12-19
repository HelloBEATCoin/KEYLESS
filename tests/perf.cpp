#include "../src/Bridge.hpp"
#include "../src/Learn.hpp"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <vector>
int main() {
  learn::Learner l;
  l.command = learn::Learner::Start;
  l.beginBlock();
  auto tap = [](int i) {
    int n = i % 6000;
    return float((.2 * sin(.25 * n) + .12 * sin(.8 * n) + .1 * sin(.1 * n)) *
                 exp(-n / 850.));
  };
  for (int i = 0; i < l.duration; i++)
    l.feed(tap(i));
  if (!l.active())
    throw std::runtime_error("training");
  for (int q : {0, 1}) {
    auto p = q ? makeHigh() : makeFast();
    p->useProfile(l.active());
    constexpr int size = 128;
    float x[size], y[size];
    unsigned char e[size];
    std::vector<double> times;
    for (int i = 0; i < 48000 * 12; i += size) {
      for (int j = 0; j < size; j++) {
        x[j] = tap(i + j) + .04f * std::sin(.025f * (i + j));
        e[j] = (i + j) % 6000 == 384;
      }
      auto start = std::chrono::steady_clock::now();
      p->process(x, e, y, size);
      double ms = std::chrono::duration<double, std::milli>(
                      std::chrono::steady_clock::now() - start)
                      .count();
      for (float v : y)
        if (!std::isfinite(v))
          throw std::runtime_error("invalid audio");
      times.push_back(ms);
    }
    double total = 0;
    int over = 0;
    for (double t : times) {
      total += t;
      over += t > size / 48.;
    }
    std::sort(times.begin(), times.end());
    printf("%s 12 s synthetic mono 128 frames, active profile, elapsed %.1f "
           "ms, p99 %.3f ms, wall time above block budget %d/%zu\n",
           q ? "Quality" : "Low", total, times[times.size() * 99 / 100], over,
           times.size());
  }
}
