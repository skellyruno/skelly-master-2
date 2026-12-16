#pragma once
#include "ModularDsp.h"
namespace masterlab {
class DynamicEqualizerR2 {
 double rate=48000;DynamicEqSettings config;Slew bypass;
 std::array<std::array<Biquad,3>,2> detectors{},filters{};std::array<Envelope,3> envelopes{};std::array<Slew,3> blends{},gains{};std::array<float,3> activity{};
public:
 void settings(DynamicEqSettings c)noexcept{config=c;}
 void prepare(double sr){rate=sr;reset();}
 void reset()noexcept {detectors={};filters={};envelopes={};activity={};bypass.prepare(rate,config.enabled?1.f:0.f);for(size_t i=0;i<3;++i){blends[i].prepare(rate,config.bands[i].enabled?1.f:0.f);gains[i].prepare(rate,config.bands[i].gain);}}
 void process(float* left,float* right,int n)noexcept {
  if(!config.enabled&&bypass.value<1e-6f){bypass.value=0;activity={};return;}
  const double smooth=1-std::exp(-1/(rate*.005));
  // Fixed-size microblocks preserve detector/coefficient timing across host buffers.
  for(int sample=0;sample<n;++sample){const float l=clean(left[sample]),r=clean(right[sample]);float wetL=l,wetR=r;
   for(size_t i=0;i<3;++i){const auto& band=config.bands[i];
    Biquad target;target.configure(rate,band.frequency,0,band.q,FilterType::Notch);
    // Input minus notch is a band-pass detector; never summed with the audio signal.
    for(int c=0;c<2;++c){auto& d=detectors[c][i];d.b0+=smooth*(target.b0-d.b0);d.b1+=smooth*(target.b1-d.b1);d.b2+=smooth*(target.b2-d.b2);d.a1+=smooth*(target.a1-d.a1);d.a2+=smooth*(target.a2-d.a2);}
    const float dl=l-detectors[0][i].tick(l),dr=r-detectors[1][i].tick(r);
    const float detected=envelopes[i].tick(std::max(std::abs(dl),std::abs(dr)),rate,band.attack,band.release);
    const float amount=std::clamp((levelDb(detected)-band.threshold)/12.f,0.f,1.f);const float mix=blends[i].tick(band.enabled?1.f:0.f);
    activity[i]=band.range*amount*mix;const float gain=gains[i].tick(band.gain+band.range*amount);
    target.configure(rate,band.frequency,gain,band.q,FilterType::Bell);
    for(int c=0;c<2;++c){auto& f=filters[c][i];f.b0+=smooth*(target.b0-f.b0);f.b1+=smooth*(target.b1-f.b1);f.b2+=smooth*(target.b2-f.b2);f.a1+=smooth*(target.a1-f.a1);f.a2+=smooth*(target.a2-f.a2);}
    const float filteredL=filters[0][i].tick(wetL),filteredR=filters[1][i].tick(wetR);wetL+=mix*(filteredL-wetL);wetR+=mix*(filteredR-wetR);
   }
   const float mix=bypass.tick(config.enabled?1.f:0.f);left[sample]=clean(l+mix*(wetL-l));right[sample]=clean(r+mix*(wetR-r));
  }
 }
 std::array<float,3> read()const noexcept {auto out=activity;for(auto& x:out)x*=bypass.value;return out;}
 void coefficients(std::array<Biquad,3>& out)const noexcept {out=filters[0];}
 std::array<float,3> bandBlends()const noexcept {std::array<float,3> out{};for(size_t i=0;i<3;++i)out[i]=blends[i].value*bypass.value;return out;}
};
}
