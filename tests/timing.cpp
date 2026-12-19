#include "../src/Timing.hpp"
#include <iostream>
#include <stdexcept>
using namespace timing;
#define CHECK(x) if(!(x))throw std::runtime_error(#x)
static int64_t ns(int n){return 1000000000LL+std::llround(n*1e9/48000.);}
static void test(int block,int offset,int kind){
 Sync s;
 Inbox in;
 int next=9600,k=0,fires=0;
 for(int i=0;i<150000;i+=block){
   if(i>=next&&k<11){
      in.pulse(ns(next));
      next+=12000;k++;
   }
   s.startBlock(ns(i),in.take());
   for(int j=0;j<block;j++){
     int n=i+j;int idx=(n-6000)/12000;
     int impulse=9600+12000*idx+offset;
     if(kind==1)impulse+=((idx%3)-1)*720;
     if(kind==3&&idx==3)impulse+=960;
     if(s.tick(kind!=2&&n==impulse?.5f:0)){
       CHECK(k>5);++fires;
     }
   }
 }
 if(kind==0||kind==3){
   CHECK(s.result==Sync::Locked);CHECK(std::abs(s.offsetSamples-offset)<=24);
   CHECK(fires>=4);
 }else {CHECK(s.result==Sync::Listening);CHECK(fires==0);}
 s.reset();CHECK(s.progress==0&&s.offsetSamples==0&&s.result==Sync::Idle);
}
int main(){
 for(int bs:{64,128,257,512,1024})for(int d:{-192,0,336,1200,1920,2640})test(bs,d,0);
 test(128,400,1);test(128,400,2);test(128,400,3);
 Inbox in;in.pulse(1);in.pulse(2);CHECK(in.take()==2&&in.take()==0);
 in.pulse(3);in.expire(60000000);CHECK(in.take()==0);
 Sync s;
 for(int i=0;i<31*48000;++i)CHECK(!s.tick(0));
 int pos=31*48000;
 for(int d:{576,1824,288}){
   int hits=0;
   for(int i=0;i<22;++i){
     int len=5000+(i*351)%3000;
     s.startBlock(ns(pos),ns(pos));
     for(int j=0;j<len;++j){
       if(j==3740)s.startBlock(ns(pos+j),ns(pos+j));
       bool fire=s.tick(j==d+(i%3-1)*48?.4f:0.f);
       if(fire && std::abs(j-d)<145)++hits;
     }
     pos+=len;
   }
   CHECK(s.result==Sync::Locked && std::abs(s.offsetSamples-d)<100 && hits>6);
 }
 s.pause();s.startBlock(ns(pos),ns(pos-3000));
 for(int j=0;j<5000;++j)CHECK(!s.tick(0));
 CHECK(s.result==Sync::Listening);
 std::cout<<"PASS automatic sync, 30 timing cases, outlier, silence, jitter, drift recovery, key releases, pause\n";
}
