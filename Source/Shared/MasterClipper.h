#pragma once
#include "../HarmonicOversampler4x.h"
namespace masterlab::research {
// Offline 4x nonlinear candidate. Reconstructed output is NOT a guaranteed ceiling;
// place an independent output limiter after it and account for 48 samples of delay.
class MasterClipper {
 std::array<HarmonicOversampler4x,2> oversampler;
 float ceiling=1,drive=1,knee=.1f;
public:
 static constexpr int latencySamples=HarmonicOversampler4x::latencySamples;
 void prepare() noexcept {for(auto& o:oversampler)o.prepare();}
 void reset() noexcept {for(auto& o:oversampler)o.reset();}
 void settings(float ceilingDb,float driveDb,float softKnee) noexcept {
  auto safe=[](float x,float fallback,float lo,float hi){return std::clamp(std::isfinite(x)?x:fallback,lo,hi);};
  ceiling=std::pow(10.f,safe(ceilingDb,-1,-12,0)/20);drive=std::pow(10.f,safe(driveDb,0,0,18)/20);knee=safe(softKnee,.1f,0,.5f);
 }
 static float shape(float x,float ceiling,float knee) noexcept {if(!std::isfinite(x))return 0;float a=std::abs(x),width=knee*ceiling,lo=ceiling-width,hi=ceiling+width,y;if(a<=lo)y=a;else if(width<=1e-9f||a>=hi)y=ceiling;else{float d=a-lo;y=lo+d-d*d/(4*width);}return std::copysign(y,x);}
 void process(float* l,float* r,int n) noexcept {if(!l||!r||n<=0)return;for(int i=0;i<n;++i)for(int c=0;c<2;++c){auto* x=c?r:l;float v=std::isfinite(x[i])?std::clamp(x[i],-32.f,32.f):0;x[i]=oversampler[c].tick(v,[&](float z){return shape(z*drive,ceiling,knee);});}}
};
}
