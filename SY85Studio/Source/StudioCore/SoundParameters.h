#pragma once
#include "HierarchyView.h"
#include "../SessionVoice.h"
#include "../WaveformCatalog.h"

namespace sy85::studio {
// Native Voice data is a candidate, not proof that a hardware buffer or slot
// contains those bytes. Only mapped synthesis fields are exposed here.
struct SoundParameterPage { const char* name; std::array<int,8> numbers; };
inline constexpr SoundParameterPage soundPages[]={
 {"Filter",{139,133,134,136,154,-1,-1,-1}},
 {"Output / tuning",{85,86,78,90,-1,-1,-1,-1}},
 {"Amplitude envelope",{115,116,117,118,119,120,121,122}},
 {"Filter envelope rates",{140,141,142,143,144,145,-1,-1}},
 {"Filter envelope levels",{146,147,148,149,150,151,152,-1}},
 {"Pitch envelope rates",{92,93,94,95,-1,-1,-1,-1}},
 {"Pitch envelope levels",{96,97,98,99,100,-1,-1,-1}},
 {"LFO",{104,105,106,107,108,-1,-1,-1}},
 {"Mod wheel / foot",{60,61,62,65,66,67,-1,-1}},
 {"Aftertouch",{70,71,72,-1,-1,-1,-1,-1}},
 {"Assignable sliders",{79,80,81,82,83,84,-1,-1}}
};
inline constexpr int soundParameterIndex(int number){
 for(size_t i=0;i<std::size(sy85::parameters);++i)if(sy85::parameters[i].number==number)return int(i);
 return -1;
}
inline constexpr bool soundParameterAllowed(int index){
 if(index<0||size_t(index)>=std::size(sy85::parameters))return false;
 const auto number=sy85::parameters[index].number;
 for(auto& page:soundPages)for(int n:page.numbers)if(n==number)return true;
 return false;
}
inline std::optional<Bytes> soundParameterEdit(std::span<const uint8_t> before,int index,int value){
 if(!soundParameterAllowed(index)||!sy85::validSessionVoice(before)||before[2]>=16)return {};
 const auto& p=sy85::parameters[index];
 if(value<p.minimum||value>p.maximum)return {};
 Bytes after(before.begin(),before.end());
 try{sy85::updateParameter(after,p,value);}catch(...){return {};}
 return after;
}
// A history target can be reproduced by a parameter message only when the
// complete target (including checksum) is exactly one reversible mapped
// Voice parameter change. Everything else retains the existing bulk path.
struct SoundHistoryParameter {int index,value;};
inline std::optional<SoundHistoryParameter> soundHistoryParameter(std::span<const uint8_t> before,std::span<const uint8_t> target){
 if(!sy85::validSessionVoice(before)||!sy85::validSessionVoice(target)||before[2]>=16||target[2]>=16)return {};
 for(size_t i=0;i<std::size(sy85::parameters);++i){
  if(!soundParameterAllowed(int(i)))continue;
  const auto& p=sy85::parameters[i];const int old=before[p.offset],value=target[p.offset];
  if(old==value||old<p.minimum||old>p.maximum||value<p.minimum||value>p.maximum)continue;
  const auto candidate=soundParameterEdit(before,int(i),value);
  if(candidate&&std::equal(candidate->begin(),candidate->end(),target.begin(),target.end()))
   return SoundHistoryParameter{int(i),value};
 }
 return {};
}
inline const Bytes* soundParameterSource(const Graph& graph,Id sound){
 auto* node=graph.find(sound);auto* s=graph.get<Sound>(sound);
 if(!node||!s||node->origin.unresolved||node->origin.profile!="SY85")return nullptr;
 const auto& raw=node->origin.native;
 if(!sy85::validSessionVoice(raw)||raw[2]>=16)return nullptr;
 auto* w=graph.find(s->waveform);
 // Even a native card/RAM reference can be parameter-edited locally, but
 // no graph-edited waveform is silently substituted into the original bytes.
 if(!w||w->kind()!=Kind::waveform||w->origin.profile!="SY85"||
    w->origin.native!=Bytes{raw[sy85::waves::bankOffset],raw[sy85::waves::msOffset],raw[sy85::waves::lsOffset]}||
    !std::get<Waveform>(w->asset).zones.empty())return nullptr;
 return &raw;
}
inline bool soundShared(const Graph& graph,Id sound){
 const auto uses=graph.usedBy(sound);
 if(uses.size()>1)return true;
 for(auto use:uses)if(graph.usedBy(use.owner).size()>1)return true;
 return false;
}
// A cached Voice root is a candidate for live editing, never a nested
// Voice, archived bank record, unresolved placeholder or draft.
inline bool nativeSoundAssetRoot(const HierarchyView& view){
 auto branch=view.branch();auto selection=view.selection();
 auto* root=view.node(branch.root);auto* sound=view.node(branch.sound);
 return selection.layer==0&&!branch.track&&branch.root==branch.instrument&&
  root&&root->origin.locator=="v1 Voice instrument"&&sound&&sound->origin.locator=="v1 Voice snapshot | not an addressed backup"&&
  soundParameterSource(view.project().graph,branch.sound)!=nullptr;
}
inline bool nativeSoundRoot(const HierarchyView& view){
 const auto f=view.selection().focus;
 return (f==Focus::sound||f==Focus::root||f==Focus::instrument||f==Focus::layer)&&nativeSoundAssetRoot(view);
}
struct SoundEditTicket {
 uint64_t epoch=0,generation=0;
 bool operator==(const SoundEditTicket&)const=default;
};
inline bool soundEditTicketMatches(const std::optional<SoundEditTicket>& current,SoundEditTicket requested){
 return current&&*current==requested;
}
// Keyboard history has one owner: a draft, or the visible, verified live Sound.
// Never fall through to unrelated native history from an offline snapshot.
enum class GraphHistoryTarget {none,draft,liveSound};
inline GraphHistoryTarget graphHistoryTarget(bool busy,bool draft,bool liveInspector){
 return busy?GraphHistoryTarget::none:draft?GraphHistoryTarget::draft:
  liveInspector?GraphHistoryTarget::liveSound:GraphHistoryTarget::none;
}
// One gesture owns a single mapped parameter in one verified Voice. Keep the
// latest desired value, pace transmissions, and retain the exact last accepted
// bytes so external parameter changes / recalled Voices cannot redirect it.
struct SoundDrag {
 SoundEditTicket ticket;
 Bytes initial,expected;
 int index=-1;
 std::optional<int> pending;
 uint64_t nextSend=0,releaseDeadline=0;
 bool released=false;
 static constexpr uint64_t intervalMs=25,releaseTimeoutMs=1000;
 SoundDrag(SoundEditTicket t,const Bytes& raw,int i):ticket(t),initial(raw),expected(raw),index(i){}
 bool request(int i,int value,bool finish,uint64_t now){
  if(released||i!=index||!soundParameterEdit(expected,i,value))return false;
  pending=value;
  if(finish){released=true;releaseDeadline=now+releaseTimeoutMs;}
  return true;
 }
 bool ready(uint64_t now)const{return pending&&(released||now>=nextSend);}
 bool expired(uint64_t now)const{return released&&pending&&now>=releaseDeadline;}
 bool done()const{return released&&!pending;}
 void accepted(Bytes after,uint64_t now){expected=std::move(after);pending.reset();nextSend=now+intervalMs;}
};
}
