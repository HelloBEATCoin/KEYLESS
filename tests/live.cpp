#include "../src/Live.hpp"
#include "../src/Learn.hpp"
#include <vector>
#include <iostream>
#include <chrono>
#include <stdexcept>
#include <memory>
using namespace std;
int main(){
  constexpr int n=8*48000;
  learn::Learner l;
  auto read=[](auto &v){if(!cin.read((char*)v.data(),v.size()*sizeof(v[0])))throw runtime_error("short input");};
  vector<float> taps(learn::Learner::duration);read(taps);
  l.command=learn::Learner::Start;l.beginBlock();
  for(float x:taps)l.feed(x);
  if(!l.active())throw runtime_error("training failed");
  vector<unsigned char> pulses(n);read(pulses);
  for(int scenario:{0,1,2,3}){
    vector<float> x(n+2048);x.resize(n);read(x);x.resize(n+2048);
    for(int d:{1280,1408,320,640}){
      bool baseline=d>1000;
      unique_ptr<Core> path;
      if(baseline)path=d==1280?makeFast():makeHigh();
      else path=make_unique<Live>(d);
      path->useProfile(l.active());
      vector<float> y(x.size());
      vector<unsigned char> e(x.size());
      int count=0;float last=0,avg=0;
      Coincidence match;
      for(int i=0;i<n;i++){
        float dx=abs(x[i]-last);last=x[i];
        bool pulse=scenario!=3 && pulses[i];
        bool hit=baseline?pulse:match.tick(pulse,dx>max(.003f,7*avg));
        avg+=.002f*(dx-avg);
        if(hit){e[i+(baseline?288:32)]=1;count++;}
      }
      auto start=chrono::steady_clock::now();
      for(int i=0;i<int(x.size());i+=128) path->process(x.data()+i,e.data()+i,y.data()+i,128);
      double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
      for(int i=0;i<n;i++){
        if(!isfinite(y[i+d]) || (scenario==3 && x[i]!=y[i+d]))throw runtime_error("idle mismatch");
      }
      cerr<<scenario<<" "<<d<<" "<<count<<" "<<ms<<endl;
      cout.write((char*)(y.data()+d),4*n);
    }
  }
}
