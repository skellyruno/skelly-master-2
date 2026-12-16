#pragma once
#include <array>
#include <cstddef>
namespace skellcore_candidate {
// Fixed-size FIR history, newest-first contiguous view. No modulo in dot products.
// Duplicated writes replace a wrap operation for every tap and phase.
template<class Sample, std::size_t Taps, std::size_t Channels>
class MirroredHistory {
 static_assert(Taps>0 && Channels>0,"nonempty history required");
 std::array<std::array<Sample,2*Taps>,Channels> data_{};
 std::size_t head_=0;
public:
 void reset() noexcept {data_={};head_=0;}
 void push(const std::array<Sample,Channels>& frame) noexcept {
  head_=head_?head_-1:Taps-1;
  for(std::size_t c=0;c<Channels;++c){data_[c][head_]=frame[c];data_[c][head_+Taps]=frame[c];}
 }
 const Sample* newestFirst(std::size_t c) const noexcept {return data_[c].data()+head_;}
 template<class Coefficient> double dot(std::size_t c,const std::array<Coefficient,Taps>& kernel) const noexcept {
  const auto* h=newestFirst(c);double sum=0.;
  for(std::size_t i=0;i<Taps;++i)sum+=static_cast<double>(kernel[i])*h[i];
  return sum;
 }
 // Caller guarantees all taps of the opposite parity contain inserted zeros.
 template<class Coefficient> double dotZeroStuffed2x(std::size_t c,const std::array<Coefficient,Taps>& kernel,unsigned phase) const noexcept {
  const auto* h=newestFirst(c);double sum=0.;
  for(std::size_t i=phase&1u;i<Taps;i+=2)sum+=static_cast<double>(kernel[i])*h[i];
  return sum;
 }
};
}
