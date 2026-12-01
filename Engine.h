#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
namespace st {
struct Step { int pitch=0, velocity=100, gate=38, chance=100; bool on=false, slide=false, lock=false; };
inline uint32_t pack(Step s) { return uint32_t(s.pitch&31) | uint32_t(s.velocity&127)<<5 | uint32_t(s.gate&127)<<12 | uint32_t(s.chance&127)<<19 | uint32_t(s.on)<<26 | uint32_t(s.slide)<<27 | uint32_t(s.lock)<<28; }
inline Step unpack(uint32_t n) {return {int(n&31),int(n>>5&127),int(n>>12&127),int(n>>19&127),bool(n>>26&1),bool(n>>27&1),bool(n>>28&1)};}
using Pattern=std::array<Step,64>;
inline int note(int root,int octave,int pitch,int scale){ constexpr int intervals[5][7]={{0,2,3,5,7,8,10},{0,1,3,5,7,8,10},{0,2,3,5,7,9,10},{0,2,3,5,7,8,11},{0,2,4,5,7,9,11}};return std::clamp(36+root+12*octave+12*(pitch/7)+intervals[std::clamp(scale,0,4)][pitch%7],0,127); }
inline int index(int64_t tick,int length,int direction) {length=std::clamp(length,1,64); auto mod=[](int64_t a,int b){return int((a%b+b)%b);}; if(direction==1)return length-1-mod(tick,length);if(direction==2&&length>1){int x=mod(tick,2*length-2);return x<length?x:2*length-2-x;}if(direction==3){uint64_t x=uint64_t(tick)*0x9e3779b97f4a7c15ULL;return int((x^(x>>33))%uint64_t(length));}return mod(tick,length);}
inline double start(int64_t tick,double rate,int swing){return double(tick)*rate+(tick%2!=0?rate*.45*std::clamp((swing-50)/50.0,0.0,1.0):0.0);}
inline Pattern generate(Pattern old,int length,int style,int density,int gate,int accent,int slide,int octave,int range,bool kickSafe,bool rhythmLock,bool pitchLock,bool accentLock,bool mutate,int variation,std::mt19937& rng){
 constexpr uint16_t rhythms[]={0xD64D,0xEEEE,0xA993,0x8484,0xEDB7,0x4949,0x9249};
 auto random=[&](){return int(rng()%100);};
 for(int i=0;i<length;++i){auto& s=old[size_t(i)];if(s.lock||(mutate&&random()>=variation))continue;
  bool base=(rhythms[std::clamp(style,0,6)]>>(i%16))&1;int odds=std::clamp(density+(base?25:-25),0,100);
  if(!rhythmLock)s.on=(!kickSafe||i%4!=0)&&random()<odds;
  if(!pitchLock){int p=0;if(random()<(style==5?65:style==4?45:22)){constexpr int choices[]={1,2,3,4,5,6};p=choices[rng()%6];}if(random()<octave)p+=7; s.pitch=std::min(p,std::max(0,range*7-1));}
  if(!accentLock)s.velocity=std::clamp(76+int(rng()%18)+(random()<accent?30:0),1,127);
  s.gate=std::clamp(gate+int(rng()%17)-8,1,100);s.chance=100;s.slide=random()<slide;
 }return old;
}
// Host-PPQ scheduler. Event times are in quarter notes, converted to sample offsets by the caller.
struct Scheduler {
 int active=-1; double off=0, expected=0; bool running=false; int64_t nextTick=0;
 template<class Send> void stop(Send send){if(active>=0)send(false,active,0,0);active=-1;running=false;repeatLeft=0;}
 template<class Read,class Send> void process(double ppq,double qps,int samples,bool play,int len,int direction,double rate,int swing,int root,int oct,int scale,int human,int ratchet,bool legato,Read read,Send send,std::mt19937& rng){
  if(!play||!std::isfinite(ppq)||qps<=0||samples<=0){stop(send);return;}
  const double end=ppq+qps*samples;
  if(!running||std::abs(ppq-expected)>std::max(qps*3,1e-5)){stop(send);nextTick=int64_t(std::floor(ppq/rate));while(start(nextTick,rate,swing)<ppq-qps*.5)++nextTick;running=true;}
  auto sample=[&](double t){return std::clamp(int(std::llround((t-ppq)/qps)),0,samples-1);};
  auto release=[&](double t){if(active>=0){send(false,active,0,sample(t));active=-1;}};
  // No future note-on queue; ratchet subdivisions use a persistent pending step.
  while(true){double t=start(nextTick,rate,swing);double hit=repeatLeft>0?repeatTime:1e100; if(hit<t) t=hit;
   if(active>=0&&off<=t&&off<end){release(off);continue;}
   if(t>=end)break;
   if(hit<=start(nextTick,rate,swing)&&repeatLeft>0){if(hit>=ppq-qps*.5){release(hit);send(true,repeatNote,repeatVel,sample(hit));active=repeatNote;off=hit+repeatGate;}repeatTime+=repeatSpacing;--repeatLeft;continue;}
   const auto tick=nextTick++;repeatLeft=0;Step s=read(index(tick,len,direction));
   if(!s.on||int(rng()%100)>=s.chance)continue;
   int n=note(root,oct,s.pitch,scale); int v=std::clamp(s.velocity+int(rng()%unsigned(1+2*human))-human,1,127);
   int r=std::clamp(ratchet,1,4);double span=start(tick+1,rate,swing)-t;double spacing=span/r;
   if(active>=0){if(legato&&active!=n){send(true,n,v,sample(t));send(false,active,0,sample(t));active=n;}else{release(t);send(true,n,v,sample(t));active=n;}}else{send(true,n,v,sample(t));active=n;}
   off=t+(s.slide&&legato&&r==1?span+qps:spacing*std::clamp(s.gate/100.0,.01,1.0));
   if(r>1){repeatLeft=r-1;repeatTime=t+spacing;repeatSpacing=spacing;repeatGate=spacing*std::clamp(s.gate/100.0,.01,1.0);repeatNote=n;repeatVel=v;}
  }
  expected=end;
 }
 void clearPending(){repeatLeft=0;}
 private: int repeatLeft=0,repeatNote=0,repeatVel=100;double repeatTime=0,repeatSpacing=0,repeatGate=0;
};
}
