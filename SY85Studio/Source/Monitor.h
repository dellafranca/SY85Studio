#pragma once
#include "PerformanceLive.h"
#include "Multi.h"
#include "ProgramSelect.h"
namespace sy85 {
// Editor-only. Never serialised into a Voice, Performance, MU or DAW state.
struct Monitor {
 unsigned mute=0,solo=0;
 bool silent(int p)const{return (mute&(1u<<p))||(solo&&!(solo&(1u<<p)));}
 bool active()const{return mute||solo;}
 void toggle(int p,int action){
  if(action==2)solo=0;
  else if(action==3)*this={};
  else if(p>=0&&p<16)(action==0?mute:solo)^=1u<<p;
 }
};
// Monitor levels live outside the patch stream. Keep the logical shadow
// current while suppressing a volume transmission that would unmute a part.
inline bool suppressMonitorLevel(const Monitor& m,bool isMulti,std::span<const uint8_t> packet){
 if(!m.active())return false;
 if(isMulti){auto x=multi::parse(packet);return x&&x->param==2&&m.silent(x->part);}
 auto x=pf::parseLive(packet);return x&&pf::liveFields[x->field].subgroup>=1&&pf::liveFields[x->field].number==2&&m.silent(pf::liveFields[x->field].subgroup-1);
}
// A temporary hardware rendering of the logical patch; never store it in
// project state. Audition a silent layer by isolating it temporarily.
inline pf::Bytes monitoredPerformance(const pf::Bytes& raw,Monitor m,int auditionLayer=-1){
 if(!pf::layout(raw))return {};
 if(auditionLayer>=0&&auditionLayer<4&&m.silent(auditionLayer))
  m={0,1u<<auditionLayer};
 auto result=raw;
 for(int l=0;l<4;++l)if(m.silent(l))result=pf::change(result,l,pf::Field::volume,0);
 return result;
}
// A topology read while M/S is active returns the temporary hardware
// volumes. Only accept the expected FX target on the same logical patch;
// reconstruct muted base levels before any session adoption.
inline std::optional<pf::Bytes> mergeMonitoredFxReadback(
 const pf::Bytes& base,Monitor m,std::span<const uint8_t> reply,int param,int target){
 if(!m.active()||!pf::layout(base)||!pf::layout(reply)||!pf::capture(reply)||
    param<1||param>3||target<0||target>(param==1?2:90))return {};
 for(int i=1;i<=3;++i)if(reply[32+i]!=(i==param?target:base[32+i]))return {};
 auto logical=pf::Bytes(reply.begin(),reply.end());
 for(int l=0;l<4;++l){
  if(!m.silent(l))continue;
  auto at=pf::layerOffset(l)+4;
  // Disabled layers may never have been masked, or may have been rendered
  // by an earlier preview/full dump. Accept only base or zero for those.
  if(reply[at]!=0&&(pf::value(base,l,pf::Field::enabled)||reply[at]!=base[at]))return {};
  logical[at]=base[at];
 }
 // Name, all ordinary layer fields, total level and trailing unknown bytes
 // must still match. Only the effect/common block may have changed.
 if(!std::equal(base.begin()+105,base.end()-2,logical.begin()+105))return {};
 pf::checksum(logical);
 if(!pf::layout(logical))return {};
 return logical;
}
inline bool performanceReferenceChanged(const pf::Bytes& before,const pf::Bytes& after){
 if(!pf::layout(before)||!pf::layout(after))return false;
 for(int l=0;l<4;++l){auto i=pf::layerOffset(l);
  if(before[i]!=after[i]||before[i+1]!=after[i+1]||before[i+3]!=after[i+3])return true;
 }
 return false;
}
struct NoteClock {
 int channel=0,key=0,velocity=0,left=0;
 bool pending=false;
 bool start(int ch,int note,int vel,int samples){
  if(channel||ch<1||ch>16||note<0||note>127||vel<1||vel>127||samples<1)return false;
  channel=ch;key=note;velocity=vel;left=samples;pending=true;return true;
 }
 void cancel(){if(pending)*this={};else left=0;}
 template<class Emit>void render(int count,Emit emit){
  if(!channel||count<=0)return;
  if(pending){emit(channel,key,velocity,0);pending=false;}
  if(left<count){emit(channel,key,0,left);*this={};}
  else left-=count;
 }
};
struct SlotHistory {
 std::optional<ProgramSelect> last[2],pending;
 uint64_t epoch=0;
 void begin(ProgramSelect p,uint64_t e){pending=p;epoch=e;}
 bool confirm(bool perf,uint64_t e){
  auto p=pending;pending.reset();
  if(!p||!p->valid()||p->performance!=perf||epoch!=e)return false;
  last[perf]=p;return true;
 }
};
// Reopening a host project must never dispatch a program change on startup.
inline bool initialModeAllowed(bool standalone,uint64_t recall,const SlotHistory& h,bool perf){
 return (standalone||recall==0)&&!h.last[perf]&&!h.pending;
}
// A mode tab or the first ready connection can initiate selection. With no local patch and no
// remembered slot, selecting the first bank/slot is the explicit fallback.
// Existing raw data without proven slot identity is never replaced.
inline std::optional<ProgramSelect> modeRecallTarget(const SlotHistory& history,bool performance,bool empty,bool clean,int channel,bool ready){
 if(!ready||channel<1||channel>16)return {};
 const auto slot=history.last[performance];
 if(slot){
  if(clean&&slot->valid()&&slot->performance==performance&&slot->channel==channel)return slot;
  return {};
 }
 if(empty)return ProgramSelect{performance,0,0,uint8_t(channel)};
 return {};
}
inline pf::Bytes monitorLevel(bool mu,int p,int v){
 if(mu)return multi::packet(p,2,v);
 for(size_t k=0;k<pf::liveFields.size();++k){
  auto f=pf::liveFields[k];
  if(f.subgroup==p+1&&f.number==2)return pf::livePacket(k,v);
 }
 return {};
}
inline pf::Bytes candidateVoice(const pf::Bytes& raw,int layer,int bank,int slot){
 if(layer<0||layer>=4||bank<0||bank>3||slot<0||slot>=63||
    !pf::layerUiEditable(raw,layer,false)||!pf::assignableBank(raw,layer))return {};
 return pf::selectReferencedSlot(pf::selectInternalBank(raw,layer,bank+1),layer,slot);
}
}
