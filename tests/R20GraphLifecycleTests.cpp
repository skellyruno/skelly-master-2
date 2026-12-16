#include "SerialGraph.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
static thread_local bool audit=false;
static thread_local size_t allocations=0;
void* operator new(std::size_t n){if(audit)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
using namespace masterlab;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
static void configure(SerialGraph& g,double rate,int quality){
 g.parameters(1200,6,1,-3,true,true);g.limiterParameters(3,80);
 DynamicsSettings d;d.enabled=true;d.threshold=-24;d.ratio=3;g.dynamicsSettings(d);
 HarmonicExciterSettings h;h.enabled=true;h.amount={.2f,.2f,.2f,.2f};g.harmonicExciterSettings(h);
 g.topology(false,{false,true,false,true,true,false});g.routing(0,false);g.prepare(rate,false,0,quality);
}
int main(){
 std::array<std::unique_ptr<SerialGraph>,4> instances;
 for(auto& g:instances)g=std::make_unique<SerialGraph>();
 std::array<float,1024> l{},r{},trace{},refL{},refR{},refT{};
 size_t frames=0;double worst=0;auto start=std::chrono::steady_clock::now();
 for(double rate:{44100.,48000.,96000.,192000.}){
  for(size_t i=0;i<instances.size();++i)configure(*instances[i],rate,static_cast<int>(1u<<i));
  for(int block=0;block<160;++block){int n=std::array<int,4>{1,64,257,1024}[block%4];
   for(auto& g:instances){for(int j=0;j<n;++j){l[j]=.2f*std::sin((frames+j)*.017);r[j]=.17f*std::cos((frames+j)*.023);}
    audit=true;g->topology((block/20)%2!=0,{false,true,false,true,true,false});g->routing((block/17)%2?719:0,false);if(block%31==0)g->reset();g->process(l.data(),r.data(),n,false,trace.data());audit=false;
    check(g->latency()==static_cast<int>(std::ceil(rate*.005))+FinalTruePeak::latencySamples+56,"quality PDC changed");
    for(int j=0;j<n;++j){check(std::isfinite(l[j])&&std::isfinite(r[j])&&std::isfinite(trace[j]),"nonfinite lifecycle output");worst=std::max(worst,std::abs(static_cast<double>(l[j])));}
   }frames+=n;
  }
  // Reset with a newly requested order must start from that order, not crossfade from a stale bank.
  auto& g=*instances[0];auto& fresh=*instances[1];configure(g,rate,1);configure(fresh,rate,1);
  g.routing(719,false);fresh.prepare(rate,false,719,1);g.reset();
  for(int block=0;block<32;++block){for(size_t j=0;j<l.size();++j){l[j]=refL[j]=.2f*std::sin((block*l.size()+j)*.13);r[j]=refR[j]=.1f*std::cos((block*l.size()+j)*.21);}
   audit=true;g.process(l.data(),r.data(),static_cast<int>(l.size()),false,trace.data());fresh.process(refL.data(),refR.data(),static_cast<int>(l.size()),false,refT.data());audit=false;
   check(l==refL&&r==refR&&trace==refT,"reset did not install requested graph order");
  }
 }
 check(allocations==0,"prepared multi-instance processing/reset allocated");
 std::cout<<"PASS four interleaved instances, four rates, variable blocks, reset/order/quality PDC, "<<frames*4<<" active frames; peak "<<worst<<", wall seconds "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
