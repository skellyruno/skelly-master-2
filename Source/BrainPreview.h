#pragma once
#include "BrainRules.h"
#include "GraphConfiguration.h"
#include "LoudnessMeter.h"
#include "ReferenceTonalMeter.h"
#include "CharacterCandidates.h"
#include "PreviewPeak.h"
#include <optional>
namespace masterlab {
struct BrainPreviewResult {MasterCharacter character{};float lufs=-120,peak=0,spread=0,gr95=0;double reconstructedPeak=0;bool complete=false;double referenceError=std::numeric_limits<double>::infinity();};
template<class Cancel> BrainPreviewResult renderBrainPreview(const std::vector<float>& left,const std::vector<float>& right,double rate,const std::array<float,parameterCount>& values,Cancel cancel,const BrainReference* reference=nullptr,bool trainingOnly=false,bool measurePeak=false,int exciterQuality=0){
 if(left.empty()||left.size()!=right.size()||!std::isfinite(rate)||rate<8000||rate>384000)return {};
 const size_t frames=trainingOnly?left.size()/2:left.size();
 if(!frames||cancel())return {};
 for(size_t i=0;i<frames;++i){if((i%4096==0&&cancel())||!std::isfinite(left[i])||!std::isfinite(right[i]))return {};}
 SerialGraph graph;auto get=[&](size_t i){return values[i];};configureGraph(graph,get);graph.prepare(rate,values[6]>.5f,static_cast<int>(values[138]),exciterQuality);
 LoudnessMeter loudness;loudness.prepare(rate);BrainDetailAnalyzer dynamics;dynamics.prepare(rate,left.size()/rate);
 std::array<float,128> l{},r{},trace{};std::vector<float> reductions;reductions.reserve(left.size()/128+2);BrainPreviewResult out;
 std::optional<ReferenceTonalMeter> tonal;if(reference){if(!validBrainReference(*reference)||rate<40000)return {};tonal.emplace();tonal->prepare(rate);}
 std::optional<MasterCharacterMeter> character;if(reference){character.emplace();character->prepare(rate,frames/rate);}
 std::optional<PreviewPeak> peakMeter;if(measurePeak)peakMeter.emplace();
 const size_t latency=static_cast<size_t>(graph.latency()),total=frames+latency;
 for(size_t offset=0;offset<total;offset+=128){if(cancel())return out;int count=static_cast<int>(std::min(size_t{128},total-offset));for(int i=0;i<count;++i){size_t index=offset+i;l[i]=index<frames?left[index]:0;r[i]=index<frames?right[index]:0;}
  graph.process(l.data(),r.data(),count,values[6]>.5f,trace.data());
  for(int i=0;i<count;++i)if(offset+i>=latency){if(!std::isfinite(l[i])||!std::isfinite(r[i]))return out;if(peakMeter)peakMeter->push(l[i],r[i]);loudness.push(l[i],r[i]);dynamics.push(l[i],r[i]);out.peak=std::max(out.peak,std::max(std::abs(l[i]),std::abs(r[i])));if(tonal&&(trainingOnly||offset+i-latency>=left.size()/2)){tonal->push(l[i],r[i]);character->push(l[i],r[i]);}}
  reductions.push_back(std::max(0.f,-20*std::log10(std::max(1e-9f,*std::min_element(trace.begin(),trace.begin()+count)))));
 }
 if(peakMeter)out.reconstructedPeak=peakMeter->finish();out.lufs=loudness.read().integrated;out.spread=dynamics.finish().sectionSpreadDb;std::sort(reductions.begin(),reductions.end());out.gr95=reductions[static_cast<size_t>((reductions.size()-1)*.95)];out.complete=std::isfinite(out.lufs)&&out.lufs>-100;if(tonal){out.referenceError=tonal->error(*reference);out.character=character->finish();}return out;
}
template<class Cancel> void verifyBrainProposal(BrainProposal& proposal,const BrainFeatures& features,const BrainConfig& config,const std::vector<float>& left,const std::vector<float>& right,Cancel cancel){
 proposal.referenceBefore={};proposal.referenceAfter={};proposal.previewVerified=false;proposal.referencePreviewMeasured=false;proposal.previewPasses=0;proposal.referenceCandidates=0;proposal.characterMatched=false;proposal.characterCandidates=0;proposal.characterBefore=proposal.characterAfter=0;
 if(!proposal.valid||!config.hasBaseline||cancel())return;
 auto values=config.baseline;std::array<std::string,parameterCount> ids;for(size_t i=0;i<ids.size();++i){ids[i]=parameterId(i);for(const auto& change:proposal.changes)if(change.first==ids[i])values[i]=change.second;}
 if(config.referenceMatch){
  for(const auto& change:proposal.changes){const auto it=std::find(ids.begin(),ids.end(),change.first);const auto i=static_cast<size_t>(it-ids.begin());if(!std::isfinite(change.second)||!(i<3||i==4||(i>=7&&i<52)||(i>=54&&i<87))){proposal.valid=false;proposal.warnings.push_back("Reference proposal contains an invalid or non-EQ parameter; Apply disabled.");return;}}
 }
 const auto initiallyProposed=values;
 auto render=[&](const auto& v){++proposal.previewPasses;return renderBrainPreview(left,right,features.rate,v,cancel,config.referenceMatch?&config.reference:nullptr,false,false,config.exciterQuality);};
 BrainPreviewResult best;
 if(config.referenceMatch){
  if(config.referenceCharacter){
   if(!validMasterCharacter(config.reference.character)){proposal.valid=false;proposal.warnings.push_back("Character mode requires a valid measured reference profile.");return;}
   const auto train=[&](const auto& v){++proposal.previewPasses;return renderBrainPreview(left,right,features.rate,v,cancel,&config.reference,true,false,config.exciterQuality);};
   auto baseTrain=train(config.baseline);const auto& target=config.reference.character;
   auto score=[&](const BrainPreviewResult& m){return characterDistance(m.character,target)+.15*m.referenceError;};
   if(!baseTrain.complete||!std::isfinite(score(baseTrain))){proposal.valid=false;return;}
   double bestScore=score(baseTrain);auto selected=config.baseline;bool found=false;
   for(const auto& c:characterCandidates(config.baseline,initiallyProposed,config.referenceAmount)){
    if(cancel())return;auto m=train(c);++proposal.characterCandidates;
    if(m.complete&&m.peak<=1.f&&m.referenceError<=baseTrain.referenceError+.15&&score(m)<bestScore-1e-7){bestScore=score(m);selected=c;found=true;}
   }
   if(!found||cancel()){proposal.valid=false;proposal.warnings.push_back("No safe character candidate improved training.");return;}
   ++proposal.previewPasses;auto baseline=renderBrainPreview(left,right,features.rate,config.baseline,cancel,&config.reference,false,true,config.exciterQuality);++proposal.previewPasses;best=renderBrainPreview(left,right,features.rate,selected,cancel,&config.reference,false,true,config.exciterQuality);
   const double before=characterDistance(baseline.character,target),after=characterDistance(best.character,target);
   proposal.referenceBefore=baseline.character;proposal.referenceAfter=best.character;
   proposal.characterBefore=static_cast<float>(before);proposal.characterAfter=static_cast<float>(after);
   proposal.referenceErrorBefore=static_cast<float>(baseline.referenceError);proposal.referenceErrorAfter=static_cast<float>(best.referenceError);proposal.referencePreviewMeasured=baseline.complete&&best.complete;
   if(cancel()||!baseline.complete||!best.complete||!std::isfinite(before)||!std::isfinite(after)||!std::isfinite(best.referenceError)||best.peak>1.f||best.reconstructedPeak>1.0||before<=.01||after>=before*.95||best.referenceError>baseline.referenceError+.15){proposal.valid=false;proposal.warnings.push_back("Character winner failed independent holdout, tonal guard or sample-peak guard. No retry on holdout.");return;}
   proposal.changes.clear();for(size_t i=0;i<ids.size();++i)if(selected[i]!=config.baseline[i]){if(!allowedCharacterIndex(i)||!std::isfinite(selected[i])){proposal.valid=false;return;}proposal.changes.emplace_back(ids[i],selected[i]);}
   for(size_t i=0;i<5;++i)proposal.gains[i]=selected[i?8+(i-1)*3:1];
   proposal.characterMatched=true;proposal.previewVerified=true;proposal.previewLufs=best.lufs;proposal.previewPeak=best.peak;proposal.previewGr95=best.gr95;proposal.previewSectionSpread=best.spread;proposal.drive=selected[52];
   proposal.reasons.clear();proposal.warnings.clear();proposal.reasons.push_back("Opt-in compression/stereo/EQ search: training selected one candidate; independent holdout passed character, tonal and sample-peak guards. Only listed changed parameters will be applied.");
   proposal.warnings.push_back("Descriptive matching, not identification of the original chain. Audition the full song. An independent 8x reconstructed peak check passed; not certified true peak.");return;
  }
  // Rank candidates on training only. The holdout is an acceptance gate, never a search objective.
  auto train=[&](const auto& v){++proposal.previewPasses;return renderBrainPreview(left,right,features.rate,v,cancel,&config.reference,true,false,config.exciterQuality);};
  auto baseTrain=train(config.baseline);
  if(!baseTrain.complete||!std::isfinite(baseTrain.referenceError)){proposal.valid=false;proposal.warnings.push_back("Reference training render unavailable; Apply disabled.");return;}
  const float cap=3.f*cleanBrainConfig(config).referenceAmount;
  if(cap<=0){proposal.valid=false;return;}
  auto winner=values;double error=baseTrain.referenceError;float winningScale=0;
  for(float scale:std::array<float,3>{.5f,1.f,1.5f}){
   if(cancel())return;
   auto candidate=initiallyProposed;
   // Scale only EQ gains explicitly proposed, never unrelated existing parameters.
   for(size_t i=0;i<16;++i){const size_t k=i?8+(i-1)*3:1; if(std::any_of(proposal.changes.begin(),proposal.changes.end(),[&](const auto& x){return x.first==ids[k];}))candidate[k]=std::clamp(candidate[k]*scale,-cap,cap);}
   auto measured=train(candidate);++proposal.referenceCandidates;
   if(measured.complete&&std::isfinite(measured.referenceError)&&measured.referenceError<error-1e-7&&!(measured.peak>1.f&&measured.peak>baseTrain.peak+1e-5f)){winner=candidate;error=measured.referenceError;winningScale=scale;}
  }
  proposal.referenceTrainingBefore=static_cast<float>(baseTrain.referenceError);proposal.referenceTrainingAfter=static_cast<float>(error);proposal.referenceScale=winningScale;
  if(winningScale==0){proposal.valid=false;proposal.warnings.push_back("No training candidate improved the actual chain safely; Apply disabled.");return;}
  values=winner;if(cancel())return;
  ++proposal.previewPasses;auto baseline=renderBrainPreview(left,right,features.rate,config.baseline,cancel,&config.reference,false,true,config.exciterQuality);
  ++proposal.previewPasses;best=renderBrainPreview(left,right,features.rate,values,cancel,&config.reference,false,true,config.exciterQuality);
  if(!baseline.complete||!best.complete||!std::isfinite(baseline.referenceError)||!std::isfinite(best.referenceError)){proposal.valid=false;proposal.warnings.push_back("Reference output could not be measured reliably. Apply disabled.");return;}
  proposal.referenceBefore=baseline.character;proposal.referenceAfter=best.character;proposal.referencePreviewMeasured=true;proposal.referenceErrorBefore=static_cast<float>(baseline.referenceError);proposal.referenceErrorAfter=static_cast<float>(best.referenceError);
  if(best.referenceError>baseline.referenceError-.05||best.referenceError>baseline.referenceError*.95||best.peak>1.f||!std::isfinite(best.reconstructedPeak)||best.reconstructedPeak>1.){
   proposal.valid=false;proposal.warnings.push_back("Training winner failed held-out tonal improvement or reconstructed-peak safety. No holdout-driven retry; Apply disabled.");return;}
  for(size_t i=0;i<5;++i)proposal.gains[i]=values[i?8+(i-1)*3:1];
  const std::array<double,5> centres{40,140,700,3500,11000};std::array<double,5> estimated{};double total=0,input=0;
  for(size_t region=0;region<5;++region){double amplitude=1;for(size_t band=0;band<16;++band){if(values[55+band*2]<.5f)continue;const size_t i=band?7+(band-1)*3:0;Biquad b;b.configure(features.rate,values[i],values[i+1],values[i+2],static_cast<FilterType>(static_cast<int>(values[54+band*2])));amplitude*=b.magnitude(features.rate,centres[region]);}estimated[region]=features.energy[region]*amplitude*amplitude;total+=estimated[region];input+=features.energy[region];}
  if(total>0&&std::isfinite(total)&&input>0){for(size_t i=0;i<5;++i)proposal.estimatedShares[i]=static_cast<float>(estimated[i]/total);proposal.eqEstimate=static_cast<float>(10*std::log10(total/input));}
  proposal.reasons.push_back("Three bounded EQ strengths ranked on training only; actual-chain holdout and independent reconstructed-peak check accepted the winner.");
 }else{
  best=render(values);if(!best.complete){proposal.valid=false;proposal.warnings.push_back("DSP verification failed; Apply disabled.");return;}
 }
 // Test stronger compression only when sustained level changes were measured.
 if(!config.referenceMatch&&config.useDynamics&&values[98]>.5f&&features.detail.sectionSpreadDb>8&&best.spread>6){auto candidate=values;candidate[101]=std::max(-48.f,values[101]-4);candidate[102]=std::min(5.f,values[102]+1);candidate[108]=std::min(8.f,values[108]+2);auto result=render(candidate);if(!result.complete)return;if(result.spread<best.spread-.5f){values=candidate;best=result;proposal.reasons.push_back("Actual DSP preview selected stronger compression after measuring a lower section-level spread.");}}
 // A loud input may require attenuation rather than any extra limiter drive.
 // Use the visible existing makeup control; no hidden gain is applied to audio.
 if(!config.referenceMatch&&config.useDynamics&&best.lufs>config.targetLufs+.5f){auto candidate=values;
  if(candidate[98]<.5f){candidate[98]=candidate[99]=1;candidate[102]=1;candidate[100]=0;candidate[108]=0;candidate[107]=1;}
  candidate[106]=std::clamp(values[106]+config.targetLufs-best.lufs,-12.f,12.f);auto result=render(candidate);if(!result.complete)return;
  if(std::abs(result.lufs-config.targetLufs)<std::abs(best.lufs-config.targetLufs)){values=candidate;best=result;proposal.reasons.push_back("Measured input was above the loudness target. Visible compressor makeup supplies attenuation; no hidden post-render gain is used.");}
 }
 const float budget=std::array<float,4>{4,5,7,3}[config.style];
 if(!config.referenceMatch&&config.useLimiter){for(int pass=0;pass<3;++pass){float correction=config.targetLufs-best.lufs;if(best.gr95>budget)correction=std::min(correction,budget-best.gr95);if(std::abs(correction)<.35f)break;auto candidate=values;candidate[52]=std::clamp(values[52]+correction,0.f,24.f);candidate[87]=1;
   if(candidate[52]==values[52])break;auto result=render(candidate);if(!result.complete)return;
   // Prefer the target only within the reduction budget; otherwise relieve limiting.
   if((best.gr95>budget&&result.gr95<best.gr95)||(result.gr95<=budget+.25f&&std::abs(result.lufs-config.targetLufs)<std::abs(best.lufs-config.targetLufs))){values=candidate;best=result;}else break;
  }}
 if(cancel())return;
 for(size_t i=0;i<ids.size();++i){
  auto it=std::find_if(proposal.changes.begin(),proposal.changes.end(),[&](const auto& change){return change.first==ids[i];});
  if(it!=proposal.changes.end())it->second=values[i];
  else if(values[i]!=initiallyProposed[i])proposal.changes.emplace_back(ids[i],values[i]);
 }
 proposal.drive=values[52];proposal.previewVerified=true;proposal.previewLufs=best.lufs;proposal.previewPeak=best.peak;proposal.previewSectionSpread=best.spread;proposal.previewGr95=best.gr95;
 proposal.reasons.push_back("Measured full-chain DSP preview: "+std::to_string(best.lufs)+" LUFS; section spread "+std::to_string(best.spread)+" dB; limiter reduction p95 "+std::to_string(best.gr95)+" dB. No host parameters were changed during verification.");
 if(!config.referenceMatch&&std::abs(best.lufs-config.targetLufs)>1)proposal.warnings.push_back("Requested loudness was not reached within the limiting budget. The measured preview value takes precedence over the target.");
 if(!config.referenceMatch&&best.gr95>budget+.5f)proposal.warnings.push_back("Limiting exceeds the preferred reduction budget even at the tested drive. Review the ceiling and input level.");
 if(features.seconds>left.size()/features.rate+.01)proposal.warnings.push_back("Verification uses the first 16 seconds of the longer analysed interval.");
}
}
