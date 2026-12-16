#include "FinalTruePeak.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){
 for(double rate:{44100.,48000.,96000.,192000.}){
  masterlab::FinalTruePeak limiter; masterlab::FinalTruePeakSettings s;s.enabled=false;s.driveDb=18;limiter.settings(s);limiter.prepare(rate);
  std::array<float,4096> a{},b{},dryA{},dryB{};
  for(size_t i=0;i<a.size();++i){a[i]=dryA[i]=.7f*std::sin(i*.17f);b[i]=dryB[i]=.3f*std::cos(i*.31f);}
  a[15]=std::numeric_limits<float>::quiet_NaN();dryA[15]=0;
  b[33]=std::numeric_limits<float>::infinity();dryB[33]=0;
  for(size_t offset=0;offset<a.size();){const int n=static_cast<int>(std::min<size_t>(1+offset%113,a.size()-offset));limiter.process(a.data()+offset,b.data()+offset,n);offset+=n;}
  constexpr size_t delay=masterlab::FinalTruePeak::latencySamples;
  for(size_t i=0;i<a.size();++i){require(a[i]==(i<delay?0:dryA[i-delay]),"bypass left changed");require(b[i]==(i<delay?0:dryB[i-delay]),"bypass right changed");}
 }
 skellcore_candidate::MirroredHistory<float,25,2> history;std::array<std::array<float,25>,2> reference{};std::array<double,25> k{};
 for(size_t i=0;i<25;++i)k[i]=std::sin(i*.4);
 for(int n=0;n<10000;++n){std::array<float,2> x{float(std::sin(n*.57)),float(std::cos(n*.71))};history.push(x);
  for(int c=0;c<2;++c){for(int i=24;i>0;--i)reference[c][i]=reference[c][i-1];reference[c][0]=x[c];double d=0;for(int i=0;i<25;++i)d+=k[i]*reference[c][i];require(d==history.dot(c,k),"FIR history dot mismatch");}}
 std::cout<<"PASS: 4 rates, +18 dB bypass remains unity, invalid inputs become zero, 20,000 exact FIR dot products\n";
}
