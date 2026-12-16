#include "SerialGraph.h"
#include "PreviewPeak.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <cstdlib>
#include <new>
static size_t allocations=0;
void* operator new(std::size_t n){++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
using namespace masterlab;
static void check(bool x,const char* msg){if(!x){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
static std::vector<float> run(double rate,int factor,int block,bool enabled,bool parallel,bool impulse=false){
 SerialGraph graph; HarmonicExciterSettings h;h.enabled=enabled;h.amount={.8f,.8f,.8f,.8f};h.even=1;h.odd=1;h.driveDb=9;graph.harmonicExciterSettings(h);
 graph.parameters(1000,0,1,-1,false,false);graph.topology(parallel,{false,false,false,true,false,false},{false,false,false,false,false,false});graph.prepare(rate,false,0,factor);
 const int n=8192;std::vector<float> l(n),r(n),t(block);
 for(int i=0;i<n;++i)l[i]=r[i]=impulse?(i==0?.2f:0.f):.2f*std::sin(6.283185307179586*997*i/rate);
 for(int i=0;i<n;i+=block)graph.process(l.data()+i,r.data()+i,std::min(block,n-i),false,t.data());
 for(int i=0;i<n;++i)check(std::isfinite(l[i])&&l[i]==r[i],"finite symmetric");
 if(impulse){auto k=std::max_element(l.begin(),l.end(),[](float a,float b){return std::abs(a)<std::abs(b);})-l.begin();check(k==graph.latency(),"reported graph delay");check(l[k]==.2f,"exact dry impulse amplitude");}
 return l;
}
static double amp(const std::vector<float>& x,double hz,double sr){double re=0,im=0;for(size_t i=x.size()/2;i<x.size();++i){double a=6.283185307179586*hz*i/sr;re+=x[i]*std::cos(a);im+=x[i]*std::sin(a);}return 4*std::hypot(re,im)/x.size();}
int main(){
 for(double sr:{44100.,48000.,96000.,192000.})for(bool parallel:{false,true}){
 auto legacy=run(sr,0,128,false,parallel,true);
 for(int q:{1,2,4,8}){auto bypass=run(sr,q,257,false,parallel,true);for(size_t i=56;i<bypass.size();++i)check(bypass[i]==legacy[i-56],"constant-delay bypass parity");auto a=run(sr,q,64,true,parallel),b=run(sr,q,257,true,parallel);check(a==b,"active block partition parity");}
 auto legacyWet=run(sr,0,128,true,parallel),alignedWet=run(sr,1,257,true,parallel);for(size_t i=56;i<alignedWet.size();++i)check(std::abs(alignedWet[i]-legacyWet[i-56])<1e-6f,"1x stationary legacy wet parity");
 std::cout<<sr<<" "<<(parallel?"parallel":"serial")<<" fixed quality graph parity passed\n";
 }
 constexpr double sr=48000;constexpr size_t n=48000;double baseAlias=0;
 for(int factor:{1,2,4,8}){research::FixedQualityShaper q;q.prepare(factor);std::vector<float>x(n);auto start=std::chrono::steady_clock::now();for(size_t i=0;i<n;++i)x[i]=q.tick(.8f*std::sin(6.283185307179586*10000*i/sr),[](float v){return v*v*v;});double ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/n;double alias=amp(x,18000,sr);if(factor==1)baseAlias=alias;else check(alias<baseAlias*.25,"alias reduction vs 1x");std::cout<<factor<<"x cubic 18kHz alias="<<alias<<" ratio="<<alias/baseAlias<<" ns/sample="<<ns<<'\n';}
 // Prepared active/bypassed exciter: keep fixed latency, do not allocate during toggles or reset.
 for(int factor:{1,2,4,8}){HarmonicExciter exciter;HarmonicExciterSettings h;h.enabled=false;h.amount={.7f,.7f,.7f,.7f};exciter.settings(h);exciter.prepare(sr,factor);std::array<float,128> l{},r{};const auto before=allocations;for(int block=0;block<160;++block){h.enabled=(block/20)%2!=0;h.driveDb=static_cast<float>(block%24);exciter.settings(h);for(size_t i=0;i<l.size();++i)l[i]=r[i]=.3f*std::sin((block*128+i)*.17);exciter.process(l.data(),r.data(),128);check(exciter.latencySamples()==56,"bypass retains fixed latency");for(float x:l)check(std::isfinite(x),"automation remains finite");if(block==80)exciter.reset();}check(before==allocations,"prepared processing/reset has no C++ heap allocation");}
 PreviewPeak p;p.push(NAN,0);check(std::isinf(p.finish()),"nonfinite peak fails closed");PreviewPeak valid;valid.push(.5f,.5f);auto peak=valid.finish();check(peak==valid.finish(),"peak finalization idempotent");
 std::cout<<"PASS R18 graph latency and active block parity, alias screening, peak safety\n";
}
