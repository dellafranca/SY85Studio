#pragma once
#include "GraphStoredPatch.h"
#include "VoiceAudition.h"
#include "../VoiceReadback.h"
#include "../SongSetupProbe.h"
#include <deque>
#include <sstream>
#include <iomanip>

namespace sy85::studio {
struct GraphEditTarget{
 dep::Slot slot;
 Bytes stored,parent;
 bool operator==(const GraphEditTarget&)const=default;
};
// Bind to the selected object's actual addressed bytes. A nested Voice also
// requires a fresh matching read of its parent Performance's layer mapping.
inline std::optional<GraphEditTarget> graphEditTarget(const HierarchyView& view,bool instrument){
 auto slot=selectedStoredPatch(view,instrument);if(!slot||!nativeMultiRoot(view))return {};
 const auto b=view.branch();const auto& g=view.project().graph;
 const auto* raw=instrument?performanceMixSource(g,b.instrument):soundParameterSource(g,b.sound);
 if(!raw||!dep::matchesStoredReply(*raw,*slot))return {};
 GraphEditTarget result{*slot,*raw,{}};
 if(!instrument){
  if(auto pf=selectedStoredPatch(view,true)){
   auto* parent=performanceMixSource(g,b.instrument);
   if(!parent||!dep::matchesStoredReply(*parent,*pf))return {};
   result.parent=*parent;
  }
 }
 return result;
}
// The preview is a temporary edit-buffer audition, never deployment of a
// Song. Exact internal dependencies are verified before changing modes.
// An unchanged unresolved native reference may use the synth’s current Voice;
// this is explicitly a hardware-reference audition, not a complete project patch.
struct GraphPreviewCandidate {
 Bytes buffer;
 std::vector<Bytes> dependencies;
 int note=60,velocity=90;
 uint8_t referenceLayers=0; // unchanged native references without local Voice bytes
 bool operator==(const GraphPreviewCandidate&)const=default;
};
inline bool previewVoiceFrame(std::span<const uint8_t> v){
 if(!sy85::validSessionVoice(v))return false;
 auto w=waves::reference(v);
 return w.preset()&&(w.bankFlags&~4)==0&&w.number>=1&&w.number<=244;
}
struct PreviewDependency{dep::Slot slot;Bytes expected;};
inline std::optional<std::vector<PreviewDependency>> performancePreviewReads(const GraphPreviewCandidate& p){
 const auto& b=p.buffer;using F=pf::Field;
 if(!pf::capture(b)||!pf::layout(b)||p.dependencies.size()>4||(p.referenceLayers&0xf0))return {};
 std::vector<PreviewDependency> reads;size_t index=0;bool playable=false;
 for(int l=0;l<4;++l){
  const bool reference=(p.referenceLayers&(1<<l))!=0;
  if(!pf::value(b,l,F::enabled)){if(reference)return {};continue;}
  if(pf::internalBank(b,l)){
   const dep::Slot slot{dep::Kind::voice,pf::value(b,l,F::bank)-1,pf::value(b,l,F::program)};
   if(reference)reads.push_back({slot,{}});
   else{
    if(index>=p.dependencies.size())return {};
    const auto& v=p.dependencies[index++];
    if(!dep::matchesStoredReply(v,slot)||!previewVoiceFrame(v))return {};
    reads.push_back({slot,v});
   }
  }else if(!reference||!pf::factoryReferenceBank(b,l))return {};
  playable|=p.note>=pf::value(b,l,F::noteLow)&&p.note<=pf::value(b,l,F::noteHigh)&&
            p.velocity>=pf::value(b,l,F::velLow)&&p.velocity<=pf::value(b,l,F::velHigh);
 }
 if(!playable||index!=p.dependencies.size())return {};
 // Repeated identical slot reads add delay but no additional verification.
 std::vector<PreviewDependency> unique;
 for(auto& read:reads){
  auto seen=std::find_if(unique.begin(),unique.end(),[&](const auto& d){return d.slot==read.slot;});
  if(seen==unique.end())unique.push_back(read);
  else if(seen->expected.empty())seen->expected=read.expected;
  else if(!read.expected.empty()&&seen->expected!=read.expected)return {};
 }
 return unique;
}
inline bool validGraphPreview(const GraphPreviewCandidate& p){
 if(p.note<0||p.note>127||p.velocity<1||p.velocity>127)return false;
 const auto& b=p.buffer;
 if(sy85::validSessionVoice(b)&&b[2]==0&&b[30]==127&&b[31]==0){
  return p.dependencies.empty()&&!p.referenceLayers&&previewVoiceFrame(b);
 }
 return performancePreviewReads(p).has_value();
}
inline bool unchangedPreviewReference(const Graph& graph,Id sound,std::span<const uint8_t> raw,int l){
 const auto* node=graph.find(sound);const auto* asset=graph.get<Sound>(sound);
 if(!node||!asset||asset->waveform||!node->origin.unresolved||node->origin.profile!="SY85")return false;
 using F=pf::Field;
 if(pf::internalBank(raw,l)){
  const dep::Slot slot{dep::Kind::voice,pf::value(raw,l,F::bank)-1,pf::value(raw,l,F::program)};
  // Ambiguous backup or mismatched address is not a missing reference.
  const auto label=dep::slotName(slot)+" | Missing backup";
  return node->origin.native.empty()&&
   (node->origin.locator.starts_with(label)||node->origin.locator.find(" | "+label)!=std::string::npos);
 }
 if(!pf::factoryReferenceBank(raw,l)||node->origin.native.size()!=pf::layerStride)return false;
 const auto off=pf::layerOffset(l);const auto& v=node->origin.native;
 return v[0]==raw[off]&&v[1]==raw[off+1]&&v[3]==raw[off+3];
}
inline std::optional<GraphPreviewCandidate> graphPreviewCandidate(const HierarchyView& view){
 const auto f=view.selection().focus;auto b=view.branch();
 const bool instrument=f==Focus::track||f==Focus::instrument||(f==Focus::root&&!view.tracks());
 if(!instrument&&f!=Focus::layer&&f!=Focus::sound&&f!=Focus::waveform)return {};
 GraphPreviewCandidate p;
 if(instrument)if(auto* raw=performanceMixSource(view.project().graph,b.instrument)){
  if(raw->at(2)!=0||!view.layers())return {};
  p.buffer=pf::editBuffer(*raw);
  using F=pf::Field;
  bool first=true;
  for(int l=0;l<4;++l){
   const auto& layer=view.layers()->layers[l];
   if(layer.enabled!=bool(pf::value(*raw,l,F::enabled)))return {};
   if(!layer.enabled)continue;
   if(layer.low!=pf::value(*raw,l,F::noteLow)||layer.high!=pf::value(*raw,l,F::noteHigh)||
      layer.velocityLow!=pf::value(*raw,l,F::velLow)||layer.velocityHigh!=pf::value(*raw,l,F::velHigh))return {};
   HierarchyView child(view.project(),view.selection());child.selectLayer(l);child.focus(Focus::sound);
   const auto* v=soundParameterSource(view.project().graph,layer.sound);
   if(v&&!voiceAuditionCandidate(child).empty()&&pf::internalBank(*raw,l))p.dependencies.push_back(*v);
   else if(unchangedPreviewReference(view.project().graph,layer.sound,*raw,l))p.referenceLayers|=uint8_t(1<<l);
   else return {};
   if(first){first=false;
    p.note=std::clamp(60,int(layer.low),int(layer.high));
    p.velocity=std::clamp(90,int(layer.velocityLow),int(layer.velocityHigh));
   }
  }
  return validGraphPreview(p)?std::optional<GraphPreviewCandidate>(p):std::nullopt;
 }
 HierarchyView child(view.project(),view.selection());
 if(instrument){
  if(!view.layers()||!view.layers()->layers[0].enabled||
     std::any_of(view.layers()->layers.begin()+1,view.layers()->layers.end(),[](const auto& layer){return layer.enabled;}))return {};
  child.selectLayer(0);
 }
 child.focus(Focus::sound);p.buffer=voiceAuditionCandidate(child);
 return validGraphPreview(p)?std::optional<GraphPreviewCandidate>(p):std::nullopt;
}
class GraphEditSession {
public:
 enum class Phase {idle,preSetup,preSetupReply,preMixer,preMixerReply,parentRead,parentReply,targetRead,targetReply,dependencyRead,dependencyReply,
  modePress,modeRelease,capture,captureReply,exitPress,exitRelease,stage,stageRead,stageReply,live,
  repeatRead,repeatReply,repeatStage,closeRead,closeReply,restore,restoreRead,restoreReply,songPress,songRelease,postSetup,postSetupReply,postMixer,postMixerReply,done,failed};
private:
 Phase phase_=Phase::idle,afterExit=Phase::idle;
 GraphEditTarget target_{{dep::Kind::voice,0,0},{},{}};
 Bytes mixer_,candidate_,original_,desired_,shadow_,gesture_;
 std::vector<Bytes> history_;size_t cursor_=0;
 std::deque<std::pair<Bytes,uint64_t>> echoes_;
 struct ReadbackMismatch {std::string phase;Bytes expected,actual;bool valid;};
 std::vector<ReadbackMismatch> mismatches_;
 unsigned closeRetries_=0;
 static constexpr unsigned maxCloseRetries=2;
 void noteMismatch(const char* phase,const Bytes& expected,std::span<const uint8_t> actual,bool valid){
  // Retain full frames, including checksum and framing, for offline diagnosis.
  if(mismatches_.size()<maxCloseRetries+3)
   mismatches_.push_back({phase,expected,Bytes(actual.begin(),actual.end()),valid});
 }
 uint64_t due=0,deadline=0;
 bool closing_=false,switched_=false,written_=false,restored_=false,dragging_=false;
 int held_=0;
 bool previewOnly_=false,dependencyMismatch_=false;
 std::vector<PreviewDependency> dependencies_;size_t dependencyIndex_=0;
 bool hardwareReferences_=false;
 std::optional<GraphPreviewCandidate> repeat_;
 bool repeatRejected_=false;
 const char* reason_="";
 void next(Phase p,uint64_t now,uint64_t delay=0){phase_=p;due=now+delay;deadline=due+3000;}
 void exitThen(Phase p,uint64_t now){afterExit=p;next(Phase::exitPress,now,200);}
 void record(const Bytes& before){
  if(before==desired_)return;
  history_.resize(cursor_+1);history_.push_back(desired_);
  if(history_.size()>65)history_.erase(history_.begin());
  cursor_=history_.size()-1;
 }
 Bytes bufferRequest()const{return performance()?pf::request():requestVoice();}
 bool validBuffer(std::span<const uint8_t> b,uint64_t now)const{
  return performance()?pf::capture(b)&&pf::layout(b):matchesVoiceReadback(b,deadline,now);
 }
 static bool equal(std::span<const uint8_t> a,std::span<const uint8_t> b){return std::ranges::equal(a,b);}
 bool setDesired(std::optional<Bytes> b){
  if(previewOnly_||!editing()||!b)return false;auto old=desired_;desired_=std::move(*b);if(!dragging_)record(old);return true;
 }
 // Determine a single safe delta; reject any unrepresented changes first.
 std::optional<std::pair<Bytes,Bytes>> delta()const{
  if(performance()){
   if(!pf::liveDifference(shadow_,desired_))return {};
   for(size_t i=0;i<pf::liveFields.size();++i){
    const auto f=pf::liveFields[i];auto v=pf::wireValue(desired_,f);if(v==pf::wireValue(shadow_,f))continue;
    auto next=shadow_;pf::putWire(next,f,v);pf::checksum(next);
    if(pf::layout(next))return std::pair{pf::livePacket(i,v),std::move(next)};
   }
  }else{
   auto check=shadow_;
   for(size_t i=0;i<std::size(parameters);++i)if(soundParameterAllowed(int(i))){
    auto& p=parameters[i];int v=desired_[p.offset];if(v==check[p.offset])continue;
    if(v<p.minimum||v>p.maximum||check[p.offset]<p.minimum||check[p.offset]>p.maximum)return {};
    updateParameter(check,p,v);
   }
   if(check!=desired_)return {};
   for(size_t i=0;i<std::size(parameters);++i)if(soundParameterAllowed(int(i))){
    auto& p=parameters[i];int value=desired_[p.offset];if(value==shadow_[p.offset])continue;
    auto b=soundParameterEdit(shadow_,int(i),value);
    if(b)return std::pair{parameterChange(p,value),std::move(*b)};
   }
  }
  return {};
 }
 template<class Send>bool transmit(const Bytes& frame,uint64_t now,Send send){
  if(frame.empty()||!send(frame)){fail("MIDI command rejected; no further writes");return false;}
  if(frame.size()==11){echoes_.emplace_back(frame,now+1600);while(echoes_.size()>32)echoes_.pop_front();}
  return true;
 }
public:
 bool previewOnly()const{return previewOnly_;}
 bool hardwareReferences()const{return hardwareReferences_;}
 bool dependencyMismatch()const{return dependencyMismatch_;}
 bool repeatRejected()const{return repeatRejected_;}
 bool active()const{return phase_!=Phase::idle&&phase_!=Phase::done&&phase_!=Phase::failed;}
 bool editing()const{return phase_==Phase::live&&!closing_;}
 bool performance()const{return target_.slot.kind==dep::Kind::performance;}
 bool verified()const{return phase_==Phase::done;}
 bool written()const{return written_;}
 bool restored()const{return restored_;}
 bool switched()const{return switched_;}
 bool closing()const{return closing_;}
 int held()const{return held_;}
 Phase phase()const{return phase_;}
 const char* reason()const{return reason_;}
 const Bytes& desired()const{return desired_;}
 const Bytes& original()const{return original_;}
 std::string readbackReport()const{
  if(mismatches_.empty())return {};
  std::ostringstream out;
  out<<"SY85 Studio graph session readback | "<<(performance()?"Performance":"Voice")
     <<" | "<<(previewOnly_?"Project preview":dep::slotName(target_.slot))<<" | "<<dep::patchName(target_.stored)
     <<"\nResult: "<<reason_<<"\nClose read-only retries: "<<closeRetries_<<"\n";
  auto hex=[&](const Bytes& b){
   for(auto v:b)out<<std::hex<<std::uppercase<<std::setw(2)<<std::setfill('0')<<unsigned(v)<<' ';
   out<<std::dec<<'\n';
  };
  for(size_t n=0;n<mismatches_.size();++n){
   const auto& m=mismatches_[n];
   out<<"\nReadback "<<n+1<<" | "<<m.phase<<" | valid edit-buffer reply: "<<(m.valid?"yes":"no")
      <<" | expected "<<m.expected.size()<<" bytes, received "<<m.actual.size()<<" bytes\n";
   for(size_t i=0;i<std::min(m.expected.size(),m.actual.size());++i)if(m.expected[i]!=m.actual[i]){
    out<<"Offset "<<i;
    if(!performance())for(const auto& p:parameters)if(size_t(p.offset)==i)out<<" ("<<p.name<<", parameter "<<p.number<<')';
    if(i+2==m.expected.size())out<<" (checksum)";
    out<<": expected "<<unsigned(m.expected[i])<<", received "<<unsigned(m.actual[i])<<'\n';
   }
   out<<"Expected: ";hex(m.expected);out<<"Received: ";hex(m.actual);
  }
  out<<"\nRecent transmitted parameter/key packets:\n";
  for(const auto& e:echoes_)hex(e.first);
  return out.str();
 }
 const GraphEditTarget& target()const{return target_;}
 bool begin(GraphEditTarget target,std::span<const uint8_t> mixer,uint64_t now){
  if(active()||!multi::valid(mixer)||mixer[2]!=0||!dep::matchesStoredReply(target.stored,target.slot))return false;
  if(!target.parent.empty()){
   auto p=dep::address(target.parent);
   if(!p||p->kind!=dep::Kind::performance||target.slot.kind!=dep::Kind::voice||!dep::matchesStoredReply(target.parent,*p))return false;
  }
  target_=std::move(target);
  previewOnly_=dependencyMismatch_=hardwareReferences_=false;dependencies_.clear();dependencyIndex_=0;
  candidate_=performance()?pf::editBuffer(target_.stored):editVoice(target_.stored,target_.stored[211]);
  return reset(mixer,now);
 }
 bool beginPreview(const GraphPreviewCandidate& p,std::span<const uint8_t> mixer,uint64_t now){
  if(active()||!multi::valid(mixer)||mixer[2]!=0||!validGraphPreview(p))return false;
  target_={{pf::capture(p.buffer)?dep::Kind::performance:dep::Kind::voice,0,0},p.buffer,{}};
  candidate_=p.buffer;dependencies_=pf::capture(p.buffer)?*performancePreviewReads(p):std::vector<PreviewDependency>{};dependencyIndex_=0;
  hardwareReferences_=p.referenceLayers!=0;
  previewOnly_=true;dependencyMismatch_=false;
  return reset(mixer,now);
 }
private:
 bool reset(std::span<const uint8_t> mixer,uint64_t now){
  mixer_.assign(mixer.begin(),mixer.end());
  original_.clear();desired_.clear();shadow_.clear();gesture_.clear();history_.clear();echoes_.clear();mismatches_.clear();closeRetries_=0;cursor_=0;
  repeat_.reset();repeatRejected_=false;
  closing_=switched_=written_=restored_=dragging_=false;held_=0;reason_="";next(Phase::preSetup,now);return true;
 }
public:
 void fail(const char* reason){if(active()){phase_=Phase::failed;reason_=reason;}}
 bool beginGesture(std::span<const uint8_t> expected){
  if(previewOnly_||!editing()||dragging_||!equal(expected,desired_))return false;gesture_=desired_;dragging_=true;return true;
 }
 void endGesture(){if(dragging_){dragging_=false;record(gesture_);gesture_.clear();}}
 bool voice(int index,int value){return !performance()&&editing()&&setDesired(soundParameterEdit(desired_,index,value));}
 bool perf(PerformanceParameter key,int value){
  if(!performance()||!editing()||performanceSwitch(key))return false;
  auto b=performanceMixEdit(desired_,key,value);
  return b&&pf::liveDifference(desired_,*b)&&setDesired(std::move(b));
 }
 bool keyRange(int layer,int low,int high){
  return performance()&&editing()&&setDesired(performanceKeyRangeEdit(desired_,layer,low,high));
 }
 bool canHistory(bool redo)const{return !previewOnly_&&editing()&&!dragging_&&(redo?cursor_+1<history_.size():cursor_>0);}
 bool history(bool redo){if(!canHistory(redo))return false;if(redo)++cursor_;else --cursor_;desired_=history_[cursor_];return true;}
 // Retain the captured original buffer and mode. Verify the current
 // preview before replacing it; each Performance's dependencies are checked.
 bool repeatPreview(const GraphPreviewCandidate& p,uint64_t now){
  if(!previewOnly_||!editing()||!validGraphPreview(p)||performance()!=bool(pf::capture(p.buffer)))return false;
  if(!performance()&&p.buffer==shadow_)return true;
  repeat_=p;repeatRejected_=false;
  dependencies_=performance()?*performancePreviewReads(p):std::vector<PreviewDependency>{};dependencyIndex_=0;
  next(dependencies_.empty()?Phase::repeatRead:Phase::dependencyRead,now);
  return true;
 }
 bool close(uint64_t now){if(!editing())return false;endGesture();closing_=true;deadline=now+5000;return true;}
 bool echo(std::span<const uint8_t> b,uint64_t now)const{
  return std::any_of(echoes_.begin(),echoes_.end(),[&](const auto& e){return now<=e.second&&equal(b,e.first);});
 }
 template<class Send,class Backup,class Keep>void tick(uint64_t now,bool current,bool drained,Send send,Backup backup,Keep keep){
  if(!active())return;
  if(!current){fail("MIDI connection or local Song changed");return;}
  if((phase_!=Phase::live||closing_)&&now>deadline){fail("Session read or MIDI queue timed out");return;}
  if(now<due||!drained)return;
  auto step=[&](const Bytes& frame,Phase p,uint64_t delay=0){
   if(!transmit(frame,now,send))return false;next(p,now,delay);return true;
  };
  switch(phase_){
   case Phase::preSetup:step(songsetup::request(),Phase::preSetupReply);break;
   case Phase::preMixer:step(multi::request(mixer_[31]),Phase::preMixerReply);break;
   case Phase::parentRead:step(dep::storedRequest(*dep::address(target_.parent)),Phase::parentReply);break;
   case Phase::targetRead:step(dep::storedRequest(target_.slot),Phase::targetReply);break;
   case Phase::dependencyRead:step(dep::storedRequest(dependencies_[dependencyIndex_].slot),Phase::dependencyReply);break;
   case Phase::modePress:if(step(remotePatchMode(performance(),true),Phase::modeRelease,100)){held_=performance()?11:12;switched_=true;}break;
   case Phase::modeRelease:if(step(remotePatchMode(performance(),false),Phase::capture,500))held_=0;break;
   case Phase::capture:step(bufferRequest(),Phase::captureReply);break;
   case Phase::exitPress:if(step(remoteExit(true),Phase::exitRelease,100))held_=25;break;
   case Phase::exitRelease:if(step(remoteExit(false),afterExit,250))held_=0;break;
   case Phase::stage:
    if(!backup(original_)){fail("Original edit-buffer recovery file could not be saved");break;}
    if(original_==candidate_){desired_=shadow_=candidate_;history_={candidate_};next(Phase::live,now);break;}
    if(step(candidate_,Phase::stageRead,650))written_=true;break;
   case Phase::repeatRead:step(bufferRequest(),Phase::repeatReply);break;
   case Phase::repeatStage:
    if(candidate_==shadow_){history_={candidate_};next(Phase::live,now);break;}
    if(step(candidate_,Phase::stageRead,650))written_=true;break;
   case Phase::stageRead:step(bufferRequest(),Phase::stageReply);break;
   case Phase::live:
    if(shadow_!=desired_){
     auto d=delta();if(!d){fail("Edit cannot be represented by verified live parameter commands");break;}
     if(transmit(d->first,now,send)){shadow_=std::move(d->second);written_=true;due=now+25;}
    }else if(closing_)next(Phase::closeRead,now,650);
    break;
   case Phase::closeRead:step(bufferRequest(),Phase::closeReply);break;
   case Phase::restore:
    if(desired_!=candidate_&&!keep(desired_)){fail("Edited copy could not be saved; original recovery file retained");break;}
    if(original_==desired_){restored_=true;exitThen(Phase::songPress,now);break;}
    step(original_,Phase::restoreRead,650);break;
   case Phase::restoreRead:step(bufferRequest(),Phase::restoreReply);break;
   case Phase::songPress:if(step(remoteSong(true),Phase::songRelease,100))held_=13;break;
   case Phase::songRelease:if(step(remoteSong(false),Phase::postSetup,500))held_=0;break;
   case Phase::postSetup:step(songsetup::request(),Phase::postSetupReply);break;
   case Phase::postMixer:step(multi::request(mixer_[31]),Phase::postMixerReply);break;
   default:break;
  }
 }
 bool receive(std::span<const uint8_t> raw,uint64_t now){
  if(!active()||raw.size()<16||(phase_!=Phase::live&&now>deadline))return false;
  const auto kind=[&](char a,char b){return raw[14]==a&&raw[15]==b;};
  if((phase_==Phase::preSetupReply||phase_==Phase::postSetupReply)&&kind('S','S')){
   auto song=songsetup::selected(raw);
   if(!song||*song!=mixer_[31])fail("Selected Song does not match the Arrangement");
   else next(phase_==Phase::preSetupReply?Phase::preMixer:Phase::postMixer,now,200);
   return true;
  }
  if((phase_==Phase::preMixerReply||phase_==Phase::postMixerReply)&&kind('M','U')){
   if(!multi::matches(raw,mixer_[31],deadline,now)||!equal(raw,mixer_))fail("Song mixer changed; no mixer restoration write attempted");
   else if(phase_==Phase::preMixerReply)next(previewOnly_?(dependencies_.empty()?Phase::modePress:Phase::dependencyRead):
    (target_.parent.empty()?Phase::targetRead:Phase::parentRead),now,200);
   else{phase_=Phase::done;reason_="Original edit buffer, Song number and mixer verified";}
   return true;
  }
  if(phase_==Phase::dependencyReply&&kind('V','C')){
   const auto& read=dependencies_[dependencyIndex_];
   if(!dep::matchesStoredReply(raw,read.slot)||!previewVoiceFrame(raw)||(!read.expected.empty()&&!equal(raw,read.expected))){
    if(repeat_){
     // New candidate was never sent; restore the already verified session.
     repeat_.reset();repeatRejected_=true;closing_=true;next(Phase::closeRead,now,650);
    }else{dependencyMismatch_=true;fail("Performance preview unavailable: an enabled Voice is unsupported or differs from the stored patch");}
   }else next(++dependencyIndex_==dependencies_.size()?(repeat_?Phase::repeatRead:Phase::modePress):Phase::dependencyRead,now,200);
   return true;
  }
  if(phase_==Phase::parentReply&&kind('P','F')){
   if(!equal(raw,target_.parent))fail("Stored Performance layer mapping changed; refresh its backup before editing");
   else next(Phase::targetRead,now,200);
   return true;
  }
  if(phase_==Phase::targetReply&&kind(performance()?'P':'V',performance()?'F':'C')){
   if(!equal(raw,target_.stored))fail("Stored patch differs from graph; refresh its backup before editing");
   else next(Phase::modePress,now,200);
   return true;
  }
  if(!kind(performance()?'P':'V',performance()?'F':'C'))return false;
  if(phase_==Phase::captureReply){
   if(!validBuffer(raw,now))fail("Original edit-buffer readback unavailable");
   else{original_.assign(raw.begin(),raw.end());exitThen(Phase::stage,now);}
   return true;
  }
  if(phase_==Phase::repeatReply){
   if(const bool valid=validBuffer(raw,now);!valid||!equal(raw,shadow_)){
    noteMismatch("repeat",shadow_,raw,valid);fail("Current audition buffer changed; no further writes");
   }else{
    candidate_=repeat_->buffer;hardwareReferences_=repeat_->referenceLayers!=0;
    repeat_.reset();exitThen(Phase::repeatStage,now);
   }
   return true;
  }
  if(phase_==Phase::stageReply){
   if(const bool valid=validBuffer(raw,now);!valid||!equal(raw,candidate_)){
    noteMismatch("stage",candidate_,raw,valid);fail("Selected patch readback mismatch; recovery file retained");
   }
   else{desired_=shadow_=candidate_;history_={candidate_};exitThen(Phase::live,now);}
   return true;
  }
  if(phase_==Phase::closeReply){
   if(const bool valid=validBuffer(raw,now);!valid||!equal(raw,desired_)){
    noteMismatch("close",desired_,raw,valid);
    // A read immediately after live edits can be stale. Request a fresh
    // buffer after settling; never treat a partial match as verified.
    if(closeRetries_<maxCloseRetries){++closeRetries_;next(Phase::closeRead,now,900);}
    else fail("Live edit readback mismatch after fresh reads; recovery file retained, no blind restore");
   }else exitThen(Phase::restore,now);
   return true;
  }
  if(phase_==Phase::restoreReply){
   if(const bool valid=validBuffer(raw,now);!valid||!equal(raw,original_)){
    noteMismatch("restore",original_,raw,valid);fail("Original edit buffer could not be verified; recovery file retained");
   }
   else{restored_=true;exitThen(Phase::songPress,now);}
   return true;
  }
  // A duplicated response while waiting for a new close request cannot
  // satisfy that request. An independently different dump still fails closed.
  if(phase_==Phase::closeRead&&closeRetries_&&!mismatches_.empty()&&equal(raw,mismatches_.back().actual))return true;
  // A different unsolicited edit buffer might indicate a hardware program
  // selection. Do not silently adopt it or overwrite it.
  if(switched_&&raw.size()>31&&raw[30]==127&&phase_!=Phase::songPress&&phase_!=Phase::songRelease&&
      phase_!=Phase::postSetup&&phase_!=Phase::postSetupReply&&phase_!=Phase::postMixer&&phase_!=Phase::postMixerReply){
   const Bytes* expected=nullptr;
   if(phase_==Phase::live||phase_==Phase::closeRead||phase_==Phase::restore||phase_==Phase::repeatRead||phase_==Phase::repeatStage||phase_==Phase::dependencyRead||phase_==Phase::dependencyReply)expected=&shadow_;
   else if(phase_==Phase::stage)expected=&original_;
   else if(phase_==Phase::stageRead)expected=&candidate_;
   else if(phase_==Phase::restoreRead)expected=&original_;
   else if(phase_==Phase::exitPress||phase_==Phase::exitRelease)
    expected=afterExit==Phase::stage||afterExit==Phase::songPress?&original_:afterExit==Phase::live?&candidate_:&desired_;
   if(expected&&!equal(raw,*expected)){fail("Unexpected edit buffer; no further writes");return true;}
  }
  return false;
 }
};
}
