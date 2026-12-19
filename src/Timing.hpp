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
// Audio-thread only, 48 kHz. Retain 1 ms energy bins and relative offsets,
// never key identities, a keystroke log, or microphone recordings.
class Sync {
 static constexpr int ms=48, past=12, future=64, votes=12;
 std::array<float,256> envelope{};
 std::array<int,votes> delays{};
 std::array<bool,4096> scheduled{};
 int64_t pos=0, candidate=-1, previous=-48000, lastPeak=-48000;
 float last=0, sum=0;
 int count=0, cursor=0, offset=0, misses=0;
 bool locked=false;
 void listen() noexcept {
   locked=false; misses=count=cursor=offset=0;
   scheduled.fill(false); delays.fill(0);
   offsetSamples=0;progress=0;result=Listening;
 }
 void score() noexcept {
   const auto event=candidate;
   candidate=-1;
   float best=0,total=0;
   int64_t peak=0;
   for(auto b=event/ms-past;b<=event/ms+future;++b){
     float v=envelope[b&255];total+=v;
     if(v>best){peak=b*ms+ms/2;best=v;}
   }
   // Reject sustained sound and avoid counting one strike twice.
   if(best<1.e-6f || best*(past+future+1)<total*4 || peak-lastPeak<20*ms){
     if(locked && ++misses>=6)listen();
     return;
   }
   lastPeak=peak;
   int delay=int(peak-event);
   if(locked){
     if(std::abs(delay-offset)>6*ms){
       if(++misses<5)return;
       listen();
     }else misses=0;
   }
   delays[cursor]=delay; cursor=(cursor+1)%votes;
   count=std::min(votes,count+1);
   // Find the largest cluster within an 8 ms span; isolated speech
   // transients and quieter key releases need not agree.
   auto sorted=delays;
   std::sort(sorted.begin(),sorted.begin()+count);
   int start=0, size=0;
   for(int i=0,j=0;i<count;++i){
     while(sorted[i]-sorted[j]>8*ms)++j;
     if(i-j+1>size){start=j;size=i-j+1;}
   }
   progress=size;
   if(size<5 || size*5<count*3)return;
   int median=sorted[start+size/2];
   offset=locked ? offset+std::clamp(median-offset,-24,24) : median;
   locked=true;offsetSamples=offset;result=Locked;
 }
public:
 enum Result{Idle,Listening,Locked};
 std::atomic<int> result{Idle},offsetSamples{0},progress{0};
 void reset() noexcept {
   envelope.fill(0);pos=0;candidate=-1;previous=lastPeak=-48000;
   last=sum=0;listen();result=Idle;
 }
 void pause() noexcept { reset(); }
 void startBlock(int64_t anchor,int64_t stamp) noexcept {
   if(result==Idle)result=Listening;
   if(!stamp || stamp>anchor+1000000 || stamp<anchor-50000000)return;
   const int64_t event=pos+std::llround(double(stamp-anchor)*.000048);
   if(event>=past*ms && event-previous>=80*ms && candidate<0){
     previous=candidate=event;
   }
   if(!locked)return;
   const int64_t due=event+offset;
   if(due<pos-960||due>=pos+4096)return;
   scheduled[std::max<int64_t>(pos,due)&4095]=true;
 }
 bool tick(float x) noexcept {
   float dx=x-last;last=x;sum+=dx*dx;
   if(pos%ms==ms-1){
     envelope[(pos/ms)&255]=sum;sum=0;
     if(candidate>=0 && pos/ms>=candidate/ms+future)score();
   }
   auto &slot=scheduled[pos++&4095];bool fire=slot;slot=false;return fire;
 }
};
}
