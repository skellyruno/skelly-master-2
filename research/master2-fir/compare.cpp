#include <FinalTruePeak.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
int main(){for(double rate:{44100.,48000.,96000.,192000.}){
 constexpr size_t n=262144; std::vector<float> a(n),b(n),l(n),r(n);std::uint32_t rng=12031;
 for(size_t i=0;i<n;++i){rng=rng*1664525u+1013904223u;a[i]=float((rng>>8)/16777216.0*1.8-.9);b[i]=.83f*std::sin(i*.229f);}
 std::array<double,5> times{};std::uint64_t hash=1469598103934665603ull;
 for(size_t rep=0;rep<times.size();++rep){l=a;r=b;masterlab::FinalTruePeak limiter;masterlab::FinalTruePeakSettings s;s.enabled=true;s.driveDb=9;limiter.settings(s);limiter.prepare(rate);
 auto start=std::chrono::steady_clock::now();for(size_t offset=0;offset<n;offset+=64)limiter.process(l.data()+offset,r.data()+offset,64);auto stop=std::chrono::steady_clock::now();times[rep]=std::chrono::duration<double,std::nano>(stop-start).count()/n;
 if(rep==0)for(size_t i=0;i<n;++i)for(float x:{l[i],r[i]}){std::uint32_t bits;std::memcpy(&bits,&x,4);hash=(hash^bits)*1099511628211ull;}}
 std::sort(times.begin(),times.end());std::printf("%.0f,%.3f,%016llx\n",rate,times[2],static_cast<unsigned long long>(hash));}}
