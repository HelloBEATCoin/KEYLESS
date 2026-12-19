#pragma once
#include "Live.hpp"
#include "Bridge.hpp"
#include "Timing.hpp"
#include "Learn.hpp"
#include <juce_audio_utils/juce_audio_utils.h>

class Keyless final : public juce::AudioProcessor {
public:
  using Params = juce::AudioProcessorValueTreeState;
  Keyless();
  ~Keyless() override = default;
  Params state;
  learn::Learner learner;
  timing::Monitor keys;
  timing::Sync sync;
  std::atomic<bool> relink{false};
  std::atomic<int> reported{0}, current{0}, events{0};
  std::atomic<float> meters[3]{};
  std::atomic<bool> fire{false}, supported{false};
  const juce::String getName() const override { return "KEYLESS"; }
  bool isBusesLayoutSupported(const BusesLayout &) const override;
  void prepareToPlay(double, int) override;
  void releaseResources() override {learner.interrupt();}
  void reset() override;
  void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
  void processBlockBypassed(juce::AudioBuffer<float> &,
                            juce::MidiBuffer &) override;
  juce::AudioProcessorParameter *getBypassParameter() const override {
    return state.getParameter("bypass");
  }
  juce::AudioProcessorEditor *createEditor() override;
  bool hasEditor() const override { return true; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 0.04; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String &) override {}
  void getStateInformation(juce::MemoryBlock &) override;
  void setStateInformation(const void *, int) override;

private:
  friend struct Replay;
  bool previouslyLinked=false, direct=false;
  void processAt(juce::AudioBuffer<float>&,bool,bool,int64_t,int64_t);
  std::unique_ptr<Core> paths[2][4];
  Coincidence coincidence;
  int target=0, legacyDelay=-1, liveDelay=-1, syncWindow=0;
  int selected() const;
  int active = 0, transition = -1, clockIndex = 0, hold = 0, autoDelay = -1;
  float last = 0, average = 0, mix = 1, listen = 0;
  float dry[2][4096]{};
  std::atomic<float> *speed, *mode, *amount, *source, *threshold, *delta, *bypass;
  void process(juce::AudioBuffer<float> &, bool);
  void publishLatency();
};
