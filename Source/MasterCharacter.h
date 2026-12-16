#pragma once
#include "LoudnessMeter.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>
namespace masterlab {
// Worker/offline only; descriptive measurements, not processor identification.
struct MasterCharacter { bool valid=false; double seconds=0; float lufs=-120,crestDb=0,sidePercent=0,spreadDb=0,peak=0; };
class MasterCharacterMeter {
 LoudnessMeter loudness; double rate=48000,energy=0,side=0,windowEnergy=0; size_t count=0,windowCount=0,windowSize=19200;float peak=0;bool finite=true;std::vector<float> levels;
public:
 void prepare(double sr,double seconds){rate=sr;energy=side=windowEnergy=0;count=windowCount=0;peak=0;finite=std::isfinite(sr)&&sr>=8000&&sr<=384000&&std::isfinite(seconds);levels.clear();if(!finite)return;windowSize=static_cast<size_t>(std::ceil(sr*.4));levels.reserve(static_cast<size_t>(std::clamp(seconds,0.,60.)/.4)+2);loudness.prepare(sr);}
 void push(float l,float r){if(!finite)return;if(!std::isfinite(l)||!std::isfinite(r)){finite=false;return;}const double p=(static_cast<double>(l)*l+static_cast<double>(r)*r)*.5;const double s=(static_cast<double>(l)-r)*.5;energy+=p;side+=s*s;peak=std::max(peak,std::max(std::abs(l),std::abs(r)));++count;loudness.push(l,r);windowEnergy+=p;if(++windowCount==windowSize){levels.push_back(static_cast<float>(10*std::log10(std::max(1e-30,windowEnergy/windowCount))));windowCount=0;windowEnergy=0;}}
 MasterCharacter finish()const {MasterCharacter out;if(!finite||count<rate*3.99||energy<=1e-20||peak<=1e-5f||levels.empty())return out;out.seconds=count/rate;out.lufs=loudness.read().integrated;if(!std::isfinite(out.lufs)||out.lufs<=-70)return out;out.peak=peak;out.crestDb=static_cast<float>(20*std::log10(peak/std::sqrt(energy/count)));out.sidePercent=static_cast<float>(100*std::clamp(side/energy,0.,1.));auto v=levels;const float gate=std::max(-70.f,*std::max_element(v.begin(),v.end())-40.f);v.erase(std::remove_if(v.begin(),v.end(),[&](float x){return x<gate;}),v.end());if(v.size()<4)return out;std::sort(v.begin(),v.end());const auto q=[&](double t){double p=t*(v.size()-1);size_t i=static_cast<size_t>(p);return v[i]+(p-i)*(v[std::min(i+1,v.size()-1)]-v[i]);};out.spreadDb=static_cast<float>(q(.9)-q(.1));out.valid=std::isfinite(out.crestDb)&&std::isfinite(out.sidePercent)&&std::isfinite(out.spreadDb);return out;}
};
inline bool validMasterCharacter(const MasterCharacter& c) noexcept {return c.valid&&std::isfinite(c.seconds)&&c.seconds>=3.99&&std::isfinite(c.lufs)&&c.lufs>-70&&std::isfinite(c.crestDb)&&c.crestDb>=0&&std::isfinite(c.sidePercent)&&c.sidePercent>=0&&c.sidePercent<=100&&std::isfinite(c.spreadDb)&&c.spreadDb>=0&&std::isfinite(c.peak)&&c.peak>0;}
inline double characterDistance(const MasterCharacter& a,const MasterCharacter& b){if(!validMasterCharacter(a)||!validMasterCharacter(b))return std::numeric_limits<double>::infinity();auto sq=[](double x){return x*x;};return std::sqrt((sq((a.lufs-b.lufs)/3.)+sq((a.crestDb-b.crestDb)/3.)+sq((a.spreadDb-b.spreadDb)/3.)+sq((a.sidePercent-b.sidePercent)/10.))/4.);}
}
