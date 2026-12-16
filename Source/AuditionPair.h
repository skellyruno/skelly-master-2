#pragma once
#include "GraphConfiguration.h"
#include "LoudnessMeter.h"
#include "PreviewPeak.h"
#include <vector>
namespace masterlab {
struct AuditionPair {
 double rate=0;std::array<std::vector<float>,2> a,b;float lufsA=-120,lufsB=-120,gainA=1,gainB=1;bool valid=false;
};
// Offline only. Both branches start from the same graph reset and are aligned
// using reported latency, then the same held-out section is extracted.
template<class Cancel> AuditionPair buildAuditionPair(const std::vector<float>& left,const std::vector<float>& right,double rate,const std::array<float,parameterCount>& baseline,const std::array<float,parameterCount>& candidate,Cancel cancel,int exciterQuality=0){
 AuditionPair pair; if(!std::isfinite(rate)||rate<40000||rate>192000||left.size()!=right.size()||left.size()<static_cast<size_t>(rate*8)||left.size()>static_cast<size_t>(rate*16.01)||cancel())return pair;
 pair.rate=rate;const size_t start=left.size()/2,frames=std::min(left.size()-start,static_cast<size_t>(rate*4));
 auto render=[&](const auto& values,auto& out,float& lufs)->bool{
  SerialGraph graph;configureGraph(graph,[&](size_t k){return values[k];});graph.prepare(rate,values[6]>.5f,static_cast<int>(values[138]),exciterQuality);const size_t latency=graph.latency(),total=start+frames+latency;
  LoudnessMeter meter;meter.prepare(rate);for(auto& c:out)c.resize(frames);std::array<float,128> l{},r{},trace{};
  for(size_t offset=0;offset<total;offset+=128){if(cancel())return false;int n=static_cast<int>(std::min(size_t(128),total-offset));for(int i=0;i<n;++i){auto idx=offset+i;l[i]=idx<start+frames?left[idx]:0;r[i]=idx<start+frames?right[idx]:0;if(!std::isfinite(l[i])||!std::isfinite(r[i]))return false;}
   graph.process(l.data(),r.data(),n,values[6]>.5f,trace.data());for(int i=0;i<n;++i){size_t idx=offset+i;if(idx<start+latency||idx>=total)continue;if(!std::isfinite(l[i])||!std::isfinite(r[i]))return false;size_t k=idx-start-latency;out[0][k]=l[i];out[1][k]=r[i];meter.push(l[i],r[i]);}}
  lufs=meter.read().integrated;return std::isfinite(lufs)&&lufs>-70;
 };
 if(!render(baseline,pair.a,pair.lufsA)||!render(candidate,pair.b,pair.lufsB)||cancel()||std::abs(pair.lufsA-pair.lufsB)>24)return {};
 pair.gainA=std::pow(10.f,std::min(0.f,pair.lufsB-pair.lufsA)*.05f);pair.gainB=std::pow(10.f,std::min(0.f,pair.lufsA-pair.lufsB)*.05f);
 // Apply the same additional attenuation to both if either branch exceeds full scale.
 PreviewPeak pa,pb;for(size_t i=0;i<frames;++i){if(i%4096==0&&cancel())return {};pa.push(pair.a[0][i]*pair.gainA,pair.a[1][i]*pair.gainA);pb.push(pair.b[0][i]*pair.gainB,pair.b[1][i]*pair.gainB);}const double peak=std::max(pa.finish(),pb.finish());if(!std::isfinite(peak))return {};const float headroom=peak>.99?static_cast<float>(.99/peak):1.f;pair.gainA*=headroom;pair.gainB*=headroom;
 for(int c=0;c<2;++c)for(size_t i=0;i<frames;++i){pair.a[c][i]*=pair.gainA;pair.b[c][i]*=pair.gainB;}pair.valid=true;return pair;
}
}
