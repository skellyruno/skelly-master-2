#pragma once
#include "../LoudnessMeter.h"
namespace masterlab::research {
// Audio-thread owned. Call with latency-aligned dry and processed samples.
// Measurement is audition-only; never changes a saved preset. Caller suppresses
// audition for offline render and host bypass. No allocation after prepare.
class RealtimeAB {
 LoudnessMeter a,b;double rate=48000;size_t elapsed=0,interval=4800;int mode=0;
 float dryWeight=0,wetWeight=1,targetA=1,targetB=1,step=.001f;bool matched=false;
public:
 void prepare(double sr){rate=std::isfinite(sr)&&sr>=8000&&sr<=384000?sr:48000;a.prepare(rate);b.prepare(rate);interval=static_cast<size_t>(rate*.1);step=static_cast<float>(1/(rate*.02));reset();}
 void reset()noexcept{a.reset();b.reset();elapsed=0;mode=0;dryWeight=0;wetWeight=1;targetA=targetB=1;matched=false;}
 bool ready()const noexcept{return matched;}
 void process(float* l,float* r,const float* dl,const float* dr,int count,int requested,bool forceWet=false)noexcept{
  if(forceWet){if(mode||dryWeight!=0||wetWeight!=1)reset();return;}
  requested=std::clamp(requested,0,2);
  if(requested&&mode==0){a.reset();b.reset();elapsed=0;targetA=targetB=1;matched=false;}
  mode=requested;
  if(!mode&&dryWeight==0&&wetWeight==1)return;
  for(int i=0;i<count;++i){
   if(mode){a.push(dl[i],dr[i]);b.push(l[i],r[i]);if(++elapsed%interval==0&&elapsed>=static_cast<size_t>(rate*3)){
    const float al=a.read().integrated,bl=b.read().integrated;matched=al>-70&&bl>-70&&std::abs(al-bl)<=24;
    targetA=matched?std::pow(10.f,std::min(0.f,bl-al)*.05f):1.f;targetB=matched?std::pow(10.f,std::min(0.f,al-bl)*.05f):1.f;
   }}
   // Until sufficient aligned material is measured, audition is uncorrected.
   const float ta=mode==1?targetA:0.f,tb=mode==2?targetB:mode==1?0.f:1.f;
   // Interpolate both weights by the same fraction; their sum stays <= 1.
   const float distance=std::max(std::abs(ta-dryWeight),std::abs(tb-wetWeight));
   if(distance<=step){dryWeight=ta;wetWeight=tb;}else{float f=step/distance;dryWeight+=f*(ta-dryWeight);wetWeight+=f*(tb-wetWeight);}
   if(dryWeight!=0||wetWeight!=1){l[i]=dryWeight*dl[i]+wetWeight*l[i];r[i]=dryWeight*dr[i]+wetWeight*r[i];}
  }
 }
};
}
