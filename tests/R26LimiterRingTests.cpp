#include <iostream>
#include <chrono>
#include <random>
#include <cstring>
#include <numeric>
#include <limits>
#define masterlab baseline
#include "reference/DspR25.h"
#undef masterlab
#include "Dsp.h"
static void check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
template<class E> void configure(E& e,double sr,bool eq){e.prepare(sr);e.parameters(1000,2.4f,1.2f,-2.2f,eq,true);e.limiterParameters(7.f,140.f);for(size_t k=1;k<16;++k)e.setBand(k,static_cast<float>(40+600*k),k%2?.5f:-.8f,1.f);}
int main(int argc,char**){
 std::mt19937 random(2601);std::uniform_real_distribution<float> dist(-.8f,.8f);
 std::array<float,4097> l{},r{},a{},b{},g{},h{};
 size_t frames=0;
 for(double sr:{8000.,44100.,48000.,96000.,192000.,384000.}){baseline::Engine old;masterlab::Engine next;configure(old,sr,true);configure(next,sr,true);for(int i=0;i<500;++i){int n=std::array<int,8>{1,17,32,64,127,256,1024,4097}[i%8];if(i%61==0){old.reset();next.reset();}if(i%19==0){float d=static_cast<float>(i%24);old.limiterParameters(d,80);next.limiterParameters(d,80);}for(int k=0;k<n;++k){float v=dist(random);l[k]=a[k]=i%4==0?0.f:v;r[k]=b[k]=i%5==0?0.f:dist(random);}if(i%29==0)l[n/2]=a[n/2]=std::numeric_limits<float>::quiet_NaN();int stage=(i%3)+1;old.process(l.data(),r.data(),n,i%2!=0,g.data(),stage);next.process(a.data(),b.data(),n,i%2!=0,h.data(),stage);check(std::memcmp(l.data(),a.data(),n*sizeof(float))==0&&std::memcmp(r.data(),b.data(),n*sizeof(float))==0,"audio parity");if(stage&2)check(std::memcmp(g.data(),h.data(),n*sizeof(float))==0,"gain trace parity");frames+=n;}}
 std::cout<<"Bit-exact audio and gain trace: "<<frames<<" frames, six rates\n";
 if(argc<2)return 0;
 std::array<float,256> inputL{},inputR{},workL{},workR{};for(size_t i=0;i<inputL.size();++i){inputL[i]=dist(random);inputR[i]=dist(random);}
 volatile float sink=0;
 auto run=[&](auto& e,bool eq){configure(e,48000,eq);for(int k=0;k<500;++k){workL=inputL;workR=inputR;e.process(workL.data(),workR.data(),256,false,nullptr,eq?3:2);}auto t=std::chrono::steady_clock::now();for(int k=0;k<7000;++k){workL=inputL;workR=inputR;e.process(workL.data(),workR.data(),256,false,nullptr,eq?3:2);sink=sink+workL[k%256];}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();};
 for(bool eq:{false,true}){std::array<double,5> a{},b{};baseline::Engine old;masterlab::Engine next;for(size_t j=0;j<a.size();++j){if(j%2){b[j]=run(next,eq);a[j]=run(old,eq);}else{a[j]=run(old,eq);b[j]=run(next,eq);}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::cout<<(eq?"EQ + limiter":"limiter only")<<" median old "<<a[2]<<" ms new "<<b[2]<<" ms ratio "<<a[2]/b[2]<<" all old ";for(double x:a)std::cout<<x<<' ';std::cout<<" new ";for(double x:b)std::cout<<x<<' ';std::cout<<'\n';}
}
