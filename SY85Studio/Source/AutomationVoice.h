#pragma once
#include "SessionVoice.h"
#include <array>
#include <iterator>
namespace sy85 {
inline constexpr size_t automationCount=std::size(parameters);
using ParameterValues=std::array<int,automationCount>;
struct AutomationChange {size_t index;int value;};
inline ParameterValues mappedValues(std::span<const uint8_t> voice){
 ParameterValues values{};
 for(size_t i=0;i<automationCount;++i){
  const auto& p=parameters[i];
  values[i]=voice.size()==239?std::clamp<int>(voice[p.offset],p.minimum,p.maximum):p.minimum;
 }
 return values;
}
// Used only under the processor's session mutex, never in processBlock.
// Pending values coalesce by parameter; adopting/disarming never emits commands.
class AutomationVoice {
 std::vector<uint8_t> data_;
 ParameterValues seen_{};
 std::array<bool,automationCount> pending_{};
 size_t next_=0;
 void fixChecksum(){unsigned sum=0;for(size_t j=6;j<data_.size()-2;++j)sum+=data_[j];data_[data_.size()-2]=(128-sum%128)%128;}
public:
 bool adopt(std::span<const uint8_t> data){
  if(!data.empty()&&!validSessionVoice(data))return false;
  data_.clear();if(!data.empty())data_.assign(data.begin(),data.end());
  seen_=mappedValues(data_);clearPending();return true;
 }
 const auto& data()const{return data_;}
 const auto& values()const{return seen_;}
 bool loaded()const{return data_.size()==239;}
 void clearPending(){pending_.fill(false);next_=0;}
 bool update(const ParameterValues& values,bool armed){
  if(!loaded()){clearPending();return false;}
  bool changed=false;
  for(size_t i=0;i<automationCount;++i){
   if(isEffectType(parameters[i]))continue; // explicit type command + fresh hardware capture only
   int v=std::clamp(values[i],parameters[i].minimum,parameters[i].maximum);
   if(v==seen_[i])continue;
   seen_[i]=v;data_[parameters[i].offset]=uint8_t(v);pending_[i]=armed;changed=true;
  }
  if(!armed)clearPending();
  if(changed)fixChecksum();
  return changed;
 }
 // An incoming hardware edit must not bounce back to the synth.
 bool receive(size_t i,int v){
  if(!loaded()||i>=automationCount||isEffectType(parameters[i])||v<parameters[i].minimum||v>parameters[i].maximum)return false;
  seen_[i]=v;data_[parameters[i].offset]=uint8_t(v);pending_[i]=false;fixChecksum();return true;
 }
 std::vector<AutomationChange> take(size_t limit){
  std::vector<AutomationChange> changes;
  for(size_t checked=0;checked<automationCount&&changes.size()<limit;++checked){
   auto i=next_;next_=(next_+1)%automationCount;
   if(pending_[i]){pending_[i]=false;changes.push_back({i,seen_[i]});}
  }
  return changes;
 }
};
}
