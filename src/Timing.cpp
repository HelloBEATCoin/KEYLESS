#include "Timing.hpp"
#if defined(__APPLE__)
#include <CoreGraphics/CoreGraphics.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mutex>
namespace {
std::mutex registration;
bool unusedOrOwned(HWND expected) {
 UINT n=0;
 if(GetRegisteredRawInputDevices(nullptr,&n,sizeof(RAWINPUTDEVICE))==UINT(-1)||n>256)return false;
 RAWINPUTDEVICE devices[256]{};
 UINT size=256;
 UINT got=GetRegisteredRawInputDevices(devices,&size,sizeof(RAWINPUTDEVICE));
 if(got==UINT(-1))return false;
 for(UINT i=0;i<got;i++){
   auto &d=devices[i];
   if(d.usUsagePage==1&&(d.usUsage==6||d.usUsage==0))
     return expected && d.hwndTarget==expected;
 }
 return !expected;
}
}
#endif
namespace timing {
void Monitor::connect(){
 disconnect();quit=false;status=Starting;
 try{worker=std::thread([this]{run();});}catch(...){status=Failed;}
}
void Monitor::disconnect(){
 quit=true;
 if(worker.joinable())worker.join();
 status=Off;inbox.take();
}
void Monitor::run(){
#if defined(__APPLE__)
 auto count=[](){return CGEventSourceCounterForEventType(kCGEventSourceStateCombinedSessionState,kCGEventKeyDown)
                  +CGEventSourceCounterForEventType(kCGEventSourceStateCombinedSessionState,kCGEventKeyUp);};
 auto last=count();status=Ready;
 while(!quit.load()){
   auto c=count();auto ns=now();
   if(c!=last)inbox.pulse(ns);
   last=c;inbox.expire(ns);
   std::this_thread::sleep_for(std::chrono::milliseconds(1));
 }
#elif defined(_WIN32)
 // Only a keyboard collection is registered on this thread. WM_INPUT is a
 // notification. Never request the payload, scan code, device or virtual key.
 std::unique_lock<std::mutex> lock(registration,std::try_to_lock);
 if(!lock||!unusedOrOwned(nullptr)){status=Conflict;return;}
 HWND window=CreateWindowExW(0,L"STATIC",L"KEYLESS timing",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
 if(!window){status=Failed;return;}
 RAWINPUTDEVICE dev{1,6,RIDEV_INPUTSINK,window};
 if(!RegisterRawInputDevices(&dev,1,sizeof(dev))){DestroyWindow(window);status=Failed;return;}
 status=Ready;
 auto check=now();
 while(!quit.load()){
   MSG msg{};
   for(int i=0;i<64&&PeekMessageW(&msg,window,WM_INPUT,WM_INPUT,PM_REMOVE);++i){
     if(msg.message==WM_INPUT){
       auto age=DWORD(GetTickCount()-msg.time);
       if(age<50)inbox.pulse(now()-int64_t(age)*1000000);
       DefWindowProcW(window,WM_INPUT,msg.wParam,msg.lParam);
     }
   }
   auto t=now();inbox.expire(t);
   if(t-check>500000000){
     if(!unusedOrOwned(window)){status=Conflict;break;}
     check=t;
   }
   MsgWaitForMultipleObjectsEx(0,nullptr,5,QS_RAWINPUT,MWMO_INPUTAVAILABLE);
 }
 if(unusedOrOwned(window)){
   RAWINPUTDEVICE remove{1,6,RIDEV_REMOVE,nullptr};
   RegisterRawInputDevices(&remove,1,sizeof(remove));
 }
 DestroyWindow(window);
#else
 status=Unavailable;
#endif
}
}
