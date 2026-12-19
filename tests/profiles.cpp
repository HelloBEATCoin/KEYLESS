// Stream one aggregate calibration spectrum to the offline trainer.
#include "../src/Learn.hpp"
#include <cstdio>
int main() {
  learn::Learner l;
  float x[240000];
  if (std::fread(x, 4, 240000, stdin) != 240000)
    return 1;
  l.command = learn::Learner::Start;
  l.beginBlock();
  for (int j = 0; j < 5; j++)
    for (float v : x)
      l.feed(v);
  if (!l.active())
    return 2;
  for (int i = 0; i < l.active()->count; i++)
    std::fwrite(l.active()->bands[i].shape[0].data(), 4, 129, stdout);
}
