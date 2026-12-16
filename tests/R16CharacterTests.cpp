#include "CharacterMatchResearch.h"
#include <iostream>
#include <cstdlib>
using namespace masterlab;
void check(bool v,const char* what){if(!v){std::cerr<<"FAIL "<<what<<'\n';std::exit(1);}}
int main(){
 constexpr double rate=48000;constexpr size_t frames=8*48000;
 MasterCharacterMeter mono,anti,silent,shortMeter;mono.prepare(rate,4);anti.prepare(rate,4);silent.prepare(rate,4);shortMeter.prepare(rate,4);
 for(size_t i=0;i<frames/2;++i){float x=.2f*std::sin(6.283185307179586*1000*i/rate);mono.push(x,x);anti.push(x,-x);silent.push(0,0);if(i<1000)shortMeter.push(x,x);}
 auto m=mono.finish(),a=anti.finish();check(m.valid&&a.valid&&m.sidePercent==0&&std::abs(a.sidePercent-100)<1e-5,"side energy extremes");check(std::abs(m.crestDb-3.0103)<.01&&std::abs(m.lufs-a.lufs)<.001,"sine crest and equal channel energy");check(!silent.finish().valid&&!shortMeter.finish().valid,"silent and insufficient data rejected");mono.push(NAN,0);check(!mono.finish().valid,"nonfinite rejected");
 std::vector<float> l(frames),r(frames);for(size_t i=0;i<frames;++i){double t=i/rate;float envelope=(static_cast<int>(t/.4)%4==0?.95f:static_cast<int>(t/.4)%4==1?.28f:.55f);float mid=envelope*(.34f*std::sin(6.28318530718*110*t)+.21f*std::sin(6.28318530718*720*t));float side=envelope*.16f*std::sin(6.28318530718*(i<frames/2?1530:1810)*t);l[i]=mid+side;r[i]=mid-side;}
 research::CandidateValues base{};base[0]=1000;base[2]=1;base[3]=-1;base[53]=80;base[93]=140;base[94]=2500;base[136]=1;base[137]=8000;base[101]=-18;base[102]=2;base[103]=15;base[104]=150;base[105]=6;base[107]=1;base[109]=-36;base[223]=-1;base[224]=120;base[90]=base[91]=base[92]=1;base[147]=1;for(size_t k=0;k<4;++k)base[139+2*k]=1;
 auto set=[&](float threshold,float ratio,float width){auto v=base;v[98]=v[99]=v[88]=v[89]=1;v[101]=threshold;v[102]=ratio;v[90]=v[91]=v[92]=v[136]=width;return v;};
 BrainReference ref;ref.shares={.2,.2,.2,.2,.2};ref.rate=rate;ref.seconds=8;ref.integrated=-18;ref.valid=true;
 auto target=set(-18,2.5f,1.4f);auto tr=renderBrainPreview(l,r,rate,target,[]{return false;},&ref,true);auto hr=renderBrainPreview(l,r,rate,target,[]{return false;},&ref,false);check(tr.character.valid&&hr.character.valid,"paired target profiles");
 std::vector<research::CandidateValues> candidates;for(float ratio:{1.5f,2.8f,4.f})for(float width:{.9f,1.3f,1.6f})candidates.push_back(set(-18,ratio,width));
 auto result=research::searchCharacter(l,r,rate,base,candidates,ref,tr.character,hr.character,[]{return false;});std::cout<<"Character score train "<<result.trainBefore<<" -> "<<result.trainAfter<<" holdout "<<result.holdoutBefore<<" -> "<<result.holdoutAfter<<" winner "<<result.winner<<'\n';check(result.accepted,"paired-reference compression/stereo candidate accepted");
 auto unprocessed=renderBrainPreview(l,r,rate,base,[]{return false;},&ref,false);auto rejected=research::searchCharacter(l,r,rate,base,candidates,ref,tr.character,unprocessed.character,[]{return false;});check(rejected.winner==result.winner&&!rejected.accepted,"holdout cannot select winner; mismatch rejected");check(!research::searchCharacter(l,r,rate,base,candidates,ref,tr.character,hr.character,[]{return true;}).accepted,"cancel");std::cout<<"PASS descriptive metrics, paired-reference training-only search, independent rejection\n";
}
