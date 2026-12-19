#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>
#include <array>
#include <algorithm>
#include <cmath>
namespace timing {
inline int64_t now() noexcept {
 return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// A single expiring timestamp. No identity, raw payload or sequence buffer.
struct Inbox {
 static_assert(std::atomic<int64_t>::is_always_lock_free);
 std::atomic<int64_t> stamp{0};
 void pulse(int64_t ns) noexcept {stamp.store(ns);}
 int64_t take() noexcept {return stamp.exchange(0);}
 void expire(int64_t ns) noexcept {
   auto s=stamp.load(); if(s && ns-s>50000000)stamp.compare_exchange_strong(s,0);
 }
};
class Monitor {
 std::thread worker;
 std::atomic<bool> quit{false};
 void run();
public:
 enum Status{Off,Starting,Ready,Unavailable,Conflict,Failed};
 std::atomic<int> status{Off};
 Inbox inbox;
 void connect();
 void disconnect();
 ~Monitor(){disconnect();}
};
// Audio thread only. One millisecond energy envelope, no audio clips.
class Sync{
 std::array<float,128> envelope{};
 std::array<int,9> delays{};
 std::array<bool,4096> scheduled{};
 int64_t pos=0,candidate=-1,previous=-48000,deadline=0;
 float last=0,sum=0;
 int count=0,offset=0;
 bool calibrating=false;
 void score(){
   int64_t peak=0;
   float best=0,total=0;
   for(int64_t b=candidate/48-30;b<=candidate/48+45;b++){
     float v=envelope[b&127];total+=v;
     if(v>best){peak=b*48+24;best=v;}
   }
   if(best>1e-6f && best*76>total*4) {
     delays[count++]=int(peak-candidate);progress=count;
     if(count==9){
       auto v=delays;std::sort(v.begin(),v.end());
       int med=v[4],inliers=0;
       for(int k:v)inliers+=std::abs(k-med)<=192;
       if(inliers>=7 && med>=-288 && med<=2112){
         offset=med; offsetSamples=med; result=Locked;
       }else result=Unstable;
       calibrating=false;delays.fill(0);
     }
   }
   candidate=-1;
 }
public:
 enum Result{Idle,Listening,Locked,Unstable,Timeout};
 std::atomic<int> result{Idle},offsetSamples{0},progress{0};
 std::atomic<bool> request{false};
 void reset(){
   envelope.fill(0);scheduled.fill(false);delays.fill(0);
   pos=deadline=0;candidate=-1;previous=-48000;last=sum=0;
   count=offset=0;calibrating=false;request=false;
   progress=offsetSamples=0;result=Idle;
 }
 void pause() noexcept {
   const bool locked=result==Locked;
   const int saved=offset;
   reset();
   if(locked){offset=saved;offsetSamples=saved;result=Locked;}
 }
 void startBlock(int64_t anchor,int64_t stamp) noexcept{
   if(request.exchange(false)){
     calibrating=true;count=0;candidate=-1;previous=pos-48000;
     progress=0;result=Listening;deadline=pos+30*48000;
     delays.fill(0);scheduled.fill(false);
   }
   if(!stamp||stamp>anchor+1000000||stamp<anchor-50000000)return;
   auto event=pos+std::llround(double(stamp-anchor)*.000048);
   if(calibrating){
     if(event>=1440 && event-previous>=9600 && candidate<0){candidate=event;previous=event;}
     return;
   }
   // Existing phase 04-B DSP maps a pulse to input sample (arrival - 384).
   auto due=event+offset+384-96;
   if(due<pos-960||due>=pos+4096)return;
   scheduled[std::max<int64_t>(pos,due)&4095]=true;
 }
 bool tick(float x)noexcept{
   if(calibrating){
     auto dx=x-last;sum+=dx*dx;
     if(pos%48==47){
       envelope[(pos/48)&127]=sum;sum=0;
       if(candidate>=0&&pos/48>=candidate/48+45)score();
     }
     if(calibrating && pos>=deadline){result=Timeout;calibrating=false;delays.fill(0);candidate=-1;}
   }
   last=x;
   auto &slot=scheduled[pos++&4095];bool fire=slot;slot=false;return fire;
 }
};
}
