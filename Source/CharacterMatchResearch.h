#pragma once
#include "BrainPreview.h"
namespace masterlab::research {
// Offline paired-reference research. Not reachable from the live processor or Apply.
struct CharacterSearchResult {bool accepted=false;int winner=-1;double trainBefore=0,trainAfter=0,holdoutBefore=0,holdoutAfter=0;};
using CandidateValues=std::array<float,parameterCount>;
template<class Cancel> CharacterSearchResult searchCharacter(const std::vector<float>& l,const std::vector<float>& r,double rate,const CandidateValues& baseline,const std::vector<CandidateValues>& candidates,const BrainReference& spectral,const MasterCharacter& trainingTarget,const MasterCharacter& holdoutTarget,Cancel cancel){
 CharacterSearchResult result;if(candidates.empty()||candidates.size()>12||!trainingTarget.valid||!holdoutTarget.valid||!validBrainReference(spectral)||cancel())return result;
 auto train=[&](const CandidateValues& v){return renderBrainPreview(l,r,rate,v,cancel,&spectral,true);};
 auto b=train(baseline);if(!b.complete||!b.character.valid||cancel())return result;
 result.trainBefore=result.trainAfter=characterDistance(b.character,trainingTarget);
 // Research only: no candidate can introduce a new above-full-scale sample peak.
 for(size_t i=0;i<candidates.size();++i){if(cancel())return {};auto m=train(candidates[i]);double score=characterDistance(m.character,trainingTarget);if(m.complete&&m.character.valid&&score+1e-7<result.trainAfter&&m.peak<=1.f){result.winner=static_cast<int>(i);result.trainAfter=score;}}
 if(result.winner<0||cancel())return result;
 auto before=renderBrainPreview(l,r,rate,baseline,cancel,&spectral),after=renderBrainPreview(l,r,rate,candidates[static_cast<size_t>(result.winner)],cancel,&spectral);
 if(cancel()||!before.complete||!after.complete||!before.character.valid||!after.character.valid)return result;
 result.holdoutBefore=characterDistance(before.character,holdoutTarget);result.holdoutAfter=characterDistance(after.character,holdoutTarget);
 result.accepted=after.peak<=1.f&&result.holdoutBefore>.01&&result.holdoutAfter<result.holdoutBefore*.95;return result;
}
}
