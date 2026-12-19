#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include <cmath>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <iostream>
#include <stdexcept>
using namespace Steinberg;
using namespace Steinberg::Vst;
#define CHECK(e)                                                               \
  if (!(e))                                                                    \
  throw std::runtime_error(#e)
struct Change : IParameterChanges, IParamValueQueue {
  const char* name="mode";
  double val = 0;
  tresult queryInterface(const TUID, void **o) override {
    *o = nullptr;
    return kNoInterface;
  }
  uint32 addRef() override { return 1; }
  uint32 release() override { return 1; }
  int32 getParameterCount() override { return 1; }
  IParamValueQueue *getParameterData(int32 i) override {
    return i ? nullptr : this;
  }
  IParamValueQueue *addParameterData(const ParamID &, int32 &) override {
    return nullptr;
  }
  ParamID getParameterId() override {
    uint32 hash = 0;
    for (char c : std::string(name))
      hash = 31 * hash + c;
    return hash & 0x7fffffff;
  }
  int32 getPointCount() override { return 1; }
  tresult getPoint(int32, int32 &pos, ParamValue &value) override {
    pos = 0;
    value = val;
    return kResultOk;
  }
  tresult addPoint(int32, ParamValue, int32 &) override { return kResultFalse; }
};
int main(int argc, char **argv) {
  CHECK(argc == 2);
#ifdef _WIN32
  auto lib = LoadLibraryA(argv[1]);
  CHECK(lib);
  auto init = reinterpret_cast<bool(*)()>(GetProcAddress(lib,"InitDll"));
  auto get = reinterpret_cast<IPluginFactory*(*)()>(GetProcAddress(lib,"GetPluginFactory"));
  CHECK(init && get && init());
  auto factory = get();
#else
  auto lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  CHECK(lib);
  CHECK(((bool (*)(void *))dlsym(lib, "ModuleEntry"))(lib));
  auto factory = ((IPluginFactory * (*)()) dlsym(lib, "GetPluginFactory"))();
  #endif
  CHECK(factory);
  PClassInfo info{};
  CHECK(factory->getClassInfo(0, &info) == kResultOk);
  IComponent *c = nullptr;
  CHECK(factory->createInstance(info.cid, IComponent_iid, (void **)&c) ==
        kResultOk);
  CHECK(c->initialize(nullptr) == kResultOk);
  IAudioProcessor *p = nullptr;
  CHECK(c->queryInterface(IAudioProcessor_iid, (void **)&p) == kResultOk);
  CHECK(c->activateBus(kAudio, kInput, 0, true) == kResultOk);
  CHECK(c->activateBus(kAudio, kOutput, 0, true) == kResultOk);
  ProcessSetup setup{kRealtime, kSample32, 128, 48000};
  CHECK(p->setupProcessing(setup) == kResultOk);
  CHECK(c->setActive(true) == kResultOk);
  p->setProcessing(true);
  float x[2][128]{}, y[2][128]{};
  float *in[2]{x[0], x[1]}, *out[2]{y[0], y[1]};
  AudioBusBuffers input, output;
  input.numChannels = output.numChannels = 2;
  input.channelBuffers32 = in;
  output.channelBuffers32 = out;
  ProcessData d;
  d.processMode = kRealtime;
  d.symbolicSampleSize = kSample32;
  d.numSamples = 128;
  d.numInputs = d.numOutputs = 1;
  d.inputs = &input;
  d.outputs = &output;
  Change change;
  for (int mode : {0, 1, 0}) {
    change.val = mode;
    int found = -1;
    for (int block = 0; block < 64; block++) {
      d.inputParameterChanges = block ? nullptr : &change;
      x[0][0] = block == 32 ? .0005f : 0.f;
      CHECK(p->process(d) == kResultOk);
      for (int i = 0; i < 128; i++)
        if (std::abs(y[0][i]) > .0004f)
          found = (block - 32) * 128 + i;
    }
    std::cout << "mode " << mode << " VST3 reported " << p->getLatencySamples()
              << " measured " << found << std::endl;
    CHECK(found == (mode ? 1408 : 1280));
    CHECK(p->getLatencySamples() == uint32(found));
  }
  auto route=[&](const char* name,double val,int delay){
    change.name=name;change.val=val;
    int found=-1;
    for(int b=0;b<32;b++){
      d.inputParameterChanges=b?nullptr:&change;
      x[0][0]=b?0.f:.0005f;
      CHECK(p->process(d)==kResultOk);
      CHECK(p->getLatencySamples()==uint32(delay));
      for(int i=0;i<128;i++)if(std::abs(y[0][i])>.0004f){
        CHECK(found==-1);found=b*128+i;
      }
    }
    CHECK(found==delay);
    std::cout<<name<<"="<<val<<" live PDC and measured "<<found<<std::endl;
  };
  route("bypass",1,0);
  route("mode",1,0);
  route("bypass",0,1408);
  route("amount",0,0);
  route("bypass",1,0);
  route("amount",1,0);
  route("bypass",0,1408);
  for (double speed : {.5,1.,0.}) {
    route("bypass",1,0);
    route("speed",speed,0);
    route("bypass",0,speed==.5?320:speed==1?640:1408);
  }
  p->setProcessing(false);
  c->setActive(false);
  p->release();
  c->terminate();
  c->release();
  factory->release();
#ifdef _WIN32
  auto finish = reinterpret_cast<bool(*)()>(GetProcAddress(lib,"ExitDll"));
  CHECK(finish && finish());
  FreeLibrary(lib);
#else
  ((bool (*)())dlsym(lib, "ModuleExit"))();
  dlclose(lib);
#endif
}
