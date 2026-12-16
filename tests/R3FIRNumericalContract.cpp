#include "Shared/MirroredHistory.h"
#include <array>
#include <cmath>
#include <limits>
#include <cstdio>
#include <stdexcept>
int main(){
 skellcore_candidate::MirroredHistory<float,25,2> history;
 std::array<std::array<float,25>,2> reference{};
 std::array<double,25> kernel{};for(std::size_t i=0;i<25;++i)kernel[i]=std::sin(i*.4);
 double worst=0;unsigned unequal=0;
 for(int n=0;n<10000;++n){
  if(n==5000){history.reset();reference={};}
  for(unsigned phase=0;phase<2;++phase){
   const std::array<float,2> x{phase?0.f:float(std::sin(n*.57)),phase?0.f:float(std::cos(n*.71))};history.push(x);
   for(std::size_t c=0;c<2;++c){
    for(int i=24;i>0;--i)reference[c][i]=reference[c][i-1];reference[c][0]=x[c];
    long double sum=0,absolute=0;for(std::size_t i=0;i<25;++i){if(history.newestFirst(c)[i]!=reference[c][i]||((i&1u)!=phase&&reference[c][i]!=0))throw std::runtime_error("history/structural zero mismatch");const long double product=static_cast<long double>(kernel[i])*reference[c][i];sum+=product;absolute+=std::abs(product);}
    const double full=history.dot(c,kernel),fast=history.dotZeroStuffed2x(c,kernel,phase);
    const long double eps=std::numeric_limits<double>::epsilon(),gamma=50*eps/(1-50*eps),bound=gamma*absolute;
    if(!std::isfinite(full)||!std::isfinite(fast)||std::abs(full-sum)>bound||std::abs(fast-sum)>bound)throw std::runtime_error("FIR forward error bound exceeded");
#ifdef SKELL_STRICT_FIR
    if(full!=fast)throw std::runtime_error("noncontracted parity mismatch");
#endif
    if(full!=fast)++unequal;worst=std::max(worst,std::abs(full-fast));
   }
  }
 }
 std::printf("40000 independent reference comparisons, unequal=%u max difference=%.17g\n",unequal,worst);
}
