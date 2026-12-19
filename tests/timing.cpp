#include "../src/Timing.hpp"
#include <iostream>
#include <stdexcept>
using namespace timing;
#define CHECK(x) if(!(x))throw std::runtime_error(#x)
static int64_t ns(int n){return 1000000000LL+std::llround(n*1e9/48000.);}
static void test(int block,int offset,int kind){
 Sync s;s.request=true;
 Inbox in;
 int next=9600,k=0;
 for(int i=0;i<1500000;i+=block){
   if(i>=next&&k<9){
      in.pulse(ns(next));
      next+=14400;k++;
   }
   s.startBlock(ns(i),in.take());
   for(int j=0;j<block;j++){
     int n=i+j;int idx=(n-5000)/14400;
     int impulse=9600+14400*idx+offset;
     if(kind==1)impulse+=((idx%3)-1)*720;
     if(kind==3&&idx==3)impulse+=960;
     s.tick(kind!=2&&n==impulse?.5f:0);
   }
   if(s.result!=Sync::Listening)break;
 }
 if(kind==0||kind==3){
   CHECK(s.result==Sync::Locked);CHECK(std::abs(s.offsetSamples-offset)<=24);
 }else if(kind==1) {CHECK(s.result==Sync::Unstable);}
 else {CHECK(s.result==Sync::Timeout);}
 s.reset();CHECK(s.progress==0&&s.offsetSamples==0&&s.result==Sync::Idle);
}
int main(){
 for(int bs:{64,128,257,512})for(int d:{-192,0,336,1200,1920})test(bs,d,0);
 test(128,400,1);test(128,400,2);test(128,400,3);
 Inbox in;in.pulse(1);in.pulse(2);CHECK(in.take()==2&&in.take()==0);
 in.pulse(3);in.expire(60000000);CHECK(in.take()==0);
 Sync sync;sync.startBlock(ns(0),ns(-3000));
 for(int i=0;i<2000;i++){CHECK(!sync.tick(0));}
 sync.startBlock(ns(2000),ns(1952));
 for(int i=0;i<1200;i++){CHECK(sync.tick(0)==(i==240));}
 std::cout<<"PASS 20 calibration cases (64/128/257/512 blocks; -4/0/7/25/40 ms, <=0.5 ms error)\nPASS unstable, silence timeout, one outlier, stale event, one-shot, reset\n";
}
