#pragma once
#include <memory>
namespace learn{struct Model;}
struct Core {
  virtual void useProfile(const learn::Model*)=0;
  virtual ~Core() = default;
  virtual void clear() noexcept = 0;
  virtual void process(const float *, const unsigned char *, float *,
                       int) noexcept = 0;
  virtual int delay() const noexcept = 0;
};
std::unique_ptr<Core> makeFast();
std::unique_ptr<Core> makeHigh();
