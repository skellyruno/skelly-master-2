#include "PairedColorSearch.h"
#include <iostream>
#include <cstdlib>
using namespace masterlab;using namespace masterlab::research;
static void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
constexpr double rate=48000;
StereoExcerpt signal(int seed){StereoExcerpt x;for(auto& c:x)c.resize(rate);for(size_t i=0;i<x[0].size();++i){double t=i/rate;float envelope=.55f+.35f*std::sin(6.28318530718*(2+seed)*t);float mid=envelope*(.3f*std::sin(6.28318530718*(110+11*seed)*t)+.2f*std::sin(6.28318530718*(731+53*seed)*t)+.09f*std::sin(6.28318530718*(3070+191*seed)*t));float side=.05f*std::sin(6.28318530718*(1530+17*seed)*t);x[0][i]=mid+side;x[1][i]=mid-side;}return x;}
int main(){ColorValues base{};base[0]=1000;base[2]=1;base[3]=-1;base[53]=80;base[93]=140;base[94]=2500;base[136]=1;base[137]=8000;base[101]=-12;base[102]=2;base[103]=15;base[104]=150;base[105]=6;base[107]=1;base[109]=-36;base[223]=-1;base[224]=120;
 auto train=signal(1),hold=signal(3);auto target=base;target[191]=target[192]=1;target[193]=1;target[194]=7.2f;target[198]=.61f;target[200]=1;target[202]=.16f; // target is between candidate values, not a candidate.
 auto noCancel=[]{return false;};auto trainingTarget=renderPairedColor(train,rate,target,noCancel),holdoutTarget=renderPairedColor(hold,rate,target,noCancel);auto candidates=colorCandidates(base);check(candidates.size()==10,"bounded candidate budget");check(std::find(candidates.begin(),candidates.end(),target)==candidates.end(),"unseen parameter combination");
 auto result=searchPairedColor(train,trainingTarget,hold,holdoutTarget,rate,base,candidates,noCancel);
 std::cout<<"Color residual train "<<result.trainBefore<<" -> "<<result.trainAfter<<" holdout "<<result.holdoutBefore<<" -> "<<result.holdoutAfter<<" winner="<<result.winner<<" peak="<<result.peak<<" compare gain="<<result.comparisonGain<<'\n';check(result.accepted,"paired color match holdout");
 auto old=renderPairedColor(hold,rate,base,noCancel);auto mismatch=searchPairedColor(train,trainingTarget,hold,old,rate,base,candidates,noCancel);check(mismatch.winner==result.winner&&!mismatch.accepted,"holdout cannot rerank candidate");
 auto foreign=candidates;foreign[0][52]=12;auto restricted=searchPairedColor(train,trainingTarget,hold,holdoutTarget,rate,base,foreign,noCancel);check(restricted.tested==9,"foreign parameter rejected");
 check(!searchPairedColor(train,trainingTarget,hold,holdoutTarget,rate,base,candidates,[]{return true;}).accepted,"cancel");std::cout<<"PASS paired color search with independent unseen input and settings; no host integration\n";
}
