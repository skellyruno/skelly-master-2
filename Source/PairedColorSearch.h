#pragma once
#include "GraphConfiguration.h"
#include "ModuleParameters.h"
#include "PreviewPeak.h"
#include <vector>
#include <limits>
namespace masterlab::research {
// Offline paired-source research only. Unrelated songs do not identify a
// nonlinear transfer function. No host parameters or audio files are changed.
using ColorValues=std::array<float,parameterCount>;
using StereoExcerpt=std::array<std::vector<float>,2>;
inline bool validExcerpt(const StereoExcerpt& a,double rate)noexcept{
 if(!std::isfinite(rate)||rate<40000||rate>192000||a[0].size()!=a[1].size()||a[0].size()<rate*.5||a[0].size()>rate*16)return false;
 for(const auto& c:a)for(float v:c)if(!std::isfinite(v))return false;return true;
}
inline bool allowedColorIndex(size_t i)noexcept{return (i>=180&&i<=200)||i==201||i==202;}
inline std::vector<ColorValues> colorCandidates(const ColorValues& base){
 std::vector<ColorValues> out;out.reserve(10);
 for(int mode=0;mode<4;++mode)for(float drive:{3.f,9.f}){auto c=base;c[191]=c[192]=1;c[193]=static_cast<float>(mode);c[194]=drive;c[195]=c[196]=c[197]=0;c[198]=.65f;c[199]=0;c[200]=1;c[202]=.2f;out.push_back(c);}
 for(float amount:{.15f,.45f}){auto c=base;c[180]=c[181]=1;for(size_t k=182;k<=185;++k)c[k]=amount;c[186]=.45f;c[187]=.7f;c[188]=6;c[189]=.7f;c[190]=0;c[201]=.2f;out.push_back(c);}return out;
}
template<class Cancel> StereoExcerpt renderPairedColor(const StereoExcerpt& source,double rate,const ColorValues& values,Cancel cancel){
 if(!validExcerpt(source,rate)||cancel())return {};for(auto v:values)if(!std::isfinite(v))return {};
 SerialGraph graph;configureGraph(graph,[&](size_t k){return values[k];});graph.prepare(rate,values[6]>.5f,static_cast<int>(values[138]));
 const size_t frames=source[0].size(),latency=static_cast<size_t>(graph.latency());StereoExcerpt out;for(auto& c:out)c.resize(frames);std::array<float,128> l{},r{},trace{};
 for(size_t off=0;off<frames+latency;off+=128){if(cancel())return {};const int n=static_cast<int>(std::min(size_t(128),frames+latency-off));for(int i=0;i<n;++i){const auto idx=off+i;l[i]=idx<frames?source[0][idx]:0;r[i]=idx<frames?source[1][idx]:0;}graph.process(l.data(),r.data(),n,values[6]>.5f,trace.data());for(int i=0;i<n;++i){if(off+i<latency)continue;if(!std::isfinite(l[i])||!std::isfinite(r[i]))return {};out[0][off+i-latency]=l[i];out[1][off+i-latency]=r[i];}}
 return out;
}
struct ColorResidual {double error=std::numeric_limits<double>::infinity(),gain=1;};
inline ColorResidual pairedResidual(const StereoExcerpt& actual,const StereoExcerpt& target,double rate,double fixedGain=0){
 if(!validExcerpt(actual,rate)||!validExcerpt(target,rate)||actual[0].size()!=target[0].size())return {};
 // Skip only the first 50 ms of both aligned excerpts to avoid a reset artifact.
 const size_t skip=static_cast<size_t>(rate*.05);double xx=0,xy=0,yy=0;
 for(size_t c=0;c<2;++c)for(size_t i=skip;i<actual[c].size();++i){double x=actual[c][i],y=target[c][i];xx+=x*x;xy+=x*y;yy+=y*y;}
 if(xx<1e-12||yy<1e-12||xy<=0)return {};const double gain=fixedGain>0?fixedGain:std::clamp(xy/xx,.5,2.);double err=0;for(size_t c=0;c<2;++c)for(size_t i=skip;i<actual[c].size();++i){double d=gain*actual[c][i]-target[c][i];err+=d*d;}return {std::sqrt(err/yy),gain};
}
struct PairedColorResult {int winner=-1;size_t tested=0;double trainBefore=0,trainAfter=0,holdoutBefore=0,holdoutAfter=0,peak=0,comparisonGain=1;bool accepted=false;};
template<class Cancel> PairedColorResult searchPairedColor(const StereoExcerpt& training,const StereoExcerpt& trainingTarget,const StereoExcerpt& holdout,const StereoExcerpt& holdoutTarget,double rate,const ColorValues& baseline,const std::vector<ColorValues>& candidates,Cancel cancel){
 PairedColorResult result;if(candidates.empty()||candidates.size()>12||!validExcerpt(training,rate)||!validExcerpt(trainingTarget,rate)||training[0].size()!=trainingTarget[0].size()||cancel())return result;
 const auto base=renderPairedColor(training,rate,baseline,cancel);const auto baselineFit=pairedResidual(base,trainingTarget,rate);result.trainBefore=result.trainAfter=baselineFit.error;if(!std::isfinite(result.trainBefore))return result;
 for(size_t k=0;k<candidates.size();++k){if(cancel())return {};const auto& v=candidates[k];bool permitted=true;for(size_t i=0;i<v.size();++i)if(!std::isfinite(v[i])||(v[i]!=baseline[i]&&!allowedColorIndex(i)))permitted=false;if(!permitted)continue;auto audio=renderPairedColor(training,rate,v,cancel);++result.tested;const auto fit=pairedResidual(audio,trainingTarget,rate);if(fit.error+1e-7<result.trainAfter){result.trainAfter=fit.error;result.comparisonGain=fit.gain;result.winner=static_cast<int>(k);}}
 if(result.winner<0||cancel()||!validExcerpt(holdout,rate)||!validExcerpt(holdoutTarget,rate)||holdout[0].size()!=holdoutTarget[0].size())return result;
 const auto old=renderPairedColor(holdout,rate,baseline,cancel),candidate=renderPairedColor(holdout,rate,candidates[static_cast<size_t>(result.winner)],cancel);
 result.holdoutBefore=pairedResidual(old,holdoutTarget,rate,baselineFit.gain).error;const auto fit=pairedResidual(candidate,holdoutTarget,rate,result.comparisonGain);result.holdoutAfter=fit.error;
 if(cancel()||!std::isfinite(result.holdoutBefore)||!std::isfinite(result.holdoutAfter)||!validExcerpt(candidate,rate))return result;
 PreviewPeak peak;for(size_t i=0;i<candidate[0].size();++i){if(i%4096==0&&cancel())return {};peak.push(candidate[0][i],candidate[1][i]);}result.peak=peak.finish();
 result.accepted=result.holdoutBefore>.005&&result.holdoutAfter<result.holdoutBefore*.95&&result.peak<=1.;return result;
}
}
