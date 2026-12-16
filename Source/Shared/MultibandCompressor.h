#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
namespace masterlab::research {
// Offline qualification candidate: stereo-linked, complementary linear-phase FIR.
// Fixed latency per prepared rate. Settings are block-boundary, single audio-owner.
struct BandDynamics {float thresholdDb=-18,ratio=1,attackMs=20,releaseMs=150,kneeDb=6,makeupDb=0;};
class MultibandCompressor {
 static constexpr int maxTaps=4097;
 std::array<std::array<float,2*maxTaps>,2> history{};
 std::array<std::array<double,maxTaps>,2> kernel{};
 std::array<BandDynamics,3> settings_{};
 std::array<double,3> detector{},gainDb{},attack{},release{};
 int taps=1025,head=0;double rate=48000;bool ready=false,fixed=false;std::array<bool,3> active{true,true,true};
 static double finite(double x,double fallback,double lo,double hi) noexcept {return std::clamp(std::isfinite(x)?x:fallback,lo,hi);}
 static double clean(float x)noexcept{return finite(x,0,-64,64);}
public:
 void prepare(double sr,double lowHz=250,double highHz=3000) noexcept {
  rate=finite(sr,48000,8000,192000);taps=2*int(std::ceil(512*rate/48000))+1;
  lowHz=finite(lowHz,250,100,rate*.15);highHz=finite(highHz,3000,lowHz+100,rate*.45);
  constexpr double pi=3.14159265358979323846;
  for(int k=0;k<2;++k){double sum=0,fc=(k?highHz:lowHz)/rate;for(int i=0;i<taps;++i){int n=i-taps/2;double v=n?std::sin(2*pi*fc*n)/(pi*n):2*fc;v*=.42-.5*std::cos(2*pi*i/(taps-1))+.08*std::cos(4*pi*i/(taps-1));kernel[k][i]=v;sum+=v;}for(int i=0;i<taps;++i)kernel[k][i]/=sum;}
  fixed=false;settings(settings_);reset();ready=true;
 }
 void reset() noexcept {history={};detector={};gainDb={};head=0;}
 int latency()const noexcept{return taps/2;}
 // Fixed-configuration renderer: declare settings once; changing settings
 // switches back to the full detector path and resets the detector history.
 void prepareFixed(double sr,std::array<BandDynamics,3> s,double lowHz=250,double highHz=3000) noexcept {prepare(sr,lowHz,highHz);settings(s);fixed=true;for(int b=0;b<3;++b)active[b]=settings_[b].ratio!=1||settings_[b].makeupDb!=0;}
 void settings(std::array<BandDynamics,3> s) noexcept {if(fixed){fixed=false;active={true,true,true};detector={};gainDb={};}for(int b=0;b<3;++b){auto& x=s[b];x.thresholdDb=finite(x.thresholdDb,-18,-60,0);x.ratio=finite(x.ratio,1,1,20);x.attackMs=finite(x.attackMs,20,.1,200);x.releaseMs=finite(x.releaseMs,150,5,2000);x.kneeDb=finite(x.kneeDb,6,0,18);x.makeupDb=finite(x.makeupDb,0,-12,12);attack[b]=std::exp(-1/(rate*.001*x.attackMs));release[b]=std::exp(-1/(rate*.001*x.releaseMs));}settings_=s;}
 std::array<double,3> reductionDb() const noexcept {return {-gainDb[0]+settings_[0].makeupDb,-gainDb[1]+settings_[1].makeupDb,-gainDb[2]+settings_[2].makeupDb};}
 void process(float* l,float* r,int n) noexcept {if(!ready||!l||!r||n<=0)return;for(int i=0;i<n;++i){head=head?head-1:taps-1;std::array<std::array<double,3>,2> bands{};std::array<double,2> dry{};for(int c=0;c<2;++c){auto& h=history[c];h[head]=h[head+taps]=static_cast<float>(clean(c?r[i]:l[i]));const auto* p=h.data()+head;dry[c]=p[taps/2];double lo=0,hi=0;const bool needLo=!fixed||active[0]||active[1],needHi=!fixed||active[1]||active[2];if(needLo&&needHi){lo=kernel[0][taps/2]*dry[c];hi=kernel[1][taps/2]*dry[c];for(int j=0;j<taps/2;++j){double pair=double(p[j])+p[taps-1-j];lo+=kernel[0][j]*pair;hi+=kernel[1][j]*pair;}}else if(needLo||needHi){const auto& k=kernel[needLo?0:1];double v=k[taps/2]*dry[c];for(int j=0;j<taps/2;++j)v+=k[j]*(double(p[j])+p[taps-1-j]);if(needLo)lo=v;else hi=v;}bands[c]={lo,hi-lo,dry[c]-hi};}
  std::array<double,3> g{};for(int b=0;b<3;++b){if(fixed&&!active[b]){g[b]=1.;continue;}auto s=settings_[b];double peak=std::max(std::abs(bands[0][b]),std::abs(bands[1][b]));double a=peak>detector[b]?attack[b]:release[b];detector[b]=a*detector[b]+(1-a)*peak;double over=20*std::log10(std::max(1e-12,detector[b]))-s.thresholdDb,k=s.kneeDb;double amount=over>=k*.5?over:(k>0&&over>-k*.5?(over+k*.5)*(over+k*.5)/(2*k):0);double target=s.makeupDb-amount*(1-1/s.ratio);double coeff=target<gainDb[b]?attack[b]:release[b];gainDb[b]=coeff*gainDb[b]+(1-coeff)*target;g[b]=std::pow(10.,gainDb[b]/20.);}
  // Delta summation preserves exact delayed dry at unity, avoiding cancellation.
  for(int c=0;c<2;++c){double y=dry[c];for(int b=0;b<3;++b)y+=bands[c][b]*(g[b]-1);(c?r:l)[i]=static_cast<float>(y);}
 }}
};
}
