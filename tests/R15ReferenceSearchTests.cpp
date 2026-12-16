#include "BrainPreview.h"
#include <cstdlib>
#include <iostream>
#include <set>
using namespace masterlab;
void check(bool ok,const char* why){if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
constexpr double rate=48000;
constexpr std::array<double,5> freqs{40,140,700,3500,11000};
std::vector<float> fixture(std::array<double,5> gain,int seed){std::vector<float> x(rate*8);for(size_t i=0;i<x.size();++i){double v=0;for(size_t k=0;k<5;++k)v+=gain[k]*std::sin(6.283185307179586*freqs[k]*i/rate+seed*(k+1)*.37+(i>=x.size()/2?.21*k:0));x[i]=static_cast<float>(v);}return x;}
BrainFeatures measure(const std::vector<float>& x,bool half=false,float scale=1,bool reverse=false){ReferenceTonalMeter m;m.prepare(rate);for(size_t i=0;i<(half?x.size()/2:x.size());++i)m.push(x[i]*scale,x[i]*scale*(reverse?-1:1));BrainFeatures f;f.rate=rate;f.seconds=8;f.integrated=-18;f.peak=.4;f.rms=.1;f.energy=m.power();return f;}
int main(){
 auto source=fixture({.09,.07,.035,.027,.015},7),target=fixture({.04,.04,.06,.045,.025},21);
 auto reference=makeBrainReference(measure(target));check(validBrainReference(reference),"audible reference accepted");
 auto quieter=makeBrainReference(measure(target,false,.5f,true));for(size_t i=0;i<5;++i)check(std::abs(reference.shares[i]-quieter.shares[i])<1e-9,"gain / stereo phase invariance");
 auto silent=measure(std::vector<float>(rate*8));check(!makeBrainReference(silent).valid,"silence rejected");auto invalid=measure(target);invalid.energy[1]=std::numeric_limits<double>::quiet_NaN();check(!makeBrainReference(invalid).valid,"NaN rejected");invalid=measure(target);invalid.rate=32000;check(!makeBrainReference(invalid).valid,"low sample rate rejected");
 BrainConfig cfg;cfg.referenceMatch=true;cfg.reference=reference;cfg.hasBaseline=true;cfg.intensity=1.5f;cfg.style=2;auto& v=cfg.baseline;v[0]=1000;v[2]=1;v[3]=-1;v[53]=80;v[101]=-18;v[102]=2;v[103]=15;v[104]=150;v[105]=6;v[107]=1;v[109]=-36;v[223]=-1;v[224]=120;v[4]=v[86]=1;for(size_t i=1;i<16;++i){v[7+(i-1)*3]=1000;v[9+(i-1)*3]=1;}
 auto f=measure(source,true);f.detail.analysed=true;f.detail.coverage=40;f.detail.power.fill(.001);auto p=proposeMastering(f,cfg);check(p.valid,"reference proposal valid");for(size_t i=0;i<5;++i){check(std::abs(p.targetShares[i]-reference.shares[i])<1e-6,"measured target used");check(std::abs(p.gains[i])<=3.f,"bounded gain");}
 std::set<std::string> allowed;for(size_t i=0;i<parameterCount;++i)if(i<3||i==4||(i>=7&&i<52)||(i>=54&&i<87))allowed.insert(parameterId(i));for(const auto& x:p.changes)check(allowed.count(x.first)==1,"non-EQ parameter modified");
 verifyBrainProposal(p,f,cfg,source,source,[]{return false;});check(p.valid&&p.previewVerified&&p.referencePreviewMeasured,"full-chain holdout accepted");check(p.referenceErrorAfter<p.referenceErrorBefore*.95f,"held-out improvement");std::cout<<"Held-out chain spectral error: "<<p.referenceErrorBefore<<" -> "<<p.referenceErrorAfter<<" dB RMS\n";for(const auto& x:p.changes)check(allowed.count(x.first)==1,"preview changed non-EQ parameter");
 auto bad=cfg;bad.reference.valid=false;check(!proposeMastering(f,bad).valid,"invalid target did not fall back silently");bad=cfg;bad.captureReference=true;check(!proposeMastering(f,bad).valid,"capture only proposal");
 auto same=cfg;same.reference=makeBrainReference(f);check(!proposeMastering(f,same).valid,"already matched source not modified");
 auto failed=p;failed.previewVerified=false;failed.changes={{"frequency",40},{"gain",3},{"q",1},{"bandType1",1},{"bandEnabled1",1}};verifyBrainProposal(failed,f,cfg,source,source,[]{return false;});check(!failed.valid&&!failed.previewVerified,"non-improving render rejected");
 check(p.referenceCandidates==3&&p.previewPasses==6,"bounded candidate budget");
 check(p.referenceTrainingAfter<p.referenceTrainingBefore,"training score improves");
 auto alternate=source;for(size_t k=alternate.size()/2;k<alternate.size();++k)alternate[k]=target[k];
 auto independent=proposeMastering(f,cfg);verifyBrainProposal(independent,f,cfg,alternate,alternate,[]{return false;});
 check(independent.referenceScale==p.referenceScale&&independent.referenceTrainingAfter==p.referenceTrainingAfter,"holdout cannot change training winner");
 check(!independent.valid&&!independent.previewVerified,"already-matched holdout rejected");
 auto zero=cfg;zero.referenceAmount=0;check(!proposeMastering(f,zero).valid,"zero amount is no-op");
 auto limited=cfg;limited.referenceAmount=.5f;auto lp=proposeMastering(f,limited);verifyBrainProposal(lp,f,limited,source,source,[]{return false;});check(lp.previewVerified,"50 percent candidate qualified");for(float gain:lp.gains)check(std::abs(gain)<=1.50001f,"amount caps final gains");
 auto cancelled=proposeMastering(f,cfg);verifyBrainProposal(cancelled,f,cfg,source,source,[]{return true;});check(!cancelled.previewVerified,"cancel not applicable");
 auto foreign=p;foreign.changes.push_back({"limiterDrive",12});verifyBrainProposal(foreign,f,cfg,source,source,[]{return false;});check(!foreign.valid&&!foreign.previewVerified,"foreign parameter rejected");
 auto stale=p;auto noBaseline=cfg;noBaseline.hasBaseline=false;verifyBrainProposal(stale,f,noBaseline,source,source,[]{return false;});check(!stale.previewVerified,"stale verification cleared");
 auto applied=cfg.baseline;for(const auto& x:p.changes)for(size_t k=0;k<parameterCount;++k)if(parameterId(k)==x.first)applied[k]=x.second;
 auto replay=renderBrainPreview(source,source,rate,applied,[]{return false;},&reference);check(replay.complete&&std::abs(replay.referenceError-p.referenceErrorAfter)<1e-5,"selected parameter replay matches evidence");
 std::cout<<"50% cap error: "<<lp.referenceErrorAfter<<" dB RMS; winning strength "<<p.referenceScale<<"; six renders including baseline and untouched holdout\n";
 std::cout<<"PASS: reference validation, stereo/gain invariance, EQ-only changes, actual held-out verification, no-op and unsafe candidate rejection\n";
}
