#pragma once
#include "BrainRules.h"
#include <complex>
#include <limits>
#include <vector>
namespace masterlab {
// Offline, worker-only Hann-window stereo energy measurement. A packed complex
// FFT preserves each channel's power, including opposite-polarity stereo.
class ReferenceTonalMeter {
 using Complex=std::complex<double>;
 size_t n=0,head=0,count=0,frames=0; double rate=48000;
 std::vector<Complex> ring,fft,roots;std::vector<double> window;std::vector<size_t> reverse;
 std::array<double,5> energy{};
 void frame(){
  for(size_t i=0;i<n;++i)fft[reverse[i]]=ring[(head+i)%n]*window[i];
  for(size_t len=2;len<=n;len*=2)for(size_t offset=0;offset<n;offset+=len)for(size_t k=0;k<len/2;++k){
   const auto a=fft[offset+k],b=fft[offset+k+len/2]*roots[k*n/len];fft[offset+k]=a+b;fft[offset+k+len/2]=a-b;}
  constexpr std::array<double,6> edges{20,80,250,2000,6000,20000};const double binWidth=rate/n;
  for(size_t i=1;i<n/2;++i){const double low=(i-.5)*binWidth,high=(i+.5)*binWidth,power=(std::norm(fft[i])+std::norm(fft[n-i]))*.5;
   for(size_t b=0;b<5;++b)energy[b]+=power*std::max(0.,std::min(high,edges[b+1])-std::max(low,edges[b]))/binWidth;}
  ++frames;
 }
public:
 void prepare(double sr){rate=sr;const auto order=std::clamp(static_cast<int>(std::ceil(std::log2(rate/6))),12,15);n=size_t{1}<<order;head=count=frames=0;energy={};
  ring.assign(n,{});fft.resize(n);roots.resize(n/2);window.resize(n);reverse.resize(n);
  for(size_t i=0;i<n;++i){size_t v=i,r=0;for(int b=0;b<order;++b){r=(r<<1)|(v&1);v>>=1;}reverse[i]=r;window[i]=.5-.5*std::cos(6.283185307179586*i/(n-1));}
  for(size_t i=0;i<n/2;++i){const double a=-6.283185307179586*i/n;roots[i]={std::cos(a),std::sin(a)};}
 }
 void push(float l,float r){if(!n)return;ring[head]={l,r};head=(head+1)%n;++count;if(count>=n&&(count-n)%(n/2)==0)frame();}
 std::array<double,5> power()const{return energy;}
 double error(const BrainReference& reference)const{
  if(!validBrainReference(reference)||frames<4)return std::numeric_limits<double>::infinity();
  double total=0;for(auto e:energy)total+=e;if(!std::isfinite(total)||total<1e-20)return std::numeric_limits<double>::infinity();
  double score=0;for(size_t i=0;i<5;++i){double d=10*std::log10(std::max(1e-5,energy[i]/total)/std::max(1e-5,reference.shares[i]));score+=d*d;}return std::sqrt(score/5);
 }
};
}
