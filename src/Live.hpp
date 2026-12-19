#pragma once
#include "Bridge.hpp"
#include "short.hpp"

// 48 kHz. The event timestamp alone must never open the suppression window.
// Pair the calibrated tick with a short, independently measured attack.
struct Coincidence {
  int pulse = 0, attack = 0, cooldown = 0;
  bool tick(bool event, bool transient) noexcept {
    if (cooldown > 0) { --cooldown; return false; }
    pulse = event ? 241 : std::max(0, pulse - 1);
    attack = transient ? 161 : std::max(0, attack - 1);
    if (!pulse || !attack) return false;
    pulse = attack = 0;
    cooldown = 959;
    return true;
  }
};

// A short-window spectral path. Four 64-sample hops overlap; the sum of
// squared sine windows is 2. Accumulate only the removed component, so
// samples outside an event are passed through bit-for-bit.
class Live final : public Core {
  static constexpr int N=256, H=64, R=2048;
  const int latency;
  kl::ShortMask fft;
  const learn::Model* model=nullptr;
  float dry[R]{}, subtract[R]{};
  learn::Spectrum history{}, older{}, prior{}, memory[8]{};
  int64_t t=0, onset=-100000;
  void frame(int64_t start) noexcept {
    const auto age=start+N/2-onset;
    auto* z=fft.z;
    for(int j=0;j<N;++j) z[j]=dry[(start+j+R)&(R-1)]*fft.win[j];
    fft.fft(z);
    learn::Spectrum excess{};
    float energy=0;
    for(int k=0;k<=N/2;++k){
      const float p=std::norm(z[k]);
      // Freeze the pre-impact spectrum to protect sustained partials.
      if(age < -192 || age >= 2112)
        history[k]+=(p-history[k])*(p>history[k]?.22f:.06f);
      excess[k]=std::sqrt(std::max(0.f,p-.45f*prior[k]));
      energy+=excess[k]*excess[k];
    }
    auto &slot=memory[(t/H)%8];
    older=slot;slot=history;
    if(age < -192 || age>=2112 || energy<1.e-10f) return;
    const learn::Spectrum *shape=nullptr;
    float confidence=.80f;
    if(model && model->count){
      float best=0;
      for(int i=0;i<model->count;++i){
        const auto& s=model->bands[i].shape[learn::phase(int(std::max<int64_t>(0,age)))];
        float dot=0;
        for(int k=0;k<=N/2;k++) dot+=s[k]*excess[k];
        if(dot>best){best=dot;shape=&s;}
      }
      confidence=std::clamp((best/std::sqrt(energy)-.17f)*3.8f,0.f,1.f);
      if(!shape || confidence==0) return;
    }
    float strength=confidence*std::clamp(float(2112-age)/960.f,0.f,1.f);
    // Balanced has enough preview to distinguish a hit from a sustained
    // consonant. Leave bins that remain strong 320 samples later alone.
    kl::Z future[N];
    if(latency==640){
      for(int j=0;j<N;++j) future[j]=dry[(start+j+320+R)&(R-1)]*fft.win[j];
      fft.fft(future);
    }
    for(int k=0;k<=N/2;k++){
      float p=std::norm(z[k])+1.e-12f;
      float novelty=std::clamp(1.f-.48f*prior[k]/p,0.f,1.f);
      if(latency==640) novelty*=std::clamp(1.2f-.46f*std::norm(future[k])/p,.12f,1.f);
      float match=shape?std::min(1.f,5.f*(*shape)[k]*std::sqrt(energy/p)):1.f;
      float protect=std::min(1.f,.58f*k);
      z[k]=std::conj(z[k])*(.94f*strength*novelty*match*protect);
      if(k&&k<N/2) z[N-k]=std::conj(z[k]);
    }
    fft.fft(z);
    for(int j=0;j<N;++j)
      subtract[(start+j+R)&(R-1)]+=z[j].real()*fft.win[j]/(2*N);
  }
public:
  explicit Live(int d):latency(d){}
  int delay()const noexcept override{return latency;}
  void useProfile(const learn::Model* p)override{model=p;}
  void clear()noexcept override{
    std::fill_n(dry,R,0.f);std::fill_n(subtract,R,0.f);
    history={};older={};for(auto &m:memory)m={};prior={};t=0;onset=-100000;model=nullptr;
  }
  void process(const float* x,const unsigned char* event,float* y,int n)noexcept override{
    for(int i=0;i<n;i++,t++){
      dry[t&(R-1)]=x[i];
      if(event[i]){onset=t-32;prior=older;}
      if((t+1)%H==0) frame(t+1-latency);
      int idx=(t+R-latency)&(R-1);
      y[i]=dry[idx]-subtract[idx];
      subtract[idx]=0;
    }
  }
};
