#include "HarmonicOversampler.h"
#include "reference/HarmonicOversamplerBaseline.h"
#include "Shared/MasterClipper.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <vector>
#include <cstring>
void check(bool b,const char* s){if(!b){std::fprintf(stderr,"FAIL %s\n",s);std::abort();}}
int main(){using namespace masterlab;using namespace masterlab::research;
 HarmonicOversampler2x fresh;masterlab_reference::HarmonicOversampler2x baseline;
 auto shape=[](float v){return std::clamp(v,-.8f,.8f);};
 std::vector<float> input(65536);unsigned seed=71;for(float& x:input){seed=1664525u*seed+1013904223u;x=(float(seed>>8)/8388608.f-1.f)*1.7f;}
 for(int pass=0;pass<2;++pass){fresh.reset();baseline.reset();for(float x:input){auto a=fresh.tick(x,shape),b=baseline.tick(x,shape);check(std::memcmp(&a,&b,sizeof a)==0,"2x exact baseline parity");}}
 auto time=[&](auto& o){auto start=std::chrono::steady_clock::now();float checksum=0;for(int rep=0;rep<4;++rep){o.reset();for(float x:input)checksum+=o.tick(x,shape);}auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/(4*input.size());std::printf("%.2f ns/sample checksum %.7f\n",ns,checksum);};
 std::printf("baseline ");time(baseline);std::printf("mirrored ");time(fresh);
 MasterClipper clip;clip.prepare();clip.settings(0,0,0);constexpr double pi=3.141592653589793;constexpr int n=48000;std::vector<float> l(n),r(n),raw(n);for(int i=0;i<n;++i){l[i]=r[i]=1.7f*std::sin(2*pi*10000*i/48000);raw[i]=std::clamp(l[i],-1.f,1.f);}
 clip.process(l.data(),r.data(),n);auto magnitude=[&](const auto& v,double hz){double a=0,b=0;for(int i=24000;i<n;++i){double t=2*pi*hz*i/48000;a+=v[i]*std::cos(t);b+=v[i]*std::sin(t);}return std::hypot(a,b);};double orig=magnitude(raw,2000),improved=magnitude(l,2000);check(improved<orig*.25,"4x clipper alias reduction at 2kHz");check(magnitude(l,10000)>magnitude(raw,10000)*.8,"fundamental retained");for(int i=0;i<n;++i)check(std::isfinite(l[i])&&l[i]==r[i],"finite linked channels");std::printf("10kHz hard clip: 2kHz alias improvement %.2f dB\n",20*std::log10(orig/improved));
}
