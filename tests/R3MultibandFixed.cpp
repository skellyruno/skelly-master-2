#include "Shared/MultibandCompressor.h"
#include <vector>
#include <chrono>
#include <cstdio>
using namespace masterlab::research;
int main(){for(double sr:{44100.,48000.,96000.,192000.}){int n=32768;std::vector<float>a(n),b(n),c,d;for(int i=0;i<n;++i){a[i]=.3f*std::sin(i*.023f)+.13f*std::cos(i*.4f);b[i]=-.4f*a[i];}for(int kind=0;kind<4;++kind){std::array<BandDynamics,3> cfg{};if(kind<3)cfg[kind]={-24,4,1,80,3,0};MultibandCompressor baseline,optimized;baseline.prepare(sr);baseline.settings(cfg);optimized.prepareFixed(sr,cfg);auto l=a,r=b;c=a;d=b;auto t=std::chrono::steady_clock::now();baseline.process(l.data(),r.data(),n);auto u=std::chrono::steady_clock::now();optimized.process(c.data(),d.data(),n);auto v=std::chrono::steady_clock::now();if(l!=c||r!=d){std::fprintf(stderr,"FAIL fixed parity %.0f %d\n",sr,kind);return 1;}auto orig=std::chrono::duration<double,std::nano>(u-t).count()/n,fast=std::chrono::duration<double,std::nano>(v-u).count()/n;std::printf("%.0f Hz case=%d %.2f -> %.2f ns/frame %.2fx exact\n",sr,kind,orig,fast,orig/fast);}}}
