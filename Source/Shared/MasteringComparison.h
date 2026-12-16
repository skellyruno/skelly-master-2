#pragma once
#include "../LoudnessMeter.h"
namespace masterlab::research {
// Non-realtime: independently measured aligned excerpts. Never boosts A or B.
struct Comparison {bool valid=false;float aLufs=-120,bLufs=-120,aGainDb=0,bGainDb=0,aMatched=-120,bMatched=-120;};
inline Comparison compare(const float* al,const float* ar,const float* bl,const float* br,size_t n,double rate) {
 Comparison out;if(!al||!ar||!bl||!br||!std::isfinite(rate)||rate<8000||rate>192000||n<rate*.4)return out;
 auto measure=[&](const float* l,const float* r,float gain){LoudnessMeter m;m.prepare(rate);for(size_t i=0;i<n;++i){if(!std::isfinite(l[i])||!std::isfinite(r[i]))return -120.f;m.push(l[i]*gain,r[i]*gain);}return m.read().integrated;};
 out.aLufs=measure(al,ar,1);out.bLufs=measure(bl,br,1);if(out.aLufs<=-70||out.bLufs<=-70)return out;
 float target=std::min(out.aLufs,out.bLufs);out.aGainDb=target-out.aLufs;out.bGainDb=target-out.bLufs;if(std::min(out.aGainDb,out.bGainDb)<-24)return out;
 out.aMatched=measure(al,ar,std::pow(10.f,out.aGainDb/20));out.bMatched=measure(bl,br,std::pow(10.f,out.bGainDb/20));out.valid=out.aMatched>-70&&out.bMatched>-70&&std::abs(out.aMatched-out.bMatched)<.15f;return out;
}
// Tonal matching: relative energy shape, independent of broadband level.
// Candidate gain moves only; actual EQ render must be independently verified.
struct ToneMatch {bool valid=false;std::array<float,5> correctionDb{};};
inline ToneMatch matchTone(std::array<double,5> source,std::array<double,5> reference,float strength=.5f) noexcept {
 ToneMatch out;double a=0,b=0;for(int i=0;i<5;++i){if(!std::isfinite(source[i])||!std::isfinite(reference[i])||source[i]<0||reference[i]<0)return out;a+=source[i];b+=reference[i];}if(!std::isfinite(a)||!std::isfinite(b)||a<=1e-20||b<=1e-20||!std::isfinite(strength))return out;
 for(int i=0;i<5;++i){double x=source[i]/a,y=reference[i]/b;if(x>1e-5&&y>1e-5)out.correctionDb[i]=std::clamp(float(10*std::log10(y/x))*std::clamp(strength,0.f,1.f),-3.f,3.f);}out.valid=true;return out;
}
}
