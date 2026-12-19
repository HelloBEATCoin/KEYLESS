#include "../src/Learn.hpp"
#include "../src/Separation.hpp"
#include <cstdio>
#include <stdexcept>
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
using namespace separation;
static float signal(int i, int key) {
  int t = i % 6000;
  return .25f * std::sin(6.2831853f * key * t / 256) * std::exp(-t / 900.f);
}
static learn::Model train(int key) {
  learn::Learner l;
  l.command = learn::Learner::Start;
  l.beginBlock();
  for (int i = 0; i < l.duration; i++)
    l.feed(signal(i, key));
  CHECK(l.active());
  return *l.active();
}
static double change(const learn::Model *m, bool trigger) {
  Neural net;
  net.set(m);
  double total = 0, err = 0;
  for (int i = 0; i < 48000; i++) {
    float v = signal(i, 12);
    float z = net.step(v, trigger && i % 6000 == 384, i, 1408, true);
    CHECK(std::isfinite(z));
    if (i >= 1408) {
      float ref = signal(i - 1408, 12);
      total += ref * ref;
      err += (z - ref) * (z - ref);
    }
  }
  net.set(nullptr);
  for (float x : net.gru.state)
    CHECK(x == 0);
  for (auto &t : net.templates)
    for (float x : t)
      CHECK(x == 0);
  return err / total;
}
int main() {
  GRU a;
  auto *fp = fopen("tests/reference.txt", "r");
  CHECK(fp);
  float maxError = 0, memory = 0;
  for (int i = 0; i < 4; i++) {
    Input u;
    for (int j = 0; j < 288; j++)
      u[j] = std::sin((i * 288 + j) * .032f);
    auto g = a.infer(u);
    auto fresh = GRU{}.infer(u);
    for (int j = 0; j < 96; j++) {
      float expected = 0;
      CHECK(fscanf(fp, "%f", &expected) == 1);
      CHECK(std::isfinite(g[j]));
      maxError = std::max(maxError, std::abs(expected - g[j]));
      memory = std::max(memory, std::abs(fresh[j] - g[j]));
    }
  }
  fclose(fp);
  printf("384 gains vs PyTorch max absolute error %.9g, state effect %.6f\n",
         maxError, memory);
  CHECK(maxError < .0001f && memory > .001f);
  auto trained = train(12), other = train(51);
  double same = change(&trained, true), wrong = change(&other, true),
         idle = change(&trained, false);
  printf("synthetic change power matched %.8f swapped %.8f no event %.8f\n",
         same, wrong, idle);
  CHECK(same > wrong && wrong < .0001 && idle == 0);
}
