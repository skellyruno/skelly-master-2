#include "Shared/MirroredHistory.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
int main(){
 skellcore_candidate::MirroredHistory<float,25,2> history;
 std::array<std::array<float,25>,2> reference{};
 std::array<double,25> kernel{};
 for(std::size_t i=0;i<25;++i)kernel[i]=std::sin(i*.4);
 for(int n=0;n<10000;++n){
  if(n==5000){history.reset();reference={};}
  const std::array<float,2> x{float(std::sin(n*.57)),float(std::cos(n*.71))};
  history.push(x);
  for(std::size_t c=0;c<2;++c){
   for(int i=24;i>0;--i)reference[c][i]=reference[c][i-1];
   reference[c][0]=x[c];
   double expected=0.;
   for(std::size_t i=0;i<25;++i)expected+=kernel[i]*reference[c][i];
   if(expected!=history.dot(c,kernel))throw std::runtime_error("FIR dot mismatch");
  }
 }
 std::cout<<"PASS: 20,000 exact FIR dots including reset\n";
}
