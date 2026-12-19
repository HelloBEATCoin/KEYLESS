#include "Processor.hpp"
using namespace juce;
static Keyless::Params::ParameterLayout layout() {
  Keyless::Params::ParameterLayout p;
  p.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"mode", 1}, "Mode", StringArray{"Low latency", "Quality"},
      0));
  p.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"amount", 1}, "Reduction",
      NormalisableRange<float>(0, 100, 1), 100));
  p.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"source", 1}, "Trigger",
      StringArray{"Auto", "Manual", "Always"}, 0));
  p.add(std::make_unique<AudioParameterFloat>(
      ParameterID{"threshold", 1}, "Threshold",
      NormalisableRange<float>(-60, -12, 1), -36));
  p.add(std::make_unique<AudioParameterBool>(ParameterID{"delta", 1},
                                             "Listen removed", false));
  p.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass",
                                             false));
  p.add(std::make_unique<AudioParameterChoice>(
      ParameterID{"speed", 1}, "Latency path", StringArray{"Original", "Ultra Low", "Balanced"}, 0));
  return p;
}
Keyless::Keyless()
    : AudioProcessor(
          BusesProperties()
              .withInput("Input", AudioChannelSet::stereo(), true)
              .withOutput("Output", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "KEYLESS", layout()) {
  for (auto &ch : paths) {
    ch[0] = makeFast();
    ch[1] = makeHigh();
    ch[2] = std::make_unique<Live>(320);
    ch[3] = std::make_unique<Live>(640);
  }
  speed = state.getRawParameterValue("speed");
  mode = state.getRawParameterValue("mode");
  amount = state.getRawParameterValue("amount");
  source = state.getRawParameterValue("source");
  threshold = state.getRawParameterValue("threshold");
  delta = state.getRawParameterValue("delta");
  bypass = state.getRawParameterValue("bypass");
  reported = paths[0][0]->delay();
  publishLatency();
}
bool Keyless::isBusesLayoutSupported(const BusesLayout &b) const {
  auto in = b.getMainInputChannelSet();
  return in == b.getMainOutputChannelSet() &&
         (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
}
void Keyless::publishLatency() {
  const int d = reported.load();
  if (getLatencySamples() != d)
    setLatencySamples(d);
}
void Keyless::prepareToPlay(double rate, int) {
  supported = std::abs(rate - 48000.) < .1;
  reset();
}
int Keyless::selected() const {
  int v=int(speed->load());
  return v==2 ? 3 : v==1 ? 2 : int(mode->load()>.5f);
}
void Keyless::reset() {
  learner.interrupt();
  for (auto &ch : paths)
    for (auto &p : ch)
      p->clear();
  for (auto &d : dry)
    std::fill_n(d, 4096, 0.f);
  last = average = 0;
  sync.reset();keys.inbox.take();previouslyLinked=false;
  autoDelay = -1;
  hold = clockIndex = 0;
  transition = -1;
  fire = false;
  active = selected();
  current = active;
  mix = .01f * amount->load();
  listen = delta->load();
  direct = !supported || bypass->load()>.5f || amount->load()<=0.f;
  reported = direct ? 0 : paths[0][active]->delay();
  publishLatency();
  for (auto &m : meters)
    m = 0;
}
void Keyless::processBlock(AudioBuffer<float> &b, MidiBuffer &) {
  process(b, bypass->load() > .5f);
}
void Keyless::processBlockBypassed(AudioBuffer<float> &b, MidiBuffer &) {
  process(b, true);
}
void Keyless::process(AudioBuffer<float> &b, bool bypassed) {
  const auto ns=timing::now();
  const auto status=keys.status.load();
  const bool linked=(status==timing::Monitor::Ready || status==timing::Monitor::Starting) && !isNonRealtime();
  processAt(b,bypassed,linked,ns,keys.inbox.take());
}
void Keyless::processAt(AudioBuffer<float>& b,bool bypassed,bool linked,int64_t ns,int64_t stamp){
  ScopedNoDenormals guard;
  if(relink.exchange(false)||linked!=previouslyLinked){
    sync.reset(); coincidence={}; syncWindow=0;
    autoDelay=legacyDelay=liveDelay=-1;
    if(linked) listen=0;
  }
  previouslyLinked=linked;
  if (!supported || b.getNumChannels() < 1 || b.getNumChannels() > 2)
    return;
  learner.beginBlock();
  const int channels = b.getNumChannels(), desired = selected(),
            src = linked?3:int(source->load());
  // Direct monitoring is a block-level switch. Never wait for an event
  // or a delayed dry tap when the user has disabled processing.
  if (bypassed || amount->load() <= 0.f) {
    if (!direct) {
      direct=true;
      transition=-1;
      sync.pause(); coincidence={}; syncWindow=0; legacyDelay=liveDelay=-1;
      reported=0;
      publishLatency();
    }
    learner.interrupt();
    fire=false;
    active=desired;
    current=active;
    float peak=0;
    for(int c=0;c<channels;++c){
      if(b.getNumSamples())peak=std::max(peak,b.getMagnitude(c,0,b.getNumSamples()));
      for(auto& path:paths[c])path->useProfile(nullptr);
    }
    meters[0]=meters[1]=peak;
    meters[2]=0.f;
    return;
  }
  if (direct) {
    // Drop pre-bypass history, including partial STFT and pending pulses.
    direct=false;
    active=desired;
    current=active;
    for(auto& channel:paths)channel[active]->clear();
    for(auto& d:dry)std::fill_n(d,4096,0.f);
    hold=clockIndex=0;
    last=average=0;
    autoDelay=-1;
    mix=amount->load()*.01f;
    listen=delta->load();
    reported=paths[0][active]->delay();
    publishLatency();
    stamp=0;
  }
  if(linked)sync.startBlock(ns,stamp);
  const float floor = Decibels::decibelsToGain(threshold->load());
  float peaks[3]{};
  constexpr int warm = 2816, fade = 480;
  for (int start = 0; start < b.getNumSamples();) {
    if (transition < 0 && active != desired) {
      for (int c = 0; c < channels; c++)
        paths[c][desired]->clear();
      target = desired;
      transition = 0;
    }
    int n = std::min(128, b.getNumSamples() - start);
    if (transition >= 0)
      n = std::min(n, warm + fade - transition);
    const bool training=learner.running();
    if(training)n=std::min(n,learn::Learner::duration-learner.progress.load());
    unsigned char triggers[128]{}, quick[128]{};
    float permit[128]{};
    float audio[2][128], wet[2][2][128];
    for (int i = 0; i < n; i++) {
      float most = 0;
      for (int c = 0; c < channels; c++) {
        float v = b.getSample(c, start + i);
        audio[c][i] = std::isfinite(v) ? v : 0.f;
        if (std::abs(audio[c][i]) > std::abs(most))
          most = audio[c][i];
      }
      if(training&&learner.running())learner.feed(most);
      // A transient proxy for Phase 05-A, never reads OS keys.
      float attack = std::abs(most - last);
      last = most;
      if (hold > 0)
        --hold;
      if (src == 0 && !hold && attack > floor && attack > average * 6) {
        autoDelay = 0;
        hold = 1440;
      }
      if (src != 0)
        autoDelay = -1;
      const bool shock = attack > std::max(.003f,average*7.f);
      average += .002f * (attack - average);
      bool hit =
          (linked && coincidence.tick(sync.tick(most),shock)) || (autoDelay == 0) || (src == 2 && ((clockIndex + i) & 2047) == 0);
      if (autoDelay >= 0)
        --autoDelay;
      if (i == 0 && fire.exchange(false))
        hit = true;
      if (hit) {
        liveDelay=32; legacyDelay=384;
        syncWindow=2880;
        ++events;
      }
      if(liveDelay>=0 && liveDelay--==0) quick[i]=1;
      if(legacyDelay>=0 && legacyDelay--==0) triggers[i]=1;
      permit[i]=linked ? std::min(1.f,syncWindow/192.f) : 1.f;
      if(syncWindow>0) --syncWindow;
      peaks[0] = std::max(peaks[0], std::abs(most));
    }
    for (int c = 0; c < channels; c++) {
      for(auto& path:paths[c])path->useProfile(training ? nullptr : learner.active());
      paths[c][active]->process(audio[c], active>=2 ? quick : triggers, wet[c][0], n);
      if (transition >= 0)
        paths[c][target]->process(audio[c], target>=2 ? quick : triggers, wet[c][1],
                                      n);
    }
    for (int i = 0; i < n; i++) {
      const float w =
          transition < 0
              ? 0.f
              : std::clamp(float(transition + i - warm) / (fade - 1), 0.f, 1.f);
      mix += std::clamp(amount->load() * .01f - mix, -1.f / 240, 1.f / 240);
      if(linked) listen=0;
      else listen += std::clamp(delta->load() - listen, -1.f / 240, 1.f / 240);
      for (int c = 0; c < channels; c++) {
        dry[c][clockIndex] = audio[c][i];
        auto tap = [&](int m) {
          return dry[c][(clockIndex + 4096 - paths[c][m]->delay()) & 4095];
        };
        float original = tap(active), filtered = wet[c][0][i];
        if (w > 0) {
          original += w * (tap(target) - original);
          filtered += w * (wet[c][1][i] - filtered);
        }
        float removed = permit[i] * mix * (original - filtered);
        float out =
            training ? original
                     : (1 - listen) * (original - removed) + listen * removed;
        b.setSample(c, start + i, out);
        peaks[1] = std::max(peaks[1], std::abs(out));
        peaks[2] = std::max(peaks[2], std::abs(removed));
      }
      clockIndex = (clockIndex + 1) & 4095;
    }
    if (transition >= 0 && (transition += n) >= warm + fade) {
      active = target;
      transition = -1;
      current = active;
      reported = paths[0][active]->delay();
      publishLatency();
    }
    start += n;
  }
  for (int k = 0; k < 3; k++)
    meters[k] = std::max(peaks[k], meters[k].load() *
                                       std::exp(-b.getNumSamples() / 8200.f));
}
void Keyless::getStateInformation(MemoryBlock &m) {
  if (auto xml = state.copyState().createXml())
    copyXmlToBinary(*xml, m);
}
void Keyless::setStateInformation(const void *data, int n) {
  if (auto xml = getXmlFromBinary(data, n); xml && xml->hasTagName("KEYLESS"))
    state.replaceState(ValueTree::fromXml(*xml));
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Keyless(); }
