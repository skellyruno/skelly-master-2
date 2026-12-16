#pragma once
#include "AnalogColor.h"
#include "QualityResearch.h"
#include "Shared/MasterClipper.h"
namespace masterlab::research {
// Experimental stereo oversampling of the wet residual. Keep the original
// dry signal delay-only, and advance both channels' nonlinear state together.
using StereoFrame=std::array<float,2>;
class StereoAligned2x {
 std::array<double,65> kernel_{};
 skellcore_candidate::MirroredHistory<float,65,2> up_,down_;
public:
 StereoAligned2x() noexcept {constexpr double pi=3.14159265358979323846;double sum=0;for(int n=0;n<65;++n){int k=n-32;double v=(k==0?.46:std::sin(2*pi*.23*k)/(pi*k))*(.42-.5*std::cos(2*pi*n/64)+.08*std::cos(4*pi*n/64));kernel_[n]=v;sum+=v;}for(auto& c:kernel_)c/=sum;}
 void reset() noexcept {up_.reset();down_.reset();}
 template<class Render> StereoFrame tick(StereoFrame x,Render&& render) noexcept {
  StereoFrame out{};
  for(unsigned phase=0;phase<2;++phase){up_.push(phase?StereoFrame{}:StereoFrame{2*x[0],2*x[1]});StereoFrame u{};for(size_t c=0;c<2;++c)u[c]=static_cast<float>(up_.dotZeroStuffed2x(c,kernel_,phase));auto y=render(u);for(auto& v:y)v=std::isfinite(v)?std::clamp(v,-32.f,32.f):0.f;down_.push(y);if(!phase)for(size_t c=0;c<2;++c)out[c]=static_cast<float>(down_.dot(c,kernel_));}
  return out;
 }
};
class StereoResidualQuality {
 StereoAligned2x a_,b_,c_;
 std::array<StereoFrame,57> dry_{},wet_{};
 size_t pos_=0;int factor_=1;
public:
 static constexpr int latencySamples=56;
 bool prepare(int q) noexcept {if(q!=1&&q!=2&&q!=4&&q!=8)return false;factor_=q;reset();return true;}
 void reset() noexcept {a_.reset();b_.reset();c_.reset();dry_={};wet_={};pos_=0;}
 template<class Process> StereoFrame tick(StereoFrame x,Process&& process) noexcept {
  for(auto& v:x)v=std::isfinite(v)?std::clamp(v,-16.f,16.f):0.f;
  auto residual=[&](StereoFrame in){auto out=process(in);for(size_t c=0;c<2;++c){out[c]-=in[c];if(!std::isfinite(out[c]))out[c]=0;}return out;};
  StereoFrame w{};size_t padding=56;
  if(factor_==2){w=a_.tick(x,residual);padding=24;}else if(factor_==4){w=a_.tick(x,[&](StereoFrame u){return b_.tick(u,residual);});padding=8;}else if(factor_==8){w=a_.tick(x,[&](StereoFrame u){return b_.tick(u,[&](StereoFrame v){return c_.tick(v,residual);});});padding=0;}else w=residual(x);
  dry_[pos_]=x;wet_[pos_]=w;auto y=dry_[(pos_+1)%57];const auto& delta=wet_[(pos_+57-padding)%57];for(size_t c=0;c<2;++c)y[c]+=delta[c];pos_=(pos_+1)%57;return y;
 }
};
class PreparedAnalogResearch {
 AnalogColor analog_;StereoResidualQuality quality_;
public:
 bool prepare(double rate,int q) noexcept {if(!std::isfinite(rate)||rate<8000||rate>384000||q<1||rate*q>384000||!quality_.prepare(q))return false;analog_.prepare(rate*q);return true;}
 void settings(AnalogColorSettings s) noexcept {analog_.settings(s);}
 void reset() noexcept {analog_.reset();quality_.reset();}
 StereoFrame tick(StereoFrame x) noexcept {return quality_.tick(x,[&](StereoFrame v){analog_.process(&v[0],&v[1],1);return v;});}
};
class PreparedClipResearch {
 StereoResidualQuality quality_;float ceiling_=1,drive_=1,knee_=.1f;
public:
 bool prepare(int q) noexcept{return quality_.prepare(q);}
 void reset() noexcept{quality_.reset();}
 void settings(float ceiling,float drive,float knee) noexcept {ceiling_=std::clamp(std::isfinite(ceiling)?ceiling:1.f,.01f,1.f);drive_=std::clamp(std::isfinite(drive)?drive:1.f,1.f,8.f);knee_=std::clamp(std::isfinite(knee)?knee:0.f,0.f,.5f);}
 StereoFrame tick(StereoFrame x) noexcept {return quality_.tick(x,[&](StereoFrame v){for(auto& s:v)s=MasterClipper::shape(s*drive_,ceiling_,knee_);return v;});}
};
}
