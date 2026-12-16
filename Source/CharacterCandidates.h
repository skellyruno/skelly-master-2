#pragma once
#include "BrainRules.h"
namespace masterlab {
using CharacterValues=std::array<float,parameterCount>;
// Bounded opt-in search. Preserve routing, limiter, color and all unrelated parameters.
inline std::vector<CharacterValues> characterCandidates(const CharacterValues& base,const CharacterValues& eq,float amount){
 std::vector<CharacterValues> out; if(!std::isfinite(amount)||amount<=0)return out;amount=std::min(amount,1.f);
 out.reserve(12);out.push_back(eq);
 const auto make=[&](const CharacterValues& start,bool comp,bool stereo,float strength){auto v=start;const float a=amount*strength;
  if(comp){v[98]=v[99]=1;v[101]=std::clamp(base[101]-6*a,-60.f,0.f);v[102]=std::clamp(std::max(1.f,base[102])+1.5f*a,1.f,12.f);v[107]=std::clamp(std::max(0.f,base[107]),0.f,1.f);if(base[98]<.5f||base[99]<.5f)v[107]=a;}
  if(stereo){v[88]=v[89]=1;for(size_t k: {size_t(90),size_t(91),size_t(92),size_t(136)})v[k]=std::clamp(base[k]+a*.4f,0.f,2.f);}
  return v;};
 for(auto start:{base,eq}){out.push_back(make(start,true,false,.5f));out.push_back(make(start,true,false,1.f));out.push_back(make(start,false,true,1.f));auto narrow=make(start,false,true,1.f);for(size_t k:{size_t(90),size_t(91),size_t(92),size_t(136)})narrow[k]=std::clamp(base[k]-.4f*amount,0.f,2.f);out.push_back(narrow);out.push_back(make(start,true,true,1.f));}
 return out;
}
inline bool allowedCharacterIndex(size_t i) noexcept {return i<3||i==4||(i>=7&&i<52)||(i>=54&&i<87)||i==88||i==89||i==90||i==91||i==92||i==136||i==98||i==99||i==101||i==102||i==107;}
}
