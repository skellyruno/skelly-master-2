#include "BrainPreview.h"
#include <limits>
#include <cstdlib>
#include <cstdio>
using namespace masterlab;
static void check(bool b,const char* s){if(!b){std::fprintf(stderr,"FAIL %s\n",s);std::abort();}}
int main(){
 BrainConfig c;c.hasBaseline=true;c.useLimiter=false;c.useDynamics=true;c.targetLufs=-20;
 auto& v=c.baseline;v[0]=1000;v[2]=1;v[3]=-1;v[53]=80;v[101]=-18;v[102]=2;v[103]=15;v[104]=150;v[105]=6;v[107]=1;v[109]=-36;v[223]=-1;v[224]=120;
 BrainFeatures f;f.rate=48000;f.seconds=1;std::vector<float> l(48000),r(48000);for(size_t i=0;i<l.size();++i)l[i]=r[i]=.5f*std::sin(6.283185307179586*1000*i/48000);
 BrainProposal p;p.valid=true;p.changes={{"gain",0.f}};auto before=renderBrainPreview(l,r,f.rate,v,[]{return false;});check(before.complete,"valid baseline");
 verifyBrainProposal(p,f,c,l,r,[]{return false;});check(p.previewVerified&&p.valid,"verification completes");check(p.changes.size()>1,"new preview settings recorded");auto applied=v;for(auto& ch:p.changes)for(size_t i=0;i<v.size();++i)if(parameterId(i)==ch.first)applied[i]=ch.second;
 auto actual=renderBrainPreview(l,r,f.rate,applied,[]{return false;});check(actual.complete&&std::abs(actual.lufs-p.previewLufs)<.001f,"applied proposal exactly matches preview");check(actual.lufs<before.lufs-5,"attenuation actually applied");
 std::vector<float> empty;check(!renderBrainPreview(l,empty,f.rate,v,[]{return false;}).complete,"mismatched channels rejected");check(!renderBrainPreview(l,r,0,v,[]{return false;}).complete,"bad rate rejected");r[42]=std::numeric_limits<float>::quiet_NaN();check(!renderBrainPreview(l,r,f.rate,v,[]{return false;}).complete,"nonfinite input rejected");std::printf("Preview/recall parity: %.3f -> %.3f LUFS, replay %.3f\n",before.lufs,p.previewLufs,actual.lufs);
}
