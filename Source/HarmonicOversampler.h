#pragma once
// Experimental fixed-rate 2x oversampler for nonlinear processors.
// 65-tap windowed-sinc reconstruction and anti-alias decimation, no heap allocations.
#include <array>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <utility>
#include "Shared/MirroredHistory.h"
namespace masterlab {
class HarmonicOversampler2x {
 public:
  static constexpr int taps=65;
  static constexpr int latencySamples=taps/2; // up+down group delay = 64 high-rate samples
 private:
  std::array<double,taps> kernel_{};
  skellcore_candidate::MirroredHistory<float,taps,1> up_,down_;
  static constexpr double pi_=3.1415926535897932384626433832795;
  float filter(const skellcore_candidate::MirroredHistory<float,taps,1>& history)const noexcept {
   return static_cast<float>(history.dot(0,kernel_));
  }
 public:
  HarmonicOversampler2x()noexcept {prepare();}
  void prepare()noexcept {
   // cutoff is 0.23 cycles per 2x sample (output Nyquist corresponds to 0.25).
   constexpr double cutoff=.23;
   double sum=0.;
   for(int n=0;n<taps;++n){const int i=n-(taps-1)/2;
    const double ideal=i==0?2*cutoff:std::sin(2*pi_*cutoff*i)/(pi_*i);
    const double window=.42-.5*std::cos(2*pi_*n/(taps-1))+.08*std::cos(4*pi_*n/(taps-1));
    kernel_[static_cast<size_t>(n)]=ideal*window;sum+=kernel_[static_cast<size_t>(n)];}
   for(auto& c:kernel_)c/=sum;
   reset();
  }
  void reset()noexcept {up_.reset();down_.reset();}
  template<class Nonlinear> float tick(float input,Nonlinear&& shape)noexcept {
   float output=0;
   for(int sub=0;sub<2;++sub){
    up_.push({sub==0?2.f*input:0.f});
    // Inserted zero samples are known structurally; preserve order of nonzero taps.
    const float interpolated=static_cast<float>(up_.dotZeroStuffed2x(0,kernel_,static_cast<unsigned>(sub)));
    const float shaped=shape(interpolated);
    down_.push({std::isfinite(shaped)?std::clamp(shaped,-32.f,32.f):0.f});
    if(sub==1)output=filter(down_);
   }
   return output;
  }
};
}
