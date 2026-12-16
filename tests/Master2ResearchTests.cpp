#include "Shared/MultibandCompressor.h"
#include "Shared/MasteringComparison.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace masterlab::research;
void check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s\n",label);std::abort();}}
int main(){constexpr double pi=3.141592653589793;for(double sr:{44100.,48000.,96000.,192000.}){
 MultibandCompressor m;m.prepare(sr);int n=int(sr*.25),d=m.latency();std::vector<float> l(n),r(n);for(int i=0;i<n;++i){l[i]=.4f*std::sin(2*pi*90*i/sr)+.1f*std::sin(2*pi*6000*i/sr);r[i]=-.5f*l[i];}auto a=l,b=r;for(int i=0;i<n;i+=73)m.process(l.data()+i,r.data()+i,std::min(73,n-i));for(int i=0;i<n;++i){check(l[i]==(i<d?0:a[i-d]),"exact unity reconstruction");check(r[i]==(i<d?0:b[i-d]),"stereo unity");}
 std::array<BandDynamics,3> cfg{};cfg[0]={-24,4,1,80,3,0};m.settings(cfg);m.reset();l=a;r=b;m.process(l.data(),r.data(),n);double lo=0,hi=0,alo=0,ahi=0;for(int i=n/2;i<n;++i){check(std::isfinite(l[i])&&std::abs(r[i]+.5f*l[i])<1e-6,"linked stereo finite");lo+=l[i]*std::sin(2*pi*90*(i-d)/sr);hi+=l[i]*std::sin(2*pi*6000*(i-d)/sr);alo+=a[i-d]*std::sin(2*pi*90*(i-d)/sr);ahi+=a[i-d]*std::sin(2*pi*6000*(i-d)/sr);}check(std::abs(lo/alo)<.65,"low band attenuation");check(std::abs(hi/ahi)>.9&&std::abs(hi/ahi)<1.1,"high band isolation");auto continuous=l;m.reset();l=a;r=b;for(int i=0;i<n;i+=127)m.process(l.data()+i,r.data()+i,std::min(127,n-i));check(l==continuous,"block invariance");std::printf("%.0f Hz latency=%d low=%.3f high=%.3f\n",sr,d,lo/alo,hi/ahi);
 }
 std::vector<float> a(96000),b(96000);for(size_t i=0;i<a.size();++i){a[i]=.1f*std::sin(2*pi*997*i/48000);b[i]=a[i]*2;}auto ab=compare(a.data(),a.data(),b.data(),b.data(),a.size(),48000);check(ab.valid&&std::abs(ab.bGainDb+6.0206)<.02,"loudness match");std::printf("AB %.3f / %.3f LUFS, matched %.3f / %.3f\n",ab.aLufs,ab.bLufs,ab.aMatched,ab.bMatched);std::fill(b.begin(),b.end(),0);check(!compare(a.data(),a.data(),b.data(),b.data(),a.size(),48000).valid,"silence rejected");auto t=matchTone({1,2,3,4,5},{2,4,6,8,10});check(t.valid&&t.correctionDb==std::array<float,5>{},"level-independent reference");t=matchTone({10,1,1,1,1},{1,1,1,1,10});check(t.valid&&t.correctionDb[0]==-3&&t.correctionDb[4]==3,"bounded reference corrections");
}
