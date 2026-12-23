#pragma once
#include "EffectsWire.h"
namespace sy85::fx {
// The automatic audition path is limited to a single verified mapped field,
// one edit-buffer transfer per completed gesture. Not individual live SysEx.
class AutoGesture {
 pf::Bytes first,last;
 std::optional<uint64_t> epoch;
 int unit=-1,param=-1;
public:
 void cancel(){epoch.reset();first.clear();last.clear();unit=param=-1;}
 bool begin(const pf::Bytes& b,int u,int p,uint64_t e){
  cancel();auto a=type(b,u);auto* c=a?candidate(*a,p):nullptr;
  if(!c||c->shared||!value(b,u,p))return false;
  first=last=b;unit=u;param=p;epoch=e;return true;
 }
 bool changed(const pf::Bytes& before,const pf::Bytes& after){
  if(!epoch)return false;
  auto v=value(after,unit,param);
  auto expected=v?stage(before,unit,param,*v):std::nullopt;
  if(before!=last||!expected||*expected!=after){cancel();return false;}
  last=after;return true;
 }
 std::optional<uint64_t> finish(const pf::Bytes& current){
  auto e=epoch;if(current!=last||first==last||!candidateEdit(first,last))e.reset();
  cancel();return e;
 }
};
}
