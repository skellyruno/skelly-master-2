#pragma once
#include "MasterClipper.h"
#include "../FinalTruePeak.h"
namespace masterlab::research {
// Fixed configuration candidate, not a shipping module. One drive stage;
// clipping ceiling sits above the final ceiling so the limiter handles the remainder.
class ClipLimiterCandidate {
 MasterClipper clip;FinalTruePeak limit;
public:
 static constexpr int latencySamples=MasterClipper::latencySamples+FinalTruePeak::latencySamples;
 void prepare(double rate,float outputDb,float driveDb,float clipHeadroomDb,float knee=.1f,float releaseMs=120) noexcept {
  outputDb=std::clamp(std::isfinite(outputDb)?outputDb:-1.f,-12.f,-.1f);
  clipHeadroomDb=std::clamp(std::isfinite(clipHeadroomDb)?clipHeadroomDb:1.f,0.f,6.f);
  clip.prepare();clip.settings(std::min(0.f,outputDb+clipHeadroomDb),driveDb,knee);
  limit.settings({true,outputDb,releaseMs,0});limit.prepare(rate);
 }
 void reset()noexcept{clip.reset();limit.reset();}
 void process(float*l,float*r,int n)noexcept{clip.process(l,r,n);limit.process(l,r,n);}
 FinalTruePeakReading reading()const noexcept{return limit.reading();}
};
}
