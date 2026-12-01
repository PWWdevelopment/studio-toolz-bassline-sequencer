#include "../Engine.h"
#include <cassert>
#include <vector>
#include <tuple>
#include <iostream>
int main(){using namespace st;std::mt19937 rng(42);Pattern p{};p[0]={0,100,50,100,true,false,true};auto g=generate(p,16,0,100,38,30,0,0,1,true,false,false,false,false,0,rng);assert(pack(g[0])==pack(p[0]));for(int i=4;i<16;i+=4)assert(!g[i].on);assert(index(3,3,2)==1);assert(note(5,-1,0,0)==29);assert(unpack(pack(p[0])).lock);Scheduler s;std::vector<std::tuple<bool,int,int>> events;auto read=[&](int i){return p[i];};auto send=[&](bool on,int n,int,int sample){events.emplace_back(on,n,sample);};s.process(0,.001,100,true,16,0,.25,50,5,-1,0,0,1,false,read,send,rng);assert(events.size()==1&&std::get<0>(events[0]));s.process(.1,.001,100,true,16,0,.25,50,5,-1,0,0,1,false,read,send,rng);assert(events.size()==2&&!std::get<0>(events[1]));s.process(0,.001,100,true,16,0,.25,50,5,-1,0,0,1,false,read,send,rng);assert(events.size()==3);s.stop(send);assert(events.size()==4);events.clear();s.process(0,.001,100,true,16,0,.25,50,5,-1,0,0,2,false,read,send,rng);s.process(.1,.001,100,true,16,0,.25,50,5,-1,0,0,2,false,read,send,rng);assert(events.size()==4);std::cout<<"Engine smoke tests passed\n";}
