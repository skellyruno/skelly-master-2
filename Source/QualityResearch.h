#pragma once
#include "HarmonicOversampler.h"
namespace masterlab::research {
// Dedicated experimental integer-delay interpolator. Select even decimation
// phase: a 65-tap symmetric pair has group delay 64 high-rate / 32 base-rate
// samples. The legacy odd-phase processor is intentionally not changed.
class Aligned2x {
 std::array<double,65> kernel_{};
 skellcore_candidate::MirroredHistory<float,65,1> up_,down_;
public:
 Aligned2x()noexcept{constexpr double pi=3.14159265358979323846;double sum=0;for(int n=0;n<65;++n){int k=n-32;double v=(k==0?.46:std::sin(2*pi*.23*k)/(pi*k))*(.42-.5*std::cos(2*pi*n/64)+.08*std::cos(4*pi*n/64));kernel_[static_cast<size_t>(n)]=v;sum+=v;}for(auto& c:kernel_)c/=sum;}
 void reset()noexcept{up_.reset();down_.reset();}
 template<class Shape>float tick(float x,Shape&& shape)noexcept{float output=0;for(int sub=0;sub<2;++sub){up_.push({sub==0?2*x:0.f});float y=shape(static_cast<float>(up_.dotZeroStuffed2x(0,kernel_,static_cast<unsigned>(sub))));down_.push({std::isfinite(y)?std::clamp(y,-32.f,32.f):0.f});if(sub==0)output=static_cast<float>(down_.dot(0,kernel_));}return output;}
};
// Prepared, fixed quality per instance. Not attached to a host parameter or shipping graph.
class FixedQualityShaper {
 Aligned2x a_,b_,c_;
 std::array<float,57> delay_{};size_t head_=0;int factor_=1;
public:
 static constexpr int latencySamples=56;
 bool prepare(int factor) noexcept {if(factor!=1&&factor!=2&&factor!=4&&factor!=8)return false;factor_=factor;reset();return true;}
 int factor()const noexcept{return factor_;}
 void reset()noexcept{a_.reset();b_.reset();c_.reset();delay_={};head_=0;}
 template<class Shape>float tick(float x,Shape&& shape)noexcept{
  x=std::isfinite(x)?std::clamp(x,-16.f,16.f):0.f;float y;int delay;
  switch(factor_){case 2:y=a_.tick(x,shape);delay=24;break;case 4:y=a_.tick(x,[&](float s){return b_.tick(s,shape);});delay=8;break;case 8:y=a_.tick(x,[&](float s){return b_.tick(s,[&](float v){return c_.tick(v,shape);});});delay=0;break;default:y=shape(x);delay=56;break;}
  y=std::isfinite(y)?std::clamp(y,-32.f,32.f):0.f;delay_[head_]=y;const auto read=(head_+delay_.size()-static_cast<size_t>(delay))%delay_.size();head_=(head_+1)%delay_.size();return delay_[read];
 }
};
}
