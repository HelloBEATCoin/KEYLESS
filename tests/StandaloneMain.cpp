#include "../src/Processor.hpp"
#include <iostream>
extern juce::JUCEApplicationBase *juce_CreateApplication();
static void require(bool ok, const char *msg) {
  if (!ok)
    throw std::runtime_error(msg);
}
static int selfTest() {
  using namespace juce;
  ScopedJuceInitialiser_GUI init;
  Keyless p;
  MidiBuffer midi;
  auto set = [&](const char *id, float v) {
    p.state.getParameter(id)->setValueNotifyingHost(v);
  };
  set("source", .5f);
  for (int q : {0, 1}) {
    set("mode", float(q));
    p.prepareToPlay(48000, 128);
    const int d = q ? 1408 : 1280;
    require(p.getLatencySamples() == d, "PDC");
    AudioBuffer<float> buffer(2, 6000);
    buffer.clear();
    buffer.setSample(0, 321, .75f);
    p.processBlock(buffer, midi);
    require(buffer.getSample(0, d + 321) == .75f &&
                buffer.getMagnitude(1, 0, 6000) == 0,
            "impulse routing");
    std::cout << "PASS stereo impulse and PDC " << d << std::endl;
  }
  for(float speed : {.5f,1.f,0.f}){
    set("speed",speed);
    set("delta",1.f);
    p.prepareToPlay(48000,128);
    p.keys.status=timing::Monitor::Ready;
    const int delay=speed==.5f?320:speed==1.f?640:1408;
    require(p.getLatencySamples()==delay,"sync delay");
    for(int i=0;i<80;i++){
      AudioBuffer<float> in(2,128);
      in.clear();
      for(int j=0;j<128;j++) in.setSample(0,j,.1f*std::sin(.02f*(128*i+j)));
      if(i%5==4)p.keys.inbox.pulse(timing::now());
      p.processBlock(in,midi);
      for(int j=0;j<128;j++){
        const int n=i*128+j-delay;
        require(in.getSample(0,j)==(n<0?0.f:.1f*std::sin(.02f*n)),"idle sync must pass dry");
      }
    }
    require(p.events.load()==0,"unconfirmed events rejected");
    std::cout<<"PASS sync idle, false pulses and delta guard "<<delay<<std::endl;
    p.keys.status=timing::Monitor::Off;
    set("delta",0.f);
  }
  MemoryBlock saved;
  p.getStateInformation(saved);
  set("mode", 0);
  p.setStateInformation(saved.getData(), int(saved.getSize()));
  require(p.state.getRawParameterValue("mode")->load() == 1, "restore");
  std::cout << "PASS parameter restore" << std::endl;
  p.prepareToPlay(44100, 128);
  AudioBuffer<float> a(2, 512);
  a.clear();
  a.setSample(0, 1, .5f);
  p.processBlock(a, midi);
  require(a.getSample(0, 1) == .5f && p.getLatencySamples() == 0,
          "unsupported sample rate");
  std::cout << "PASS unsupported sample rate passthrough" << std::endl;
  set("mode", 0);
  set("source", 0);
  p.prepareToPlay(48000, 128);
  std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
  require(editor && editor->getWidth() > 0, "editor");
  auto img =
      editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.f);
  File file = File::getCurrentWorkingDirectory().getChildFile("KEYLESS_UI.png");
  FileOutputStream stream(file);
  stream.setPosition(0);
  stream.truncate();
  require(PNGImageFormat().writeImageToStream(img, stream), "PNG");
  stream.flush();
  std::cout << "PASS editor " << img.getWidth() << " x " << img.getHeight()
            << std::endl;
  auto click = [&](const String &label) {
    for (auto *c : editor->getChildren())
      if (auto *btn = dynamic_cast<TextButton *>(c);
          btn && btn->getButtonText() == label) {
        btn->onClick();
        return;
      }
    throw std::runtime_error("missing button");
  };
  MemoryBlock prior,learned;
  p.getStateInformation(prior);
  click("Learn");
  for(int i=0;i<learn::Learner::duration;i+=128){
    AudioBuffer<float> tap(2,128);
    for(int j=0;j<128;j++){
      int t=(i+j)%6400;
      for(int ch=0;ch<2;ch++)
        tap.setSample(ch,j,.3f*std::sin(.35f*t)*std::exp(-t/960.f));
    }
    p.processBlock(tap,midi);
    if(i==640000){
      Thread::sleep(60);Timer::callPendingTimersSynchronously();
      auto view=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.f);
      FileOutputStream png(File::getCurrentWorkingDirectory().getChildFile("KEYLESS_Learn.png"));
      png.setPosition(0);png.truncate();
      require(PNGImageFormat().writeImageToStream(view,png),"learning preview");
    }
  }
  require(p.learner.active()!=nullptr,"Learn activation");
  p.getStateInformation(learned);
  require(learned==prior,"Learn must not serialize data");
  Thread::sleep(60);Timer::callPendingTimersSynchronously();
  set("bypass",1);
  a.clear();a.setSample(0,11,.75f);p.processBlock(a,midi);
  require(p.learner.active()&&p.getLatencySamples()==0&&a.getSample(0,11)==.75f,"direct monitoring");
  Thread::sleep(60);Timer::callPendingTimersSynchronously();
  {
    auto view=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.f);
    FileOutputStream png(File::getCurrentWorkingDirectory().getChildFile("KEYLESS_Direct.png"));
    png.setPosition(0);png.truncate();
    require(PNGImageFormat().writeImageToStream(view,png),"direct preview");
  }
  set("bypass",0);
  for(int i=0;i<5;i++){
    a.clear();p.processBlock(a,midi);
    require(p.learner.active() && p.getLatencySamples()==1280 && a.getMagnitude(0,a.getNumSamples())==0,"resume without stale samples");
  }
  a.clear();a.setSample(1,5,-.75f);p.processBlockBypassed(a,midi);
  require(p.getLatencySamples()==0&&a.getSample(1,5)==-.75f,"host bypass");
  a.clear();p.processBlock(a,midi);
  std::cout<<"PASS direct bypass, profile retained, no stale audio, host bypass"<<std::endl;
  click("Forget");a.clear();p.processBlock(a,midi);
  require(!p.learner.has&&!p.learner.active(),"forget");
  std::cout<<"PASS Learn button, 25s, private host state, Forget"<<std::endl;
  click("Test hit");
  click("Quality");
  for (int j = 0; j < 40; j++) {
    a.clear();
    p.processBlock(a, midi);
  }
  Timer::callPendingTimersSynchronously();
  require(p.events.load() > 0 && p.current.load() == 1 &&
              p.reported.load() == 1408 && p.getLatencySamples() == 1408,
          "trigger/mode switch");
  std::cout << "PASS test hit and live transition" << std::endl;
  // Simulate the adapter without reading the machine's keyboard.
  p.keys.status=timing::Monitor::Ready;
  p.prepareToPlay(48000,128);
  const int initial=p.events.load();
  AudioBuffer<float> block(2,128);
  for(int i=0;i<480;++i){
    block.clear();
    if(i%48==10)p.keys.inbox.pulse(timing::now());
    if(i%48==14)block.setSample(0,48,.5f);
    p.processBlock(block,midi);
    if(i==280){
      require(p.sync.result==timing::Sync::Locked,"auto lock without calibration");
      editor.reset();
      require(p.keys.status==timing::Monitor::Ready,"monitor lost on editor close");
    }
  }
  require(p.events.load()>initial && p.sync.result==timing::Sync::Locked,"closed editor sync");
  editor.reset(p.createEditor());
  click("Disconnect");
  block.clear();p.processBlock(block,midi);
  require(p.keys.status==timing::Monitor::Off && p.sync.result==timing::Sync::Idle,"disconnect");
  std::cout<<"PASS automatic lock, editor close, background strikes, reopen and disconnect"<<std::endl;
  return 0;
}
int main(int argc, char **argv) {
  if (argc == 2 && std::string(argv[1]) == "--self-test") {
    try {
      return selfTest();
    } catch (const std::exception &ex) {
      std::cerr << ex.what() << std::endl;
      return 1;
    }
  }
  juce::JUCEApplicationBase::createInstance = &juce_CreateApplication;
  return juce::JUCEApplicationBase::main(argc, (const char **)argv);
}
