#include "LiveExciterQuality.h"
#include <iostream>
#include <cstdlib>
#include <new>
static bool audit=false;static size_t allocs=0;
void* operator new(std::size_t n){if(audit)++allocs;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
using namespace masterlab;
static void check(bool b,const char* s){if(!b){std::cerr<<s<<'\n';std::exit(1);}}
int main(){
 for(double rate:{44100.,48000.,96000.,192000.}){
  LiveExciterQuality live;HarmonicExciterSettings h;live.settings(h);live.prepare(rate,1,true);
  std::array<float,128> l{},r{};std::array<float,56> dl{},dr{};size_t pos=0;int sample=0;
  for(int q:{2,4,8,1}){
   audit=true;check(live.request(q),"start transition");check(!live.request(0)&&!live.request(3)&&!live.request(q),"invalid/reentrant request");
   int elapsed=0;
   while(live.changing()){
    int n=std::array<int,4>{1,17,64,128}[elapsed%4];for(int j=0;j<n;++j){l[j]=.2f*std::sin((sample+j)*.17);r[j]=.3f*std::cos((sample+j)*.13);}
    auto x=l,y=r;live.process(l.data(),r.data(),n);
    for(int j=0;j<n;++j){check(std::abs(l[j]-dl[pos])<1e-7f&&std::abs(r[j]-dr[pos])<1e-7f,"transition dry alignment");dl[pos]=x[j];dr[pos]=y[j];pos=(pos+1)%56;}
    sample+=n;elapsed+=n;check(elapsed<rate*.13,"transition did not settle");check(live.preparedLatency()==56,"PDC changed");
   }check(live.quality()==q,"wrong final quality");audit=false;
  }
  h.enabled=true;h.amount={.7f,.7f,.7f,.7f};h.driveDb=12;live.settings(h);live.reset();
  HarmonicExciter fixed;fixed.settings(h);fixed.prepare(rate,8);
  audit=true;check(live.request(8),"active transition start");int elapsed=0;double error=0;int compared=0;
  while(elapsed<rate*.30){int n=128;for(int j=0;j<n;++j)l[j]=r[j]=.2f*std::sin((elapsed+j)*.03);auto x=l,y=r;live.process(l.data(),r.data(),n);fixed.process(x.data(),y.data(),n);for(int j=0;j<n;++j){check(std::isfinite(l[j])&&l[j]==r[j],"active transition finite stereo");if(elapsed>rate*.22){error=std::max(error,std::abs(double(l[j]-x[j])));++compared;}}elapsed+=n;}
  check(!live.changing()&&live.quality()==8&&compared>0&&error<1e-6,"active settled parity");audit=false;
  std::cout<<rate<<" Hz: dry alignment, 4 transitions, settled active parity "<<error<<'\n';
 }
 LiveExciterQuality legacy;legacy.prepare(48000,0,true);check(!legacy.request(2)&&legacy.preparedLatency()==0,"legacy must remain prepare-time");
 check(allocs==0,"processing allocated");std::cout<<"PASS no C++ heap allocations during switching\n";
}
