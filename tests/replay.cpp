#include "../src/Processor.hpp"
#include <iostream>

#include <vector>
#include <string>
using namespace juce;
using I=int64_t;
static I ns(I sample){return 1000000000LL+std::llround(double(sample)*1e9/48000);}
static void check(bool ok){if(!ok)throw std::runtime_error("invalid replay");}
struct Replay{
 static void run(Keyless& p,const std::vector<float>& x,const std::vector<unsigned char>& pulses,int profile, int scenario,const std::string& name){
   auto l=p.getBusesLayout();l.inputBuses.set(0,AudioChannelSet::mono());l.outputBuses.set(0,AudioChannelSet::mono());check(p.setBusesLayout(l));
   p.state.getParameter("mode")->setValueNotifyingHost(float(profile));
   p.prepareToPlay(48000,128);
   const int d=p.getLatencySamples();
   MemoryBlock before,after;p.getStateInformation(before);
   if(scenario!=0){
     p.sync.request=true;
     // Synthetic calibration taps, +12 ms acoustic offset and one outlier.
     for(int i=0;i<144000;i+=128){
       AudioBuffer<float> b(1,128);b.clear();
       for(int j=0;j<9;j++){
         int t=9600+j*14400,peak=t+576+(j==2?720:0);
         if(i>=t&&i<t+128)p.keys.inbox.pulse(ns(t));
         if(peak>=i&&peak<i+128)b.setSample(0,peak-i,.5f);
       }
       p.processAt(b,false,true,ns(i),p.keys.inbox.take());
     }
     check(p.sync.result==timing::Sync::Locked&&std::abs(p.sync.offsetSamples-576)<=24);
   }
   std::vector<int> ticks;
   if(scenario){
     int k=0;
     for(int i=0;i<int(pulses.size());i++)if(pulses[i]){
       k++;
       int jitter=scenario==2?((k*347)%1153)-576:0;
       if(scenario==2&&k%10==0)continue;
       ticks.push_back(i-384-576+jitter);
     }
     std::sort(ticks.begin(),ticks.end());
   }
   size_t next=0;
   std::vector<float> y(x.size()+d);
   for(int i=0;i<int(y.size());i+=128){
     int n=std::min(128,int(y.size())-i);
     AudioBuffer<float> b(1,n);b.clear();
     if(i<int(x.size()))b.copyFrom(0,0,x.data()+i,std::min(n,int(x.size())-i));
     while(next<ticks.size()&&ticks[next]<=i)p.keys.inbox.pulse(ns(ticks[next++]));
     p.processAt(b,false,scenario!=0,ns(i),p.keys.inbox.take());
     std::copy_n(b.getReadPointer(0),n,y.data()+i);
   }
   p.getStateInformation(after);check(before==after);
   check(std::all_of(y.begin(),y.end(),[](float v){return std::isfinite(v);}));
   check(std::cout.write((char*)(y.data()+d),x.size()*4).good());
   std::cerr<<name<<" PASS PDC="<<d<<" state unchanged"<<std::endl;
 }
};
int main(int argc,char** argv){
 ScopedJuceInitialiser_GUI init;
 check(argc==3);
 int q=std::stoi(argv[1]),sc=std::stoi(argv[2]);
 Keyless p;
 auto l=p.getBusesLayout();l.inputBuses.set(0,AudioChannelSet::mono());l.outputBuses.set(0,AudioChannelSet::mono());check(p.setBusesLayout(l));
 p.state.getParameter("mode")->setValueNotifyingHost(float(q));p.prepareToPlay(48000,128);
 MemoryBlock before,after;p.getStateInformation(before);
 p.learner.command=learn::Learner::Start;
 MidiBuffer midi;
 for(int i=0;i<learn::Learner::duration;){
   int len=std::min(128,learn::Learner::duration-i);
   AudioBuffer<float> buf(1,len);
   check(std::cin.read((char*)buf.getWritePointer(0),len*4).good());
   p.processBlock(buf,midi);
   i+=len;
   check(p.learner.running()==(i<learn::Learner::duration));
 }
 check(p.learner.active()!=nullptr);
 p.getStateInformation(after);check(before==after);
 std::cerr<<p.learner.levels.load()<<" levels PASS 25s learned, no saved audio/profile or key data in host state"<<std::endl;
 const int n=102*48000;
 std::vector<unsigned char> pulse(n);
 check(std::cin.read((char*)pulse.data(),n).good());
 for(std::string stem:{"speech","keyboard","mix"}){
   std::vector<float> x(n);
   check(std::cin.read((char*)x.data(),4*n).good());
   for(int enabled:{0,1}){
     p.learner.command=learn::Learner::Toggle;
     Replay::run(p,x,pulse,q,sc,std::string(q?"Q":"B")+std::to_string(sc)+stem+(enabled?" learned":" baseline"));
     check(bool(p.learner.active())==bool(enabled));
   }
 }
}
