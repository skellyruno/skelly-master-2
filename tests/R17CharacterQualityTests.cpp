#include "BrainPreview.h"
#include "QualityResearch.h"
#include "ReferenceProfileIO.h"
#include "AuditionPair.h"
#include <iostream>
#include <cstdlib>
using namespace masterlab;
void check(bool b,const char* msg){if(!b){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
int main(){
 using research::FixedQualityShaper;FixedQualityShaper q; auto identity=[](float x){return x;};
 for(int factor:{1,2,4,8}){check(q.prepare(factor)&&q.factor()==factor,"quality selection");float max=0;int at=-1;double dc=0;
  for(int i=0;i<512;++i){float v=q.tick(i==0?1.f:0.f,identity);dc+=v;if(std::abs(v)>max){max=std::abs(v);at=i;}}
  std::cout<<factor<<"x impulse peak index="<<at<<" sum="<<dc<<'\n';check(at==56,"aligned quality impulse");check(std::abs(dc-1)<.005,"unity DC gain");
  q.reset();for(int i=0;i<300;++i)check(q.tick(i==7?NAN:0.f,identity)==0.f,"reset and invalid input sanitized");}
 check(!q.prepare(16)&&q.factor()==8,"unsupported factor rejected");
 PreviewPeak peak;double sampled=0;for(int i=0;i<4096;++i){float x=1.1f*std::sin(3.141592653589793*i*.5+3.141592653589793*.25);sampled=std::max(sampled,static_cast<double>(std::abs(x)));peak.push(x,x);}auto measured=peak.finish();std::cout<<"Peak sample "<<sampled<<" reconstructed "<<measured<<'\n';check(sampled<1&&measured>1.05,"detect intersample overs");
 constexpr double rate=48000;constexpr size_t n=8*48000;std::vector<float> l(n),r(n);ReferenceTonalMeter m;m.prepare(rate);
 for(size_t i=0;i<n;++i){double t=i/rate;float env=static_cast<int>(t/.4)%4==0?.95f:static_cast<int>(t/.4)%4==1?.28f:.55f;float mid=env*(.34f*std::sin(6.28318530718*110*t)+.21f*std::sin(6.28318530718*720*t)),side=env*.16f*std::sin(6.28318530718*(i<n/2?1530:1810)*t);l[i]=mid+side;r[i]=mid-side;m.push(l[i],r[i]);}
 BrainConfig cfg;cfg.referenceMatch=true;cfg.referenceCharacter=true;cfg.hasBaseline=true;auto& base=cfg.baseline;base[0]=1000;base[2]=1;base[3]=-1;base[53]=80;base[93]=140;base[94]=2500;base[136]=1;base[137]=8000;base[101]=-12;base[102]=1.3;base[103]=15;base[104]=150;base[105]=6;base[107]=1;base[109]=-36;base[223]=-1;base[224]=120;base[90]=base[91]=base[92]=1;base[147]=1;for(size_t k=0;k<4;++k)base[139+2*k]=1;
 BrainFeatures f;f.rate=rate;f.seconds=8;f.integrated=-18;f.peak=.7;f.rms=.2;f.energy=m.power();cfg.reference=makeBrainReference(f);
 auto candidates=characterCandidates(base,base,1);check(candidates.size()==11,"bounded candidate family");check(characterCandidates(base,base,0).empty(),"zero amount no candidates");for(const auto& c:candidates)for(size_t k=0;k<c.size();++k)if(c[k]!=base[k])check(allowedCharacterIndex(k),"allowed parameters only");
 auto target=candidates[5];auto t=renderBrainPreview(l,r,rate,target,[]{return false;},&cfg.reference,false);check(validMasterCharacter(t.character),"target profile");cfg.reference.character=t.character;auto serialized=encodeReferenceProfile(cfg.reference);auto loaded=decodeReferenceProfile(serialized);check(loaded.valid&&loaded.shares==cfg.reference.shares&&loaded.character.sidePercent==t.character.sidePercent,"descriptor profile roundtrip");check(!decodeReferenceProfile(serialized+"extra").valid&&!decodeReferenceProfile("SKELL_MASTER_PROFILE 99\n").valid&&!decodeReferenceProfile(std::string(4097,'x')).valid,"malformed profiles rejected");
 auto proposal=proposeMastering(f,cfg);check(proposal.valid,"character-only proposal even if tonal target similar");verifyBrainProposal(proposal,f,cfg,l,r,[]{return false;});std::cout<<"Character holdout "<<proposal.characterBefore<<" -> "<<proposal.characterAfter<<" candidates="<<proposal.characterCandidates<<" accepted="<<proposal.characterMatched<<'\n';for(auto& w:proposal.warnings)std::cout<<w<<'\n';check(proposal.valid&&proposal.previewVerified&&proposal.characterMatched,"integrated character qualification");
 auto applied=base;for(auto& c:proposal.changes){for(size_t k=0;k<base.size();++k)if(parameterId(k)==c.first){check(allowedCharacterIndex(k),"apply whitelist");applied[k]=c.second;}}auto replay=renderBrainPreview(l,r,rate,applied,[]{return false;},&cfg.reference,false,true);check(std::abs(characterDistance(replay.character,t.character)-proposal.characterAfter)<1e-5&&replay.reconstructedPeak<=1,"qualified parameter replay and peak");
 auto ab=buildAuditionPair(l,r,rate,base,applied,[]{return false;});check(ab.valid&&ab.a[0].size()==192000&&ab.b[0].size()==192000&&ab.gainA<=1&&ab.gainB<=1,"aligned attenuation-only audition pair");LoudnessMeter la,lb;la.prepare(rate);lb.prepare(rate);for(size_t k=0;k<ab.a[0].size();++k){la.push(ab.a[0][k],ab.a[1][k]);lb.push(ab.b[0][k],ab.b[1][k]);}std::cout<<"Matched audition "<<la.read().integrated<<" / "<<lb.read().integrated<<" LUFS\n";check(std::abs(la.read().integrated-lb.read().integrated)<.05f,"loudness matched audition");check(!buildAuditionPair(l,r,rate,base,applied,[]{return true;}).valid,"audition cancellation");
 auto bad=cfg;bad.reference.character.sidePercent=NAN;auto p=proposeMastering(f,bad);verifyBrainProposal(p,f,bad,l,r,[]{return false;});check(!p.previewVerified&&!p.valid,"nonfinite profile rejected");
 std::cout<<"PASS R17 fixed-rate quality, reconstructed peak, character search\n";
}
