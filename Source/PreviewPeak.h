#pragma once
#include "Shared/MirroredHistory.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <limits>
namespace masterlab {
// Independent offline reconstructed-peak estimate. Not a standards certification.
class PreviewPeak {
 static constexpr int taps=49,phases=8;std::array<std::array<double,taps>,phases> coefficients{};
 skellcore_candidate::MirroredHistory<float,taps,2> history;double peak_=0;bool valid_=true,finished_=false;
public:
 PreviewPeak(){constexpr double pi=3.14159265358979323846;for(int p=0;p<phases;++p){double sum=0;for(int n=0;n<taps;++n){double x=n-24.+p/8.;double v=(std::abs(x)<1e-12?1.:std::sin(pi*x)/(pi*x))*(.42-.5*std::cos(2*pi*n/(taps-1))+.08*std::cos(4*pi*n/(taps-1)));coefficients[p][n]=v;sum+=v;}for(auto& c:coefficients[p])c/=sum;}}
 void push(float l,float r)noexcept{if(finished_||!std::isfinite(l)||!std::isfinite(r)){valid_=false;return;}history.push({l,r});for(int c=0;c<2;++c)for(auto& k:coefficients)peak_=std::max(peak_,std::abs(history.dot(c,k)));}
 double finish()noexcept{if(!finished_){for(int i=0;i<24;++i)push(0,0);finished_=true;}return valid_?peak_:std::numeric_limits<double>::infinity();}
};
}
