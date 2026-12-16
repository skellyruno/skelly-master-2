#pragma once
#include "HarmonicExciter.h"
#include <memory>
namespace masterlab {
// Host-only optional double bank. No construction of FIR kernels, heap work,
// or PDC changes in the transition path. Offline previews remain single-bank.
class LiveExciterQuality {
 HarmonicExciter primary_;
 std::unique_ptr<HarmonicExciter> alternate_;
 HarmonicExciterSettings settings_{};
 bool alternateActive_=false;
 int warmSamples_=0,fadeSamples_=0,warmLeft_=0,fadeDone_=0;
 bool changing_=false;
 std::array<float,128> scratchL_{},scratchR_{};
 HarmonicExciter& active()noexcept{return alternateActive_?*alternate_:primary_;}
 const HarmonicExciter& active()const noexcept{return alternateActive_?*alternate_:primary_;}
 HarmonicExciter& standby()noexcept{return alternateActive_?primary_:*alternate_;}
public:
 void settings(HarmonicExciterSettings s)noexcept{settings_=s;primary_.settings(s);if(alternate_)alternate_->settings(s);}
 void prepare(double rate,int q=0,bool live=false){
  alternateActive_=false;changing_=false;warmLeft_=fadeDone_=0;
  primary_.settings(settings_);primary_.prepare(rate,q);
  if(live&&primary_.preparedQuality()){if(!alternate_)alternate_=std::make_unique<HarmonicExciter>();alternate_->settings(settings_);alternate_->prepare(rate,q);}else alternate_.reset();
  rate=std::isfinite(rate)&&rate>=8000&&rate<=384000?rate:48000;
  warmSamples_=std::max(128,static_cast<int>(std::ceil(rate*.10)));fadeSamples_=std::max(1,static_cast<int>(std::ceil(rate*.02)));
 }
 int preparedLatency()const noexcept{return active().preparedLatency();}
 int quality()const noexcept{return active().preparedQuality();}
 bool changing()const noexcept{return changing_;}
 HarmonicExciterReading reading()const noexcept{return active().reading();}
 bool request(int q)noexcept{
  if(!alternate_||changing_||q==quality()||!standby().retunePreparedQuality(q))return false;
  warmLeft_=warmSamples_;fadeDone_=0;changing_=true;return true;
 }
 void reset()noexcept{primary_.reset();if(alternate_)alternate_->reset();changing_=false;warmLeft_=fadeDone_=0;}
 void process(float* l,float* r,int count)noexcept{
  if(!l||!r||count<=0)return;
  if(!changing_){active().process(l,r,count);return;}
  int offset=0;
  while(offset<count){
   if(!changing_){active().process(l+offset,r+offset,count-offset);break;}
   int n=std::min({128,count-offset,warmLeft_?warmLeft_:fadeSamples_-fadeDone_});
   std::copy_n(l+offset,n,scratchL_.data());std::copy_n(r+offset,n,scratchR_.data());
   active().process(l+offset,r+offset,n);standby().process(scratchL_.data(),scratchR_.data(),n);
   if(warmLeft_)warmLeft_-=n;
   else{for(int i=0;i<n;++i){const float t=static_cast<float>(++fadeDone_)/static_cast<float>(fadeSamples_);l[offset+i]+=t*(scratchL_[static_cast<size_t>(i)]-l[offset+i]);r[offset+i]+=t*(scratchR_[static_cast<size_t>(i)]-r[offset+i]);}
    if(fadeDone_==fadeSamples_){alternateActive_=!alternateActive_;changing_=false;}}
   offset+=n;
  }
 }
};
}
