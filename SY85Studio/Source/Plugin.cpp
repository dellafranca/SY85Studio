#include "DeferredBrowse.h"
#include "EditHistory.h"
#include <functional>
#include "UiScale.h"
#include "WorkspaceLayout.h"
#include <deque>
#include <array>
#include <cstring>
#include <juce_audio_utils/juce_audio_utils.h>
#include "WindowsWingPaint.h"
#include "StandaloneWing.h"
#include "StartupMotif.h"
#include <SY85PanelAssets.h>
#include "Codec.h"
#include "MidiRouting.h"
#include "MidiActivity.h"
#include "KeyActivity.h"
#include "LiveEditGate.h"
#include "BridgeFrame.h"
#include "BridgeLocation.h"
#include "BridgeState.h"
#include "BridgeSafety.h"
#include "AutomationVoice.h"
#include "BridgeClient.h"
#include "StudioLook.h"
#include "DeviceWindow.h"
#include "DependencyWindow.h"
#include "StudioCore/GraphEditSession.h"
#include "StudioCore/PatchBackup.h"
#include "StudioCore/ArrangementPlan.h"
#include "StudioCore/LegacyProject.h"
#include "InstrumentBrand.h"
#include "EditorLayout.h"
#include "InstrumentLCD.h"
#include "EnvelopeGraph.h"
#include "WaveformBrowser.h"
#include "LibrarianPanel.h"
#include "PerformancePanel.h"
#include "MultiPanel.h"
#include "EffectsPanel.h"
#include "RemoteExitSequence.h"
#include "SongSetupProbe.h"
#include "SongNavigation.h"
#include "HardwareBrowser.h"
#include "ContextBrowserPanel.h"
#include "HardwareFollow.h"
#include "SessionVoice.h"
#include "VoiceReadback.h"
#include "ProjectRecall.h"
#include "MultiProjectRecall.h"
#include "../Wave/sds_transport.hpp"
#include "../Wave/wav_export.hpp"
#include "../Wave/audition.hpp"
#include <atomic>
#include <tuple>
// Development branch UI label: numeric binary/plugin identity is unchanged.
static constexpr char studioDisplayVersion[]="2.0-dev.28";
class Editor;
class Processor final : public juce::AudioProcessor {
 juce::CriticalSection auditionLock;
 mutable juce::CriticalSection sessionLock;
 sy85::AutomationVoice sessionVoice;
 sy85::pf::Bytes performanceRaw;bool performanceActive=false;sy85::pf::FormatProof performanceProof;sy85::pf::LiveStream performanceLive;uint64_t performanceRecallGeneration=0;
 std::array<std::optional<sy85::ProgramSelect>,2> projectSlots{};
 sy85::multi::Bytes multiRaw,multiBackup;bool multiActive=false;std::atomic<bool> multiRouting{false};std::atomic<bool> graphSessionRouting{false};
 sy85::MidiActivityMailbox multiActivity;
 sy85::KeyActivity hostKeys,hardwareKeys;
 sy85::library::Collection patchLibrary; // editor/message thread only; never sent or placed in host state
 uint64_t sessionRevision=0,patchGeneration=0;
 std::array<juce::AudioParameterInt*,sy85::automationCount> hostParams{};
 std::atomic<bool> automationArmed{false};
 std::atomic<uint64_t> automationTxCount{0};
 sy85::ProjectRecall projectRecall;
 sy85::multi::ProjectRestore multiRecall;
 bool multiRecallProof=false;uint64_t multiRecallRevision=0;
 sy85::HardwareFollow recallFollow;
 uint64_t recallEpoch=0,recallRevision=0,recallStarted=0,recallRetryAt=0,recallSelectedAt=0;
 sy85::RecallStartup recallStartup;
 std::deque<juce::String> recallTrace;
 bool recallWasConnected=false,recallWasPrepared=false;
 void traceRecallLocked(const juce::String& message){
  if(recallTrace.size()>=96)recallTrace.pop_front();
  recallTrace.push_back("Recall @"+juce::String(juce::int64(clockMs()))+" ms | "+message);
 }
 void tracePhaseLocked(sy85::ProjectRecall::Phase prior){
  if(projectRecall.active()&&prior!=projectRecall.currentPhase())
   traceRecallLocked(sy85::ProjectRecall::phaseName(projectRecall.currentPhase()));
 }
 bool recallLaunchAttempted=false,reconnectVerificationPending=false;
 sy85::LiveEditGate hardware; // under sessionLock; explicit receive/send required
 sy85::BridgeClient bridgeClient{[this](juce::DatagramSocket* socket,bool connected,bool lost){automationTick(socket,connected,lost);}};
 sy85::ParameterValues parameterValues() const{
  sy85::ParameterValues v{};
  for(size_t i=0;i<v.size();++i)v[i]=hostParams[i]->get();
  return v;
 }
 void updateSnapshot(){
  if(sessionVoice.update(parameterValues(),automationArmed.load()))++sessionRevision;
 }
 void disarmLocked(){automationArmed=false;sessionVoice.clearPending();}
 static uint64_t clockMs(){return uint64_t(juce::Time::getMillisecondCounterHiRes());}
 sy85::pf::Bytes activePatchLocked(){updateSnapshot();return performanceActive?performanceRaw:sessionVoice.data();}
 void stopRecallLocked(const char* reason="cancelled"){
  reconnectVerificationPending=false;
  if(projectRecall.active()){traceRecallLocked(juce::String("Cancelled | ")+sy85::ProjectRecall::phaseName(projectRecall.currentPhase())+" | "+reason);projectRecall.cancel(reason);++recallRevision;bridgeClient.discardCommands();}
  if(multiRecall.active()){
   multiRecall.cancel(reason);bridgeClient.discardCommands();
   multiRecall.release(recallEpoch==midiEpoch()&&bridgeClient.ready(),[this](const auto& b){return bridgeClient.send(juce::MidiMessage(b.data(),int(b.size())));});
   traceRecallLocked(juce::String("Multi cancelled | ")+reason+(multiRecall.wrote()?" | Partial hardware changes possible":""));
   ++multiRecallRevision;++recallRevision;
  }
  if(multiRecallProof){multiRecallProof=false;++multiRecallRevision;}
  bridgeClient.setTransactionListening(false);
 }
 bool beginMultiRecallLocked(){
  if(standalone()||!multiActive||native.load()||getRouting()!=sy85::MidiRouting::hybrid)return false;
  multiRecallProof=false;++multiRecallRevision;
  if(!multiRecall.start(multiRaw,clockMs())){traceRecallLocked(juce::String("Multi recall not started | ")+multiRecall.reason());return false;}
  recallEpoch=midiEpoch();recallStarted=clockMs();recallRetryAt=recallStarted;recallLaunchAttempted=false;++recallRevision;
  recallStartup.arm(recallStarted);
  bridgeClient.clearCommands();bridgeClient.setTransactionListening(true);
  traceRecallLocked("Project Multi restore | Song "+juce::String(multiRecall.song()+1)+" | STOP, selection, verified mixer only");
  return true;
 }
 bool checkMultiProofLocked(){
  if(!multiRecallProof)return false;
  bool valid=bridgeClient.ready()&&recallEpoch==midiEpoch()&&multiActive&&multiRaw==multiRecall.actual();
  juce::Array<juce::MidiMessage> frames;bridgeClient.drain(frames);
  for(const auto& m:frames)multiRecall.observeVerified({m.getRawData(),size_t(m.getRawDataSize())});
  valid=valid&&multiRecall.result()==sy85::multi::ProjectRestore::Result::verified;
  if(!valid){multiRecallProof=false;++multiRecallRevision;bridgeClient.setTransactionListening(false);traceRecallLocked("Multi verification invalidated before editor opened | Local mixer retained");}
  return valid;
 }
 void serviceMultiRecallLocked(bool connected,bool lost){
  if(!multiRecall.active()){if(multiRecallProof)checkMultiProofLocked();return;}
  const bool link=connected&&!lost&&bridgeClient.ready();
  const auto prior=multiRecall.currentPhase();
  if(recallEpoch!=midiEpoch()||!multiActive||getRouting()!=sy85::MidiRouting::hybrid||native.load()||multiRaw!=multiRecall.saved())multiRecall.cancel("mode, routing, epoch or local mixer changed");
  else if(lost&&!multiRecall.waiting())multiRecall.cancel("MIDI lost after Multi recall started");
  juce::Array<juce::MidiMessage> frames;bridgeClient.drain(frames);
  const auto now=clockMs();
  if(link&&!multiRecall.waiting())for(const auto& m:frames){
   const auto b=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));
   if(multiRecall.active())multiRecall.receive(b,now);
   else if(multiRecall.result()==sy85::multi::ProjectRestore::Result::verified)multiRecall.observeVerified(b);
  }
  if(multiRecall.active()){
   const bool startup=multiRecall.waiting()?recallStartup.ready(now,auditionRate.load()>0,link):link;
   multiRecall.tick(now,link,startup,!bridgeClient.hasPendingUiCommands(),[this](const auto& b){return bridgeClient.send(juce::MidiMessage(b.data(),int(b.size())));});
  }
  if(multiRecall.active()){
   if(prior!=multiRecall.currentPhase())traceRecallLocked(sy85::multi::ProjectRestore::name(multiRecall.currentPhase()));
   return;
  }
  if(multiRecall.result()==sy85::multi::ProjectRestore::Result::verified&&link){
   multiRaw=multiRecall.actual();multiRecallProof=true;
   traceRecallLocked("Multi verified | Song number and supported mixer fields match; no bulk or sequence writes");
  }else{
   bridgeClient.discardCommands();
   multiRecall.release(link&&recallEpoch==midiEpoch(),[this](const auto& b){return bridgeClient.send(juce::MidiMessage(b.data(),int(b.size())));});
   traceRecallLocked(juce::String("Multi restore stopped | ")+multiRecall.reason()+" | Local mixer retained"+(multiRecall.wrote()?" | Partial hardware changes possible":""));
   bridgeClient.setTransactionListening(false);
  }
  ++multiRecallRevision;++recallRevision;
 }
 bool beginRecallLocked(bool write){
  if(standalone()||multiActive||native.load()||getRouting()!=sy85::MidiRouting::hybrid)return false;
  const auto raw=activePatchLocked();
  auto slot=projectSlots[performanceActive];
  if(write&&!slot)slot=sy85::ProgramSelect{performanceActive,0,0,uint8_t(programChannel())};
  if(!projectRecall.start(raw,performanceActive,slot,write,clockMs())){traceRecallLocked(juce::String("Recall not started | ")+projectRecall.failureReason());return false;}
  recallFollow.reset();recallEpoch=midiEpoch();recallStarted=clockMs();recallRetryAt=recallStarted;recallSelectedAt=0;recallLaunchAttempted=false;++recallRevision;
  recallStartup.arm(recallStarted);recallWasConnected=false;recallWasPrepared=false;
  traceRecallLocked(juce::String(write?"Project restore":"Read-only reconnect")+(performanceActive?" | Performance":" | Voice"));
  if(slot)traceRecallLocked("Saved reference | bank "+juce::String(int(slot->bank)+1)+" | slot "+juce::String(int(slot->slot)+1)+" | channel "+juce::String(int(slot->channel)));
  disarmLocked();hardware.reset();performanceProof.reset();performanceLive.disarm();
  bridgeClient.clearCommands();bridgeClient.setTransactionListening(true);
  return true;
 }
 void serviceRecallLocked(bool connected,bool lost){
  // Loss of a live connection can only trigger read-only verification. Never
  // repeat a partially completed project restoration on the next connection.
  if(lost&&!projectRecall.active()&&(hardware.active()||performanceLive.active()))reconnectVerificationPending=true;
  if(!projectRecall.active()&&connected&&!lost&&reconnectVerificationPending){
   reconnectVerificationPending=false;beginRecallLocked(false);
  }
  if(!projectRecall.active())return;
  if(lost&&projectRecall.restoring()&&!projectRecall.waiting()){
   projectRecall.cancel("MIDI lost after selection; no automatic write retry");reconnectVerificationPending=true;
  }
  using R=sy85::ProjectRecall::Result;
  if(recallEpoch!=midiEpoch()||multiActive||performanceActive!=projectRecall.performance()||
     getRouting()!=sy85::MidiRouting::hybrid||native.load())projectRecall.changed("mode, routing or session epoch changed");
  else if(sy85::ProjectRecall::normalise(activePatchLocked(),performanceActive)!=projectRecall.expected())
   projectRecall.changed("local snapshot changed during recall");
  juce::Array<juce::MidiMessage> frames;bridgeClient.drain(frames);
  const bool link=connected&&!lost&&bridgeClient.ready();
  const bool prepared=auditionRate.load()>0;
  if(link!=recallWasConnected){recallWasConnected=link;traceRecallLocked(link?"MIDI handshake ready":"MIDI handshake lost");}
  if(prepared!=recallWasPrepared){recallWasPrepared=prepared;traceRecallLocked(prepared?"Host audio prepared":"Host audio suspended");}
  // Ignore stale input before the initial selection; after selection, a foreign
  // program change or parameter edit invalidates the transaction.
  if(projectRecall.active()&&link&&!projectRecall.waiting()){
   const auto now=clockMs();
   for(const auto& m:frames){
    if(!projectRecall.active())break;
    const auto b=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));
    const auto prior=projectRecall.currentPhase();
    if(m.isSysEx()){
     if(b.size()==11&&b[1]==0x43&&b[3]==0x29&&b[4]<=2)projectRecall.changed("hardware parameter edit during recall");
     else {
      if(prior==sy85::ProjectRecall::Phase::verify && sy85::ProjectRecall::normalise(b,projectRecall.performance()).size()==projectRecall.expected().size()){
       auto actual=sy85::ProjectRecall::normalise(b,projectRecall.performance());
       auto diff=std::mismatch(actual.begin(),actual.end(),projectRecall.expected().begin());
       if(diff.first!=actual.end())traceRecallLocked("Readback first difference at byte "+juce::String(int(diff.first-actual.begin()))+" | received "+juce::String(int(*diff.first))+" | expected "+juce::String(int(*diff.second)));
      }
      projectRecall.receive(b,now);
      tracePhaseLocked(prior);
     }
    }else{
     const auto slot=projectRecall.slot();
     const auto ch=slot?slot->channel:uint8_t(programChannel());
     const bool ownPc=slot&&recallSelectedAt&&now-recallSelectedAt<=1500&&m.isProgramChange()&&m.getChannel()==ch&&m.getProgramChangeNumber()==slot->slot;
     if(recallFollow.input(b,ch,now)||(m.isProgramChange()&&m.getChannel()==ch&&!ownPc))projectRecall.changed("external hardware program selection during recall");
    }
   }
  }
  if(projectRecall.active()){
   const auto now=clockMs();
   const auto prior=projectRecall.currentPhase();
   const bool ready=projectRecall.restoring()&&projectRecall.waiting()?recallStartup.ready(now,prepared,link):link;
   projectRecall.tick(now,ready,
     [this](const auto& b){
      const bool ok=bridgeClient.send(juce::MidiMessage(b.data(),int(b.size())));
      traceRecallLocked(juce::String(ok?"TX queued | ":"TX rejected | ")+juce::String(int(b.size()))+" bytes | "+sy85::ProjectRecall::phaseName(projectRecall.currentPhase()));
      return ok;
     },
     [this](const auto& p){
      recallSelectedAt=clockMs();recallFollow.expectEcho(p,recallSelectedAt);
      const bool ok=bridgeClient.selectProgram(p);
      traceRecallLocked(juce::String(ok?"TX program selection queued":"TX program selection rejected")+" | bank "+juce::String(int(p.bank)+1)+" | slot "+juce::String(int(p.slot)+1)+" | ch "+juce::String(int(p.channel)));
      return ok;
     });
   tracePhaseLocked(prior);
  }
  if(projectRecall.active())return;
  if(projectRecall.result()==R::verified&&connected&&!lost){
   if(performanceActive){
    if(performanceProof.verify(projectRecall.expected()))performanceLive.arm(performanceRaw);
   }else markHardwareReady(true);
  }else{
   bridgeClient.discardCommands();
   if(projectRecall.needsRelease()&&connected&&!lost&&recallEpoch==midiEpoch()){
    const auto b=sy85::remoteExit(false);bridgeClient.send(juce::MidiMessage(b.data(),int(b.size())));
   }
   projectRecall.released();disarmLocked();hardware.reset();performanceProof.reset();performanceLive.disarm();
  }
  if(projectRecall.result()==R::verified)traceRecallLocked(hardware.active()||performanceLive.active()?"Verified | Live editing enabled":"Verified reply | Live authority not established");
  else traceRecallLocked(juce::String("Stopped | ")+projectRecall.endedAt()+" | "+projectRecall.failureReason()+" | Local patch retained");
  ++recallRevision;bridgeClient.setTransactionListening(false);
 }
 void serviceRecallTransport(){
  // The same non-real-time worker owns headless acquisition and retry.
  // Do not depend on a message-thread timer or an open editor.
  uint64_t launchRevision=0;
  {
   juce::ScopedLock guard(sessionLock);
   if(!(projectRecall.active()&&projectRecall.waiting())&&!(multiRecall.active()&&multiRecall.waiting()))return;
   auto now=clockMs();
   if(!bridgeClient.requested()){
    bridgeClient.configure(true);recallRetryAt=now;traceRecallLocked("MIDI connection requested");
   }
   const auto status=bridgeClient.getStatus();
   if(status==sy85::BridgeClient::Status::busy||status==sy85::BridgeClient::Status::unavailable){
    if(now-recallRetryAt>=2000){
     recallRetryAt=now;bridgeClient.configure(true);traceRecallLocked("Retrying MIDI lease");
    }
    return;
   }
   if(bridgeClient.ready()||recallLaunchAttempted||now-recallStarted<1000)return;
   recallLaunchAttempted=true;launchRevision=recallRevision;
   traceRecallLocked("Launching bundled MIDI helper");
  }
  auto exe=sy85::bridgeExecutable();
  const bool exists=exe.existsAsFile();
  const bool launched=exists&&exe.startAsProcess("--auto");
  juce::ScopedLock guard(sessionLock);
  if(launchRevision==recallRevision)traceRecallLocked(launched?"Helper launch requested":exists?"Helper launch failed":"Bundled helper missing");
 }
 void automationTick(juce::DatagramSocket* socket,bool connected,bool lost){
  serviceRecallTransport();
  juce::ScopedLock guard(sessionLock);
  serviceMultiRecallLocked(connected,lost);
  serviceRecallLocked(connected,lost);
  if(!projectRecall.active()&&!multiRecall.active()&&!multiRecallProof&&!bridgeClient.isUiListening()){
   const bool live=!lost&&connected&&(hardware.active()||performanceLive.active());
   bridgeClient.setTransactionListening(live||reconnectVerificationPending);
   if(live){
    juce::Array<juce::MidiMessage> frames;bridgeClient.drain(frames);
    for(const auto& m:frames){
     auto b=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));
     // Any observed external selection/parameter edit while the UI is absent
     // invalidates authority. A new explicit read can re-establish it.
     bool patchEdit=b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[3]==0x29&&b[4]<=2;
     if(patchEdit&&!performanceActive&&b[4]==2&&b[2]==0x10&&b[5]==0&&b[8]==0){
      for(const auto& p:sy85::parameters)if(p.number==b[6]*128+b[7]&&sessionVoice.loaded()&&sessionVoice.data()[p.offset]==b[9]){patchEdit=false;break;}
     }
     if(sy85::selectionByte(b)||patchEdit){
      disarmLocked();hardware.reset();performanceProof.reset();performanceLive.disarm();bridgeClient.setTransactionListening(false);break;
     }
    }
   }
  }
  if(lost){performanceProof.reset();performanceLive.disarm();}
  if(lost||(!connected&&automationArmed.load())){disarmLocked();hardware.reset();}
  if(getRouting()!=sy85::MidiRouting::hybrid||native.load())disarmLocked();
  updateSnapshot();
  if(!bridgeClient.isListening()&&!automationArmed.load()&&!performanceLive.active()&&bridgeClient.requested())bridgeClient.configure(false);
  if(!connected||!socket||!automationArmed.load()||bridgeClient.hasPendingUiCommands())return;
  // At most three 11-byte messages every 25ms (under half MIDI wire capacity).
  for(const auto change:sessionVoice.take(3)){
   if(!automationArmed.load()||!bridgeClient.ready())break;
   auto b=sy85::parameterChange(sy85::parameters[change.index],change.value);
   if(socket->write("127.0.0.1",45885,b.data(),int(b.size()))!=int(b.size())){
    disarmLocked();hardware.reset();break;
   }
   ++automationTxCount;
  }
 }

 // Standalone launch audio is independent of patch state, MIDI and audition.
 sy85::startup::Player startupPlayer;
 bool startupSound=true; // message-thread preference only
 static juce::File startupSoundFile(){
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
   .getChildFile("SY85 Studio").getChildFile("startup-sound.txt");
 }
 void loadStartupSound(){
  if(!standalone())return;
  const auto file=startupSoundFile();
  if(file.existsAsFile())startupSound=file.loadFileAsString().trim()=="on";
  if(!startupSound)startupPlayer.cancel();
 }
 void mixStartup(juce::AudioBuffer<float>& audio)noexcept{
  if(!standalone())return;
  const int channels=std::min(audio.getNumChannels(),getTotalNumOutputChannels());
  if(channels>0)startupPlayer.mix(audio.getWritePointer(0),channels>1?audio.getWritePointer(1):nullptr,audio.getNumSamples());
 }
 std::unique_ptr<sy85::Audition> audition;
 std::optional<sy85::WaveReference> auditionWave;
 std::atomic<double> auditionRate{0};
 std::atomic<uint64_t> transportEpoch{0};
 std::atomic<bool> native{false};
 std::atomic<bool> followEnabled{true};
 std::atomic<int> followChannel{1};
 std::atomic<sy85::MidiRouting> routingMode{sy85::MidiRouting::host};
 juce::CriticalSection midiQueueLock;
 juce::MidiBuffer incomingSysEx, outgoingSysEx;
 sy85::NoteClock testNote;
 std::atomic<uint32_t> previewTrace{0};
 bool multiTestNote=false;
public:
 sy85::ui::WorkspacePreferences workspace; // message-thread UI only, independent per processor
 sy85::library::Collection& library(){return patchLibrary;}
 void rememberSlot(sy85::ProgramSelect p){juce::ScopedLock guard(sessionLock);if(p.valid())projectSlots[p.performance]=p;}
 void forgetSlot(bool perf){juce::ScopedLock guard(sessionLock);projectSlots[perf].reset();}
 auto recalledSlots(){juce::ScopedLock guard(sessionLock);return projectSlots;}
 struct PerformanceSnapshot{sy85::pf::Bytes raw;bool active,confirmed,live;uint64_t recallGeneration;};
 PerformanceSnapshot readPerformance(){juce::ScopedLock guard(sessionLock);return {performanceRaw,performanceActive,performanceProof.confirmed(),performanceLive.active(),performanceRecallGeneration};}
 void setPerformanceActive(bool active){juce::ScopedLock guard(sessionLock);if(multiRecall.active()||multiRecallProof)stopRecallLocked("Mode changed");reconnectVerificationPending=false;multiActive=false;multiRouting=false;if(performanceActive!=active)performanceLive.disarm();performanceActive=active;if(active){disarmLocked();hardware.reset();}}
 struct MultiSnapshot{sy85::multi::Bytes raw;bool active;};
 sy85::multi::Bytes readMultiBackup(){juce::ScopedLock guard(sessionLock);return multiBackup;}
 bool replaceMultiBackup(sy85::multi::Bytes b,uint64_t epoch){
  if(!sy85::multi::dependencies::validArchive(b))return false;
  juce::ScopedLock guard(sessionLock);if(!multiActive||midiEpoch()!=epoch)return false;
  multiBackup=std::move(b);return true;
 }
 // A backup is project metadata, independent of the current hardware mode.
 // Never reconstruct state via setStateInformation: that would recall patches.
 bool replaceGraphBackup(sy85::multi::Bytes bytes,uint64_t epoch,const juce::MemoryBlock& expected){
  juce::ScopedLock guard(sessionLock);
  juce::MemoryBlock current;getStateInformation(current);
  auto span=[](const juce::MemoryBlock& b){return std::span<const uint8_t>(static_cast<const uint8_t*>(b.getData()),b.getSize());};
  if(!sy85::studio::mayReplacePatchBackup(span(expected),span(current),bytes,epoch==midiEpoch(),recallBusy()))return false;
  multiBackup=std::move(bytes);return true;
 }
 // Prevent an editor's in-flight read or queued edit crossing a host recall.
 template<class F> bool withMultiAuthority(uint64_t epoch,F action){
  juce::ScopedLock guard(sessionLock);if(!multiActive||midiEpoch()!=epoch||multiRecall.active()||multiRecallProof)return false;
  action();return true;
 }
 template<class F> bool withPatchAuthority(uint64_t epoch,bool perf,F action){
  juce::ScopedLock guard(sessionLock);if(multiActive||performanceActive!=perf||midiEpoch()!=epoch)return false;action();return true;
 }
 void setGraphSessionRouting(bool busy){graphSessionRouting.store(busy);}
 MultiSnapshot readMulti(){juce::ScopedLock guard(sessionLock);return {multiRaw,multiActive};}
 void setMultiActive(){juce::ScopedLock guard(sessionLock);if(projectRecall.active()||multiRecall.active()||multiRecallProof)stopRecallLocked("Mode changed");reconnectVerificationPending=false;multiActive=true;multiRouting=true;performanceActive=false;performanceProof.reset();performanceLive.disarm();disarmLocked();hardware.reset();}
 bool replaceMulti(const sy85::multi::Bytes& b){juce::ScopedLock guard(sessionLock);if(!multiActive||multiRecall.active()||multiRecallProof||!sy85::multi::valid(b))return false;multiRaw=b;return true;}
 bool editMulti(const sy85::multi::Bytes& expected,const sy85::multi::Bytes& b){juce::ScopedLock guard(sessionLock);if(!multiActive||multiRecall.active()||multiRecallProof||multiRaw!=expected||!sy85::multi::valid(b))return false;multiRaw=b;return true;}
 void resetPerformanceProof(){juce::ScopedLock guard(sessionLock);performanceProof.reset();performanceLive.disarm();}
 bool confirmPerformanceFormat(std::span<const uint8_t> raw){juce::ScopedLock guard(sessionLock);performanceLive.disarm();return performanceProof.verify(raw);}
 bool rememberPerformance(std::span<const uint8_t> raw,bool received=false){
  if(!sy85::pf::validRaw(raw)||(received&&!sy85::pf::capture(raw)))return false;
  juce::ScopedLock guard(sessionLock);performanceLive.disarm();performanceRaw.assign(raw.begin(),raw.end());disarmLocked();hardware.reset();
  if(received)performanceProof.verify(raw);return true;
 }


 bool editPerformance(const sy85::pf::Bytes& expected,const sy85::pf::Bytes& next){
  juce::ScopedLock guard(sessionLock);
  if(!performanceActive||performanceRaw!=expected||!sy85::pf::layout(next))return false;
  performanceLive.edited(performanceRaw,next);performanceRaw=next;return true;
 }
 bool settledPerformance(){juce::ScopedLock guard(sessionLock);return performanceActive&&performanceProof.confirmed()&&performanceLive.settled(performanceRaw);}
 void disarmPerformanceLive(){juce::ScopedLock guard(sessionLock);performanceLive.disarm();}
 void armPerformanceLive(const sy85::pf::Bytes& expected,bool connected){
  juce::ScopedLock guard(sessionLock);
  performanceLive.disarm();if(connected&&performanceActive&&performanceProof.confirmed()&&performanceRaw==expected)performanceLive.arm(performanceRaw);
 }
 template<class Send> void flushPerformanceLive(Send send){
  juce::ScopedLock guard(sessionLock);
  if(performanceActive&&performanceProof.confirmed())performanceLive.flush(performanceRaw,3,send);
 }
 sy85::pf::LiveStream::Rx receivePerformanceParameter(std::span<const uint8_t> frame){
  juce::ScopedLock guard(sessionLock);
  if(!performanceActive||!performanceProof.confirmed())return sy85::pf::LiveStream::Rx::ignored;
  return performanceLive.receive(performanceRaw,frame);
 }

 static constexpr bool audioEffect(){
#if defined(SY85_AUDIO_EFFECT)
  return true;
#else
  return false;
#endif
 }
 bool standalone() const {return wrapperType==wrapperType_Standalone;}
 bool managedMidi() const {return standalone() && !usesDirectPorts();}
 bool startupSoundEnabled()const{return standalone()&&startupSound;}
 bool setStartupSoundEnabled(bool enabled){
  if(!standalone())return false;
  startupSound=enabled;
  if(!enabled)startupPlayer.cancel(); // enabling is for the next launch only
  const auto file=startupSoundFile();
  return file.getParentDirectory().createDirectory().wasOk()&&file.replaceWithText(enabled?"on\n":"off\n");
 }
 uint64_t midiEpoch()const{return transportEpoch.load();}
 // Only visual observation. No change to the MIDI path, route or gate.
 void observeMultiMidi(const juce::MidiMessage& m)noexcept{
  hardwareKeys.observe({m.getRawData(),size_t(m.getRawDataSize())});
  if(multiRouting.load()&&!native.load())multiActivity.publish(sy85::noteOnActivity({m.getRawData(),size_t(m.getRawDataSize())}));
 }
 void clearKeys(){hostKeys.clear();hardwareKeys.clear();}
 struct KeyDisplay {std::array<bool,128> keys;std::array<uint32_t,3> events;};
 KeyDisplay keyDisplay(){auto a=hostKeys.snapshot(),b=hardwareKeys.snapshot();auto c=bridgeClient.controllerSnapshot();
  for(size_t i=0;i<a.size();++i)a[i]=a[i]||b[i]||c.keys[i];
  return {a,{hostKeys.event(),hardwareKeys.event(),c.event}};
 }
 uint32_t takeMultiActivity()noexcept{return multiActivity.take();}
 bool canPreview()const{return !native.load()&&(managedMidi()||bridgeClient.ready());}
 bool playTestNote(int channel,int key,int velocity){
  if(bridgeClient.ready()&&!native.load())return bridgeClient.preview({channel,key,velocity});
  juce::ScopedLock g(midiQueueLock);
  if(!managedMidi()||native.load()||!testNote.start(channel,key,velocity,int(auditionRate.load()*0.45)))return false;
  multiTestNote=multiRouting.load();return true;
 }
 uint32_t takePreviewTrace()noexcept{return previewTrace.exchange(0,std::memory_order_relaxed);}
 void releaseTestNote(){juce::ScopedLock g(midiQueueLock);testNote.cancel();}
 bool queueProgram(sy85::ProgramSelect p){
  if(auditionRate.load()<=0)return false;
  auto messages=sy85::programMessages(p);if(messages.empty())return false;
  juce::ScopedLock g(midiQueueLock);if(outgoingSysEx.getNumEvents()>61)return false;
  for(auto& m:messages)outgoingSysEx.addEvent(juce::MidiMessage(m.data(),int(m.size())),0);
  return true;
 }
 bool queueSysEx(const juce::MidiMessage& m){if(!sy85::allowedBridgeTx({m.getRawData(),size_t(m.getRawDataSize())}))return false;juce::ScopedLock g(midiQueueLock);if(outgoingSysEx.getNumEvents()>=64)return false;outgoingSysEx.addEvent(m,0);return true;}
 void drainSysEx(juce::MidiBuffer& dest){juce::ScopedLock g(midiQueueLock);dest.swapWith(incomingSysEx);}
 int programChannel() const {return followChannel.load();}
 void setHardwareFollow(bool enabled,int channel){followEnabled=enabled;followChannel=channel;}
 bool hasOutgoingMidi(){juce::ScopedLock g(midiQueueLock);return !outgoingSysEx.isEmpty();}
 void clearOutgoingMidi(){juce::ScopedLock g(midiQueueLock);outgoingSysEx.clear();}
 void clearSysEx(){juce::ScopedLock g(midiQueueLock);incomingSysEx.clear();outgoingSysEx.clear();testNote.cancel();}
 bool usesDirectPorts() const {return sy85::allowPhysicalPorts(routingMode.load(), standalone());}
 sy85::MidiRouting getRouting() const {return routingMode.load();}
 void setRouting(sy85::MidiRouting mode){juce::ScopedLock guard(sessionLock);stopRecallLocked("MIDI routing changed");resetPerformanceProof();disarmAutomation(true);bridgeClient.configure(false);clearSysEx();routingMode.store(standalone()?mode:(mode==sy85::MidiRouting::hybrid?mode:sy85::MidiRouting::host)); }
private:
 std::atomic<bool> missedMidi{false};
public:
 sy85::BridgeClient& bridgeConnection(){return bridgeClient;}
 std::deque<juce::String> takeRecallTrace(){juce::ScopedLock guard(sessionLock);std::deque<juce::String> result;result.swap(recallTrace);return result;}
 bool recallBusy() const {juce::ScopedLock guard(sessionLock);return projectRecall.active()||multiRecall.active()||multiRecallProof;}
 bool multiRecallOwned(){juce::ScopedLock guard(sessionLock);return multiRecall.active()||multiRecallProof;}
 auto multiRecallStatus(){juce::ScopedLock guard(sessionLock);return std::tuple{multiRecallRevision,multiRecall.result(),multiRecallProof};}
 void cancelMultiRecall(){juce::ScopedLock guard(sessionLock);if(multiRecall.active()||multiRecallProof)stopRecallLocked("User cancelled Multi recall");}
 std::optional<sy85::multi::Bytes> takeMultiRecallProof(){
  juce::ScopedLock guard(sessionLock);
  if(!checkMultiProofLocked())return {};
  multiRecallProof=false;bridgeClient.setTransactionListening(false);return multiRaw;
 }
 auto recallStatus(){juce::ScopedLock guard(sessionLock);return std::tuple{recallRevision,projectRecall.result(),projectRecall.restoring()};}
 void drainBridgeUi(juce::Array<juce::MidiMessage>& frames){juce::ScopedLock guard(sessionLock);if(!projectRecall.active()&&!multiRecall.active()&&!multiRecallProof)bridgeClient.drain(frames);}
 void reconnectPatch(){juce::ScopedLock guard(sessionLock);if(!projectRecall.active()){reconnectVerificationPending=true;bridgeClient.setTransactionListening(true);}}
 bool patchLive(){juce::ScopedLock guard(sessionLock);return hardware.active()||performanceLive.active();}
 bool keepBridge(){juce::ScopedLock guard(sessionLock);return projectRecall.active()||multiRecall.active()||multiRecallProof||reconnectVerificationPending||hardware.active()||performanceLive.active();}

 bool isAutomationArmed()const{return automationArmed.load();}
 uint64_t getAutomationTxCount()const{return automationTxCount.load();}
 void disarmAutomation(bool invalidate=false){juce::ScopedLock guard(sessionLock);disarmLocked();if(invalidate)hardware.reset();}
 bool hardwareLive(){juce::ScopedLock guard(sessionLock);return hardware.active()&&!native.load();}
 void markHardwareReady(bool connected){
  juce::ScopedLock guard(sessionLock);
  disarmLocked();
  updateSnapshot();
  hardware.synchronise(connected&&!performanceActive&&!multiActive,sessionVoice.loaded(),native.load());
  automationArmed=hardware.active()&&!standalone()&&getRouting()==sy85::MidiRouting::hybrid&&bridgeClient.ready();
 }
 uint64_t rememberVoice(const juce::MemoryBlock& b,bool announce=true){
  sy85::ParameterValues values{};
  uint64_t revision;
  {
   juce::ScopedLock guard(sessionLock);
   if(!sessionVoice.adopt({static_cast<const uint8_t*>(b.getData()),b.getSize()}))return sessionRevision;
   disarmLocked();hardware.reset();
   values=sessionVoice.values();
   for(size_t i=0;i<values.size();++i)static_cast<juce::AudioProcessorParameter*>(hostParams[i])->setValue(hostParams[i]->convertTo0to1(float(values[i])));
   ++patchGeneration;revision=++sessionRevision;
  }
  if(announce&&b.getSize()==239)for(size_t i=0;i<values.size();++i)
   hostParams[i]->setValueNotifyingHost(hostParams[i]->convertTo0to1(float(values[i])));
  return revision;
 }
 uint64_t readVoice(juce::MemoryBlock& b,uint64_t* generation=nullptr){
  juce::ScopedLock guard(sessionLock);updateSnapshot();
  const auto& data=sessionVoice.data();if(data.empty())b.reset();else b.replaceAll(data.data(),data.size());
  if(generation)*generation=patchGeneration;return sessionRevision;
 }
 bool stagePresetWave(int number,uint64_t expectedGeneration){
  juce::ScopedLock guard(sessionLock);
  if(patchGeneration!=expectedGeneration)return false;
  updateSnapshot();
  const auto& data=sessionVoice.data();
  auto staged=sy85::waves::stage(data,number);
  if(staged==data)return false;
  disarmLocked();hardware.reset();
  if(!sessionVoice.adopt(staged))return false;
  ++patchGeneration;++sessionRevision;return true;
 }
 bool stageVoiceEffect(const sy85::pf::Bytes& expected,const sy85::pf::Bytes& next){
  juce::ScopedLock guard(sessionLock);updateSnapshot();
  if(performanceActive||multiActive||sessionVoice.data()!=expected||!sy85::fx::candidateEdit(expected,next)||next.size()!=239)return false;
  disarmLocked();hardware.reset();if(!sessionVoice.adopt(next))return false;
  ++patchGeneration;++sessionRevision;return true;
 }
 void beginGesture(int i){if(i>=0&&size_t(i)<hostParams.size())hostParams[i]->beginChangeGesture();}
 void endGesture(int i){if(i>=0&&size_t(i)<hostParams.size())hostParams[i]->endChangeGesture();}
 void editHostParameter(int i,int value){
  if(i<0||size_t(i)>=hostParams.size())return;
  hostParams[i]->setValueNotifyingHost(hostParams[i]->convertTo0to1(float(value)));
  juce::ScopedLock guard(sessionLock);updateSnapshot();
 }
 void receiveHostParameter(int i,int value){
  juce::ScopedLock guard(sessionLock);if(!hardware.active()||performanceActive||multiActive||native.load()||i<0||size_t(i)>=hostParams.size()||!sessionVoice.receive(size_t(i),value))return;
  static_cast<juce::AudioProcessorParameter*>(hostParams[i])->setValue(hostParams[i]->convertTo0to1(float(value)));
  ++sessionRevision;
 }
 void applyNativeVoice(std::span<const uint8_t> b){if(!native.load())return;auto v=sy85::nativeVoice(b);juce::ScopedLock guard(auditionLock);if(audition){if(auditionWave && *auditionWave!=v.wave){audition.reset();auditionWave.reset();native=false;}else{auditionWave=v.wave;audition->apply(v);}}}
 void stopAudition(){juce::ScopedLock guard(auditionLock);native=false;audition.reset();auditionWave.reset();}
 bool isNative() const {return native.load();}
 void startAudition(const sy85::sds::Receiver& r,int root){if(audioEffect())throw std::runtime_error("Dry sample audition requires standalone or instrument version");auto rate=auditionRate.load();if(rate<=0)throw std::runtime_error("Audio engine not prepared");auto next=std::make_unique<sy85::Audition>(r,rate,root);juce::ScopedLock guard(auditionLock);audition=std::move(next);auditionWave.reset();native=true;}
 Processor(): AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)) {
  loadStartupSound();
  patchLibrary.create("My voices");
  for(size_t i=0;i<hostParams.size();++i){const auto& p=sy85::parameters[i];
   hostParams[i]=new juce::AudioParameterInt(juce::ParameterID("sy85.vc."+juce::String(p.number),1),p.name,p.minimum,p.maximum,p.minimum);
   addParameter(hostParams[i]);
  }
  routingMode.store(sy85::defaultRouting(standalone()));
  bridgeClient.start();
 }
 ~Processor() override{bridgeClient.shutdown();}
 const juce::String getName() const override {return JucePlugin_Name;}
 void prepareToPlay(double rate,int) override {
  stopAudition();
  {juce::ScopedLock guard(sessionLock);auditionRate=rate;
   if((projectRecall.active()&&projectRecall.restoring()&&projectRecall.waiting())||(multiRecall.active()&&multiRecall.waiting())){
    recallStartup.hostTransition(clockMs());traceRecallLocked("Host prepareToPlay | startup settle restarted");
   }
  }
  if(standalone())startupPlayer.prepare(true,rate,{reinterpret_cast<const uint8_t*>(SY85PanelAssets::startup_motif_wav),size_t(SY85PanelAssets::startup_motif_wavSize)});
 }
 void releaseResources() override {
  clearKeys();startupPlayer.release();juce::ScopedLock guard(sessionLock);auditionRate=0;++transportEpoch;
  if((projectRecall.active()&&projectRecall.restoring()&&projectRecall.waiting())||(multiRecall.active()&&multiRecall.waiting())){
   // A host may release/reprepare during project load. No hardware command has
   // been issued yet, so preserve just the pending intent, not queued MIDI.
   recallEpoch=midiEpoch();recallStartup.hostTransition(clockMs());
   traceRecallLocked("Host releaseResources before selection | pending recall retained");
  }else stopRecallLocked("Host releaseResources after selection or outside pending startup");
  disarmAutomation(true);resetPerformanceProof();bridgeClient.clearCommands();clearSysEx();stopAudition();
 }
 void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) override {
  if(audioEffect()){
   for(int c=getTotalNumInputChannels();c<audio.getNumChannels();++c)audio.clear(c,0,audio.getNumSamples());
   midi.clear();return; // exact audio passthrough, no synthesis or hardware audio access
  }

 for(const auto meta:midi){auto m=meta.getMessage();hostKeys.observe({m.getRawData(),size_t(m.getRawDataSize())});}
 if(managedMidi()) {juce::ScopedTryLock g(midiQueueLock);if(g.isLocked())for(const auto meta:midi){auto m=meta.getMessage();if((m.isSysEx() || (m.getRawDataSize()>=2 && m.getRawData()[0]>=0x80 && m.getRawData()[0]<0xf0) || (graphSessionRouting.load()&&m.getRawDataSize()==1&&(m.getRawData()[0]==0xfa||m.getRawData()[0]==0xfb))) && m.getRawDataSize()<=65536 && incomingSysEx.getNumEvents()<256)incomingSysEx.addEvent(m,0);}}
 if(!native.load()){uint32_t activity=0;const bool observeMulti=multiRouting.load();if(!sy85::hostNotes(routingMode.load()))midi.clear();else {juce::MidiBuffer filtered;for(const auto meta:midi){auto m=meta.getMessage();if(graphSessionRouting.load()&&(sy85::selectionByte({m.getRawData(),size_t(m.getRawDataSize())})||(m.getRawDataSize()==1&&(m.getRawData()[0]==0xfa||m.getRawData()[0]==0xfb))))continue; if(sy85::passHostMessage(routingMode.load(),managedMidi(),multiRouting.load(),followEnabled.load(),followChannel.load(),{m.getRawData(),size_t(m.getRawDataSize())})){filtered.addEvent(m,meta.samplePosition);if(observeMulti)activity|=sy85::noteOnActivity({m.getRawData(),size_t(m.getRawDataSize())});}}midi.swapWith(filtered);if(managedMidi()){juce::ScopedTryLock g(midiQueueLock);if(g.isLocked()){midi.addEvents(outgoingSysEx,0,-1,0);outgoingSysEx.clear();
 testNote.render(audio.getNumSamples(),[&](int ch,int note,int vel,int pos){
  midi.addEvent(vel?juce::MidiMessage::noteOn(ch,note,juce::uint8(vel)):juce::MidiMessage::noteOff(ch,note,juce::uint8(0)),pos);
  if(multiTestNote)previewTrace.fetch_or(sy85::midiActivityBit(ch)<<(vel?0:16),std::memory_order_relaxed);
  if(observeMulti&&vel>0)activity|=sy85::midiActivityBit(ch);
 });}}}if(observeMulti&&multiRouting.load())multiActivity.publish(activity);for(int c=getTotalNumInputChannels();c<audio.getNumChannels();++c)audio.clear(c,0,audio.getNumSamples());mixStartup(audio);return;}
 audio.clear();juce::ScopedTryLock guard(auditionLock);
 if(guard.isLocked()&&audition){if(missedMidi.exchange(false))audition->panic();int pos=0;auto render=[&](int end){for(;pos<end;++pos){auto v=audition->next();for(int c=0;c<audio.getNumChannels();++c)audio.setSample(c,pos,v);}};
 for(const auto meta:midi){render(juce::jlimit(pos,audio.getNumSamples(),meta.samplePosition));auto m=meta.getMessage();if(m.isNoteOn())audition->on(m.getNoteNumber(),(int)m.getVelocity());else if(m.isNoteOff())audition->off(m.getNoteNumber());else if(m.isAllSoundOff())audition->panic();else if(m.isAllNotesOff())for(int n=0;n<128;++n)audition->off(n);}render(audio.getNumSamples());}else if(!midi.isEmpty())missedMidi=true;midi.clear();if(managedMidi()){juce::ScopedTryLock g(midiQueueLock);if(g.isLocked()){midi.addEvents(outgoingSysEx,0,-1,0);outgoingSysEx.clear();
 testNote.render(audio.getNumSamples(),[&](int ch,int note,int vel,int pos){
  midi.addEvent(vel?juce::MidiMessage::noteOn(ch,note,juce::uint8(vel)):juce::MidiMessage::noteOff(ch,note),pos);
 });}}
  mixStartup(audio);
 }
#if defined(SY85_AUDIO_EFFECT)
 bool isBusesLayoutSupported(const BusesLayout& layouts) const override{
  const auto in=layouts.getMainInputChannelSet(),out=layouts.getMainOutputChannelSet();
  return in==out&&(in==juce::AudioChannelSet::mono()||in==juce::AudioChannelSet::stereo());
 }
#endif
 bool acceptsMidi() const override{return !audioEffect();} bool producesMidi() const override{return !audioEffect();} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {}; } void changeProgramName(int,const juce::String&) override{}
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override;
 void getStateInformation(juce::MemoryBlock& dest) override{
  juce::ScopedLock guard(sessionLock);juce::MemoryBlock raw;readVoice(raw);
  auto pf=readPerformance();auto mu=readMulti();auto state=sy85::encodeProjectState(!standalone()&&getRouting()==sy85::MidiRouting::hybrid,{static_cast<const uint8_t*>(raw.getData()),raw.getSize()},pf.raw,pf.active,mu.raw,mu.active,multiBackup);
  auto refs=projectSlots;if(raw.getSize()!=239)refs[0].reset();if(pf.raw.empty())refs[1].reset();
   if(!state.empty())state=sy85::encodeStateWithSlots(std::move(state),refs);
   if(state.empty())dest.reset();else dest.replaceAll(state.data(),state.size());
 }
 void setStateInformation(const void* data,int size) override{
  if(size<0||size_t(size)>sy85::maxProjectState||(!data&&size))return;
  auto state=sy85::decodeProjectState({static_cast<const uint8_t*>(data),size_t(size)});if(!state)return;
  juce::ScopedLock sessionGuard(sessionLock);
  ++transportEpoch;stopRecallLocked("Host state replaced");multiRecall=sy85::multi::ProjectRestore{};++multiRecallRevision;clearKeys();resetPerformanceProof();disarmAutomation(true);stopAudition();bridgeClient.clearCommands();clearSysEx();
  if(!standalone()){auto mode=sy85::restoredVstRouting(state->bridge,size==0);if(mode!=getRouting())bridgeClient.configure(false);routingMode.store(mode);}
  if(state->voice.empty())rememberVoice(juce::MemoryBlock{},false);else rememberVoice(juce::MemoryBlock(state->voice.data(),state->voice.size()),false);
  {juce::ScopedLock guard(sessionLock);projectSlots=state->slots;performanceRaw=state->performance;performanceActive=state->performanceActive;multiRaw=state->multi;multiActive=state->multiActive;multiBackup=std::move(state->multiBackup);multiRouting=multiActive;performanceProof.reset();performanceLive.disarm();++performanceRecallGeneration;}
  if(size>0&&!standalone()){if(multiActive)beginMultiRecallLocked();else beginRecallLocked(true);}
 }
};
class Editor final : public juce::AudioProcessorEditor, private juce::MidiInputCallback, private juce::Timer, private juce::ComponentListener, private juce::KeyListener {
 Processor& processor;
 uint64_t seenRevision=0,seenPatchGeneration=0,seenRecallRevision=0,seenMultiRecallRevision=0;
 StudioLook look;
 sy85::ui::EnvelopeGraph envelope;
 sy85::ui::WaveformBrowser waveBrowser;
 sy85::ui::LibrarianPanel librarian;
 sy85::ui::PerformancePanel performancePanel;
 sy85::ui::MultiPanel multiPanel;
 juce::TextButton multiButton{"Multi"};
 bool showMulti=false;
 sy85::multi::ReadIntent multiIntent=sy85::multi::ReadIntent::receive;
 uint64_t multiDeadline=0,multiQuarantine=0,multiEpoch=0;
 sy85::multi::SongCatalog songCatalog;
 uint64_t songCatalogEpoch=0;
 sy85::EditHistory history;
 uint64_t graphPerformanceGeneration=0,graphTrackGeneration=0;
 sy85::multi::Bytes panReportExpected;juce::String panReport;uint64_t panReportEpoch=0;
 sy85::RemoteExitSequence songModeSequence;
 uint64_t songModeEpoch=0;
 int pendingBrowseSong=-1,verifiedBrowseSong=-1;
 sy85::songsetup::Navigation songNavigation;
 bool automaticSongSelection=true,remoteBrowseInProgress=false,browsePreserveLocal=false,autoSongScanPending=false,autoMultiSyncPending=false,startupMultiSync=false;
 bool explicitMultiPending=false,recallBrowse=false;
 uint64_t explicitMultiEpoch=0,explicitMultiUntil=0;
 sy85::multi::Bytes browseExpected;
 uint64_t setupProbeDeadline=0,setupProbeEpoch=0;
 int multiSong=0;
 sy85::multi::Live multiLive;

 sy85::ui::EffectsPanel voiceEffects;
 sy85::ui::HardwareBrowser hardwareBrowser;
 ContextBrowserPanel contextBrowser;
 juce::TextButton patchesButton{"Browser"};bool showSlots=true;
 uint64_t slotReadDue=0,seenMidiEpoch=0,readQuarantineUntil=0;bool slotRead=false,pendingPfLoad=false,slotUnconfirmed=false,hardwareRead=false;
 sy85::HardwareFollow hardwareFollow;
 sy85::ProgramPreview browserPreview;bool automaticPreview=true;
 static juce::File automaticPreviewFile(){return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
  .getChildFile("SY85 Studio").getChildFile("automatic-preview.txt");}
 void setAutomaticPreview(bool enabled){
  automaticPreview=enabled;
  if(!enabled){browserPreview.cancel();stopDirectPreview();processor.releaseTestNote();}
  const auto file=automaticPreviewFile();
  if(!file.getParentDirectory().createDirectory().wasOk()||!file.replaceWithText(enabled?"on":"off"))
   append("Automatic preview | Preference could not be saved");
 }
 sy85::DeferredBrowse deferredBrowse;sy85::pf::Bytes browseBase;uint64_t fxBulkUntil=0;
 juce::ToggleButton followSynth{"Follow synth"};
 sy85::pf::Bytes modeRestore;uint64_t modeRestoreEpoch=0;
 void cancelPatchLoad(){browserPreview.cancel();++graphPerformanceGeneration;history.clear();if(deferredBrowse.active())fxMaskUncertain=true;deferredBrowse.cancel();browseBase.clear();voiceEffects.cancelAutoApply();performancePanel.cancelEffectAutoApply();abortFxMonitor();voiceEffects.finishRead(false);performancePanel.finishEffectRead(false);modeRestore.clear();modeRestoreEpoch=0;slots.pending.reset();slotReadDue=0;slotRead=false;pendingPfLoad=false;hardwareRead=false;}
 juce::TextButton voiceEditorButton{"Voice"},performanceButton{"Performance"};bool showPerformance=false,performanceProbe=false;uint64_t performanceDeadline=0,seenPerformanceRecall=0;
 juce::TextButton libraryButton{"Librarian"};
 bool showLibrary=false;
 juce::TextButton waveButton{"Waveforms"};
 bool showWaves=false;
 juce::TextButton graphButton{"Show EG graph"},pitchKnobs{"Pitch levels"};
 bool showEnvelope=false,syncingUi=false,pitchLevelKnobs=false;
 int graphGesture=-1;
 void remember(){
  dirty=false;envelope.cancelDrag();processor.rememberVoice(voice,!hardwareRead);pullVoice();
 }
 void pullVoice(){seenRevision=processor.readVoice(voice,&seenPatchGeneration);}
 void restoreSession(){
  if(sdsActive()||showMulti)return;
  juce::MemoryBlock b;uint64_t generation=0;auto revision=processor.readVoice(b,&generation);
  if(revision==seenRevision)return;
  bool replacement=generation!=seenPatchGeneration;seenRevision=revision;seenPatchGeneration=generation;
  if(replacement){
   dirty=false;envelope.cancelDrag();cancelPatchLoad();cancelExit();voiceDeadline=0;slotUnconfirmed=false;dirty=false;processor.stopAudition();originalVoice=b;latest=b;
   append("Host voice snapshot restored | Hardware verification required");
  }
  voice=b;bool ok=b.getSize()==239;send.setEnabled(ok);save.setEnabled(ok);compare.setEnabled(ok);cutoff.setEnabled(ok);loadParameter();
 }
 juce::TextButton auditionStart{"Audition sample (C4)"}, auditionStop{"Return to hardware"}, sampleTools{"Sample tools"};bool showSamples=false;
 sy85::ui::ModeIndicator modeStatus;
 juce::ComboBox inputs,outputs,routing;
 ConnectionLabel bridgeStatus; juce::TextButton bridgeSettings{"MIDI setup"};
 juce::ComboBox page; std::array<juce::TextButton,11> sectionButtons; sy85::ui::InstrumentLCD lcd; juce::TextButton diagnostics{"MIDI diagnostics"};
 std::array<sy85::ui::FineSlider,8> sliders; std::array<juce::TextButton,8> functions; std::array<juce::Label,8> labels;
 std::array<int,8> visibleIds{};std::array<int,8> dragGesture{-1,-1,-1,-1,-1,-1,-1,-1};int cutoffGesture=-1; bool showLog=false;
 struct ScrollBody : juce::Component {
  std::function<void(juce::Graphics&)> draw;
  void paint(juce::Graphics& g) override { if(draw)draw(g); }
 } centreSurface, scrollBody, diagnosticBody;
 // These surfaces stay in the hierarchy while their contents are hidden.
 // Paint the full local background so damage stops here, including when scaled.
 struct SideSurface final : juce::Component {
  juce::TextButton reveal;
  SideSurface(){setOpaque(true);addChildComponent(reveal);}
  void paint(juce::Graphics& g)override{
   g.fillAll(juce::Colour(sy85::ui::theme::chassisBottom));
   if(reveal.isVisible()){
    g.setColour(StudioLook::edge().withAlpha(.5f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f),4.f,1.f);
   }
  }
  void resized()override{
   reveal.setBounds(getLocalBounds().withSizeKeepingCentre(std::min(172,getWidth()),34));
  }
  void showPlaceholder(bool hidden){
   if(reveal.isVisible()==hidden)return;
   reveal.setVisible(hidden);repaint();
  }
 } browserSurface, midiSurface;
 juce::Viewport editorViewport, diagnosticViewport;
 struct Divider final : juce::Component {
  int dragOrigin=0;
  std::function<void()> begin;
  std::function<void(int)> drag;
  void paint(juce::Graphics& g) override {
   g.setColour(StudioLook::edge().withAlpha(isMouseOverOrDragging()?.9f:.45f));g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2,0),2);
  }
  void mouseDown(const juce::MouseEvent& e) override {dragOrigin=e.getScreenPosition().x;if(begin)begin();}
  void mouseDrag(const juce::MouseEvent& e) override {if(drag)drag(e.getScreenPosition().x-dragOrigin);}
  void mouseEnter(const juce::MouseEvent&) override {repaint();}
  void mouseExit(const juce::MouseEvent&) override {repaint();}
  Divider(){setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);}
 } leftDivider,rightDivider;
 #if JUCE_WINDOWS
 sy85::ui::StandaloneWing browserWing,diagnosticWing;
 juce::Component::SafePointer<juce::Component> wingOwner;
 bool syncingDock=false,browserDockFailed=false,diagnosticDockFailed=false;
 #endif
 int leftDragStart=0,rightDragStart=0;
 juce::Label modeLabel,diagnosticTitle,patchStatus;
 juce::TextButton patchActions{"Patch actions"},copyLog{"Copy"},pauseLog{"Pause"},rxLog{"RX"},txLog{"TX"};
 struct LogEntry {juce::String line;int direction;};
 std::deque<LogEntry> logHistory;
 int logChars=0;
 bool logPaused=false,logNeedsRebuild=false;
 bool logVisible(const LogEntry& e) const {return e.direction==0||(e.direction==1?rxLog.getToggleState():txLog.getToggleState());}
 void rebuildLog(){
  juce::String all;for(const auto& e:logHistory)if(logVisible(e))all+=e.line;
  log.setText(all,false);log.moveCaretToEnd();logNeedsRebuild=false;
 }
 bool tracePanels=false;
 uint64_t traceUntil=0;
 int centrePaints=0,bodyDraws=0,resizeEvents=0;
 void startPanelTrace(){
  if(!tracePanels||!viewportReady)return;
  if(!traceUntil)centrePaints=bodyDraws=resizeEvents=0;
  traceUntil=nowMs()+300;
 }
 void finishPanelTrace(){
  if(!traceUntil||nowMs()<traceUntil)return;
  traceUntil=0;
  append(juce::String("Panels | resize events ")+juce::String(resizeEvents)+
         " | centre paints "+juce::String(centrePaints)+" | body draws "+juce::String(bodyDraws)+
         " | centre "+juce::String(processor.workspace.width)+" px | window "+juce::String(getWidth())+" x "+juce::String(getHeight()));
 }
 bool graphIsVisible()const{return showGraphWorkspace&&!showLibrary&&!showSamples&&bool(dependencyWindow);}
 bool nativeToolContext()const{return !graphIsVisible()||dependencyWindow->currentNativeTools();}
 bool graphReadSafe(){
  return graphIsVisible()&&dependencyWindow->currentNativeTools()&&graphBackupReady()&&hasInput()&&hasOutput()&&
   !processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands()&&
   (!showMulti||nowMs()>=multiQuarantine);
 }
 bool graphCanRead(){return graphReadSafe()&&request.isEnabled()&&(!showMulti||multiPanel.confirmedSong());}
 bool graphCanConfirm(){return graphReadSafe()&&showMulti&&multiPanel.canConfirmMatchingSong();}
 void showGraphRead(juce::Component& anchor,sy85::studio::GraphReadAction action){
  using A=sy85::studio::GraphReadAction;
  if((action==A::read&&!graphCanRead())||(action==A::confirmSong&&!graphCanConfirm()))return;
  if(action!=A::read&&action!=A::confirmSong)return;
  const bool wasPerformance=showPerformance,wasMulti=showMulti;
  const auto epoch=processor.midiEpoch();const auto song=multiPanel.selectedSong();
  juce::MemoryBlock expected;processor.getStateInformation(expected);
  juce::PopupMenu confirm;
  if(action==A::confirmSong){
   confirm.addSectionHeader("Confirm the physical SY85");
   confirm.addItem(1,"I have selected Song "+juce::String(song+1)+" on the SY85");
  }else{
   confirm.addSectionHeader("Replace the current local snapshot?");
   confirm.addItem(1,"Read from SY85 (no bank write)");
  }
  confirm.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),
   [safe=juce::Component::SafePointer<Editor>(this),action,epoch,song,wasPerformance,wasMulti,expected](int result){
    if(!safe||result!=1||safe->processor.midiEpoch()!=epoch||safe->showMulti!=wasMulti||safe->showPerformance!=wasPerformance||
       (wasMulti&&safe->multiPanel.selectedSong()!=song))return;
    juce::MemoryBlock current;safe->processor.getStateInformation(current);if(current!=expected)return;
    if(action==A::confirmSong&&safe->graphCanConfirm())safe->multiPanel.recoveryAction(20);
    if(action==A::read&&safe->graphCanRead()&&safe->request.onClick)safe->request.onClick();
   });
 }
 void updateGraphRead(){
  if(dependencyWindow)dependencyWindow->updateReadAction(graphCanRead(),graphCanConfirm(),multiPanel.selectedSong()+1);
 }
 void showPatchActions(){
  using namespace sy85::studio;
  const bool graph=graphIsVisible(),native=nativeToolContext();
  const bool safeNative=native&&!workspaceAudition.active()&&!libraryBusy();
  juce::PopupMenu menu;
  // The graph is the home view, not a persistent checked menu item.
  if(!graph||returnToGraph(dependencyWindow->toolsContext()))menu.addItem(34,"Return to graph",!workspaceAudition.active());
  juce::PopupMenu files;
  if(safeNative&&import.isEnabled())files.addItem(3,import.getButtonText()+"...",true);
  if(safeNative&&save.isEnabled()&&!slotUnconfirmed)files.addItem(4,"Save current patch SYX...",true);
  if(graph&&graphBackupReady())files.addItem(105,"Project patch backup...",true);
  if(files.getNumItems()>0)menu.addSubMenu("Patch files",files);
  if(!showLibrary&&safeNative&&libraryButton.isEnabled())menu.addItem(35,"Librarian",true);
  if(!showSamples&&safeNative&&!showMulti&&!showPerformance)menu.addItem(36,"Sample tools",true);
  juce::PopupMenu advanced;
  advanced.addItem(37,showLog?"Hide MIDI diagnostics":"MIDI diagnostics",true);
  juce::PopupMenu hardware;
  if(safeNative&&(graph||showLibrary||showSamples))hardware.addItem(41,"Current hardware controls (legacy)",true);
  if(!libraryBusy()&&!workspaceAudition.active()){
   if(showMulti||showPerformance)hardware.addItem(42,"Switch hardware to Voice mode",true);
   if(!showPerformance||showMulti)hardware.addItem(43,"Switch hardware to Performance mode",true);
   if(!showMulti)hardware.addItem(44,"Switch hardware to Song mode",true);
  }
  if(hardware.getNumItems()>0)advanced.addSubMenu("Legacy hardware mode",hardware);
  if(graph&&dependencyWindow){
   juce::PopupMenu reports;dependencyWindow->addGraphActions(reports);
   if(reports.getNumItems()>0)advanced.addSubMenu("Reports and snapshots",reports);
  }
  // Preserve recovery operations and explicit hardware writes, but only
  // in the advanced menu and only for the actual hardware context.
  juce::PopupMenu recovery;
  if(safeNative){
   if(!graph&&!showMulti&&request.isEnabled())recovery.addItem(1,request.getButtonText(),true);
   if(!showMulti&&send.isEnabled()&&!slotUnconfirmed&&hasOutput())recovery.addItem(2,send.getButtonText(),true);
   if(showMulti){
    multiPanel.addRecoveryActions(recovery,true,graph);
    if(canScanSongs())recovery.addItem(27,"Refresh Song catalogue",true);
    if(canCopyPanReport())recovery.addItem(32,"Copy Multi pan report",true);
    if(canProbeSongSetup()){
     recovery.addItem(11,"Read current Song number (diagnostic)",true);
     recovery.addItem(12,"Automatic Song selection (stopped SY85)",true,automaticSongSelection);
    }
   }
   if(showPerformance&&!showMulti)performancePanel.addPatchActions(recovery,true);
   if(!graph||showLibrary||showSamples){
    if(canHistory(false))recovery.addItem(30,"Undo hardware edit",true);
    if(canHistory(true))recovery.addItem(31,"Redo hardware edit",true);
   }
  }
  // Go offline also cancels an in-flight Song read; never hide the escape
  // hatch just because the hardware is busy.
  if(native&&!safeNative&&showMulti&&!workspaceAudition.active()&&multiPanel.canGoOffline())recovery.addItem(23,"Go offline / cancel Song transfer",true);
  if(recovery.getNumItems()>0)advanced.addSubMenu("Hardware recovery",recovery);
  juce::PopupMenu preferences,sidePanels;
  const auto& layout=processor.workspace;
  sidePanels.addItem(5,"Fixed centre - resize window",true,!layout.reserveSides&&!layout.detachedSides);
  sidePanels.addItem(8,"Fixed centre - reserve side space",true,layout.reserveSides&&!layout.detachedSides);
  preferences.addSubMenu("Side panels",sidePanels);
  preferences.addItem(6,"Trace panel repaints",true,tracePanels);
  preferences.addItem(13,"Automatic preview",true,automaticPreview);
  if(processor.standalone())preferences.addItem(10,"Startup sound",true,processor.startupSoundEnabled());
  advanced.addSubMenu("Preferences",preferences);
  menu.addSubMenu("Advanced",advanced);
  const bool wasGraph=graph;const bool wasPerformance=showPerformance;const bool wasMulti=showMulti;
  const auto openedSong=multiPanel.selectedSong();const auto openedEpoch=processor.midiEpoch();
  const auto openedRevision=seenRevision;const auto openedPerformance=processor.readPerformance().raw;const auto openedMulti=processor.readMulti().raw;
  // Keep this compact menu inside the right edge of the editor where possible.
  auto anchor=patchActions.getScreenBounds();const int anchorWidth=std::max(260,anchor.getWidth());
  anchor.setX(anchor.getRight()-anchorWidth);anchor.setWidth(anchorWidth);
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&patchActions).withTargetScreenArea(anchor),[safe=juce::Component::SafePointer<Editor>(this),wasGraph,wasPerformance,wasMulti,openedSong,openedEpoch,openedRevision,openedPerformance,openedMulti](int choice){
   if(!safe||safe->showPerformance!=wasPerformance||safe->showMulti!=wasMulti||safe->graphIsVisible()!=wasGraph)return;
   const bool nativeChoice=(choice>=1&&choice<=4)||choice==11||choice==12||
    (choice>=20&&choice<=32)||choice==35||choice==36||choice==41;
   if(nativeChoice&&(!safe->nativeToolContext()||(choice!=23&&safe->libraryBusy())))return;
   if(wasPerformance&&!wasMulti&&(choice==28||choice==29)){safe->performancePanel.patchAction(choice);return;}
   if(wasMulti&&choice>=20&&choice<=26){
    if(choice!=23&&(safe->multiPanel.selectedSong()!=openedSong||safe->processor.midiEpoch()!=openedEpoch))return;
    if(choice==22&&safe->processor.readMulti().raw!=openedMulti){safe->append("Multi changed while menu was open | Reopen Patch Actions");return;}
    safe->multiPanel.recoveryAction(choice);return;
   }
   if(choice==27&&wasMulti){safe->startSongScan();return;}
   if(choice==32&&wasMulti){if(safe->canCopyPanReport())juce::SystemClipboard::copyTextToClipboard(safe->panReport);return;}
   if(choice==34){safe->openDependencyTree();return;}
   if(choice==35){if(safe->libraryButton.isEnabled()&&safe->libraryButton.onClick)safe->libraryButton.onClick();return;}
   if(choice==36){if(!safe->showMulti&&!safe->showPerformance&&safe->sampleTools.onClick)safe->sampleTools.onClick();return;}
   if(choice==37){if(safe->diagnostics.onClick)safe->diagnostics.onClick();return;}
   if(choice>=41&&choice<=44){safe->selectHardwareEditor(choice-40);return;}
   if((choice>=100&&choice<=106)||choice>=200){if(safe->showGraphWorkspace&&!safe->showLibrary&&!safe->showSamples&&safe->dependencyWindow)safe->dependencyWindow->handleGraphAction(choice,safe->patchActions);return;}
   if(choice==30||choice==31){if(!safe->showGraphWorkspace||safe->showLibrary||safe->showSamples)safe->applyHistory(choice==31);return;}
   if(choice==11&&wasMulti){safe->startSongSetupProbe();return;}
   if(choice==12&&wasMulti&&safe->canProbeSongSetup()){
    safe->automaticSongSelection=!safe->automaticSongSelection;
    const bool on=safe->automaticSongSelection;
    safe->multiPanel.notify(on?"Automatic Song selection enabled | Stop the SY85; click a Song in the browser":"Manual Song selection restored");
    safe->hardwareBrowser.setMessage(on?"Automatic navigation enabled | Synth stopped; do not touch keys during readback":"Select matching Song number on synth");
    return;
   }
   if(choice==13){safe->setAutomaticPreview(!safe->automaticPreview);return;}
   if(choice==6){safe->tracePanels=!safe->tracePanels;safe->traceUntil=0;return;}
   if(choice==10&&safe->processor.standalone()){
    const bool enabled=!safe->processor.startupSoundEnabled();
    const bool saved=safe->processor.setStartupSoundEnabled(enabled);
    safe->append(juce::String(enabled?"Startup sound enabled for next launch":"Startup sound disabled")+(saved?"":" | Preference could not be saved"));
    return;
   }
   if(choice==5||choice==8){
    auto& pref=safe->processor.workspace;
    const int previousLeft=sy85::ui::contentColumns(pref).left();
    const bool fixedBefore=pref.reserveSides,detachedBefore=pref.detachedSides;
    pref.reserveSides=choice==8;sy85::ui::permanentBrowser(pref);
    if(fixedBefore!=pref.reserveSides||detachedBefore!=pref.detachedSides)safe->fitWings(previousLeft);
    return;
   }
   if(choice==2&&wasMulti&&safe->processor.readMulti().raw!=openedMulti){safe->append("Multi changed while menu was open | Reopen Patch Actions");return;}
   if(choice==2&&!wasMulti){
    juce::MemoryBlock currentVoice;
    if(wasPerformance?safe->processor.readPerformance().raw!=openedPerformance:safe->processor.readVoice(currentVoice)!=openedRevision){
     safe->append("Patch changed while menu was open | Reopen Patch actions before sending");return;
    }
   }
   auto* b=choice==1?&safe->request:choice==2?&safe->send:choice==3?&safe->import:choice==4?&safe->save:nullptr;
   if(b&&b->isEnabled()&&b->onClick)b->onClick();
  });
 }

 bool viewportReady=false, batchingWings=false, diagnosticLayoutDirty=true;
 sy85::ui::ConnectionRead connectionRead;
 juce::Component samplePage;
 juce::Label sampleHeading,sampleState;
 // The title belongs to the standalone DocumentWindow, not the VST host.
 struct CentreTitleLook final : juce::LookAndFeel_V4 {
  int anchor=-1;
  void drawDocumentWindowTitleBar(juce::DocumentWindow& window,juce::Graphics& g,int w,int h,
       int titleSpaceX,int titleSpaceW,const juce::Image*,bool) override {
   g.fillAll(juce::Colour(sy85::ui::theme::surface));
   const int mid=anchor>=0?anchor:w/2;
   const auto span=sy85::ui::centredTitleSpan(mid,titleSpaceX,titleSpaceW);
   g.setColour(StudioLook::ink());g.setFont(juce::Font(15.0f));
   if(span.width>0)g.drawFittedText(window.getName(),span.x,0,span.width,h,juce::Justification::centred,1);
   g.setColour(StudioLook::edge());g.drawHorizontalLine(h-1,0.0f,float(w));
  }
 } centreTitleLook;
 juce::Component::SafePointer<juce::DocumentWindow> titleWindow;
 juce::LookAndFeel* previousWindowLook=nullptr;
 void updateStandaloneTitle(){
  if(!processor.standalone()||!viewportReady)return;
  auto* frame=dynamic_cast<juce::DocumentWindow*>(getTopLevelComponent());
  if(!frame||frame->isUsingNativeTitleBar())return;
  const int mid=frame->getLocalPoint(&centreSurface,juce::Point<int>(centreSurface.getWidth()/2,0)).x;
  if(titleWindow.getComponent()!=frame){
   previousWindowLook=&frame->getLookAndFeel();titleWindow=frame;
   centreTitleLook.anchor=mid;frame->setLookAndFeel(&centreTitleLook);
  }
  if(centreTitleLook.anchor!=mid){centreTitleLook.anchor=mid;frame->repaint(0,0,frame->getWidth(),frame->getTitleBarHeight()+4);}
 }
 #if JUCE_WINDOWS
 bool windowPrepared=false,initialPlacementDone=false;
 sy85::ui::VisibleFrameCache visibleFrameCache;
 sy85::ui::StandalonePaintBoundary standalonePaint;
 void restoreEmbeddedWings(){
  if(auto* owner=wingOwner.getComponent())owner->removeComponentListener(this);
  wingOwner=nullptr;
  browserWing.disconnect();diagnosticWing.disconnect();
  browserDockFailed=diagnosticDockFailed=false;
  for(auto* component:std::initializer_list<juce::Component*>{&browserSurface,&midiSurface,&leftDivider,&rightDivider}){
   if(component->getParentComponent()!=this){addChildComponent(component);component->setTransform(juce::AffineTransform::scale(float(panelScale)));}
  }
 }
 void syncDetachedWings(bool forceLayout){
  if(!viewportReady||!windowPrepared||!initialPlacementDone||!processor.standalone()||!processor.workspace.detachedSides||syncingDock||batchingWings)return;
  juce::ScopedValueSetter<bool> guard(syncingDock,true);
  auto* owner=getTopLevelComponent();
  if(!owner||owner==this||!owner->isOnDesktop()||!owner->getPeer())return;
  const auto hwnd=static_cast<HWND>(owner->getPeer()->getNativeHandle());
  if(!sy85::ui::ownsMessageThreadWindow(hwnd))return;
  if(wingOwner.getComponent()!=owner){
   if(auto* old=wingOwner.getComponent())old->removeComponentListener(this);
   wingOwner=owner;owner->addComponentListener(this);
  }
  auto& pref=processor.workspace;
  const auto mainBounds=owner->getScreenBounds();
  RECT nativeOwner{};
  if(!::GetWindowRect(hwnd,&nativeOwner)||mainBounds.getWidth()<=0)return;
  const int nativeWidth=int(nativeOwner.right-nativeOwner.left);
  if(nativeWidth<=0)return;
  const auto insets=visibleFrameCache.read(hwnd,sy85::ui::nativeRect(nativeOwner));
  const bool ownerVisible=owner->isVisible()&&::IsWindowVisible(hwnd)&&!::IsIconic(hwnd);
  const auto toDock=[](juce::Rectangle<int> r){return sy85::ui::DockRect{r.getX(),r.getY(),r.getWidth(),r.getHeight()};};
  struct PendingWing {sy85::ui::OwnedWingPosition native;int logicalWidth=0;bool moved=false;};
  auto prepareWing=[&](sy85::ui::StandaloneWing& wing,SideSurface& surface,Divider& divider,bool left,bool wanted,int width)->PendingWing{
   bool& failed=left?browserDockFailed:diagnosticDockFailed;
   if(!wanted){failed=false;wing.reveal(false);return {};}
   if(!ownerVisible){wing.reveal(false);return {};}
   if(failed)return {};
   const bool moved=surface.getParentComponent()!=&wing.stage;
   if(moved){
    surface.setTransform(juce::AffineTransform{});divider.setTransform(juce::AffineTransform{});
    wing.stage.addAndMakeVisible(surface);wing.stage.addAndMakeVisible(divider);
   }
   const int pixels=sy85::ui::scaledWidth(width+sy85::ui::dividerWidth+2*sy85::ui::margin,pref.width);
   const auto bounds=sy85::ui::dockWing(toDock(mainBounds),pixels,left);
   wing.seedGeometry({bounds.x,bounds.y,bounds.width,bounds.height});
   if(!wing.connect(hwnd)){
    wing.disconnect();failed=true;
    append("Independent side window unavailable | Toggle it off and on to retry, or choose reserve side space under Patch Actions");
    return {};
   }
   // Use the owner's native/logical ratio, not the pane's current monitor.
   // All screen positioning is performed in a single native batch.
   const int physical=sy85::ui::wingPhysicalWidth(width,pref.width,nativeWidth,mainBounds.getWidth());
   return {{wing.nativeHandle(),physical},pixels,moved};
  };
  const auto left=prepareWing(browserWing,browserSurface,leftDivider,true,showSlots,std::clamp(pref.browserWidth,sy85::ui::browserMin,sy85::ui::browserMax));
  const auto right=prepareWing(diagnosticWing,midiSurface,rightDivider,false,showLog,std::clamp(pref.diagnosticsWidth,sy85::ui::diagnosticsMin,sy85::ui::diagnosticsMax));
  if(!sy85::ui::alignOwnedWings(hwnd,left.native,right.native,insets,sy85::ui::dockSeamOverlap)){
   // Fail closed instead of revealing a wrongly positioned pane or retrying
   // endlessly on every timer tick. Explicit toggle permits another attempt.
   if(left.native.pane){browserWing.reveal(false);browserDockFailed=true;}
   if(right.native.pane){diagnosticWing.reveal(false);diagnosticDockFailed=true;}
   append("Independent panel positioning failed | Toggle panel off and on to retry");
   return;
  }
  auto layoutWing=[&](sy85::ui::StandaloneWing& wing,SideSurface& surface,Divider& divider,bool isLeft,const PendingWing& pending){
   if(!pending.native.pane)return;
   // A pane across a mixed-DPI boundary can have different JUCE logical
   // dimensions. Fit its controls to the actual peer width, while physical
   // docking remains tied to the instrument.
   const double scale=panelScale*std::max(1,wing.getWidth())/pending.logicalWidth;
   const bool resized=wing.geometry(scale);
   if(pending.moved||resized||forceLayout||(!isLeft&&diagnosticLayoutDirty)){
    auto body=wing.body().reduced(sy85::ui::margin);
    divider.setBounds(isLeft?body.removeFromRight(sy85::ui::dividerWidth):body.removeFromLeft(sy85::ui::dividerWidth));
    surface.setBounds(body);surface.showPlaceholder(false);
    if(isLeft){layoutBrowser();}
    else {diagnosticViewport.setVisible(true);diagnosticViewport.setBounds(surface.getLocalBounds());layoutDiagnostics();}
   }
   if(!wing.updateCorners(hwnd,sy85::ui::nativeWingRadius(nativeWidth,mainBounds.getWidth())))
    append("Side panel corner mask unavailable | Using fallback outline");
   wing.reveal(true);
  };
  layoutWing(browserWing,browserSurface,leftDivider,true,left);
  layoutWing(diagnosticWing,midiSurface,rightDivider,false,right);
 }
 void componentMovedOrResized(juce::Component& component,bool,bool)override{
  if(wingOwner.getComponent()==&component)syncDetachedWings(false);
 }
 void componentVisibilityChanged(juce::Component& component)override{
  if(wingOwner.getComponent()==&component)syncDetachedWings(false);
 }
 void componentBeingDeleted(juce::Component& component)override{
  if(wingOwner.getComponent()==&component){browserWing.disconnect();diagnosticWing.disconnect();wingOwner=nullptr;}
 }

 // Centre the visible launch group exactly once. Later toggles, drags,
 // resizing, editor-mode changes and restored hardware patches cannot
 // pull the centre toward either panel.
 void centreStandaloneAtLaunch(){
  if(initialPlacementDone||!windowPrepared||!viewportReady||!processor.standalone())return;
  auto* owner=getTopLevelComponent();
  if(!owner||owner==this||!owner->isOnDesktop()||!owner->getPeer()||!owner->isVisible())return;
  const auto hwnd=static_cast<HWND>(owner->getPeer()->getNativeHandle());
  if(!sy85::ui::ownsMessageThreadWindow(hwnd)||!::IsWindowVisible(hwnd)||::IsIconic(hwnd))return;
  RECT r{};MONITORINFO info{};info.cbSize=sizeof(info);
  if(!::GetWindowRect(hwnd,&r)||!::GetMonitorInfoW(::MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info))return;
  const auto raw=sy85::ui::nativeRect(r);
  const auto insets=visibleFrameCache.read(hwnd,raw);
  const auto& pref=processor.workspace;
  const int logical=owner->getScreenBounds().getWidth();
  if(raw.width<=0||logical<=0)return;
  const int left=pref.detachedSides&&showSlots?sy85::ui::wingPhysicalWidth(std::clamp(pref.browserWidth,sy85::ui::browserMin,sy85::ui::browserMax),pref.width,raw.width,logical):0;
  const int right=pref.detachedSides&&showLog?sy85::ui::wingPhysicalWidth(std::clamp(pref.diagnosticsWidth,sy85::ui::diagnosticsMin,sy85::ui::diagnosticsMax),pref.width,raw.width,logical):0;
  initialPlacementDone=true;
  if(::IsZoomed(hwnd))return;
  const auto target=sy85::ui::centreStartupGroup(raw,insets,sy85::ui::nativeRect(info.rcWork),left,right,sy85::ui::dockSeamOverlap);
  if(target.x==raw.x&&target.y==raw.y)return;
  juce::ScopedValueSetter<bool> guard(syncingDock,true);
  if(!::SetWindowPos(hwnd,nullptr,target.x,target.y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER))
   append("Initial window centring unavailable | Move the instrument manually");
 }
 void prepareStandaloneWindow(){
  if(windowPrepared||!processor.standalone())return;
  auto* window=getTopLevelComponent();
  if(!window||window==this||!window->isOnDesktop())return;
  auto* peer=window->getPeer();
  if(!peer)return;
  windowPrepared=true;
  if(auto* frame=dynamic_cast<juce::ResizableWindow*>(window))
   frame->setBackgroundColour(juce::Colour(sy85::ui::theme::chassisBottom));
  // Avoid recreating a Direct2D surface at each width change. Select once,
  // after attachment, and never change the renderer of a host-owned peer.
  const auto engines=peer->getAvailableRenderingEngines();
  for(int i=0;i<engines.size();++i){
   if(!engines[i].containsIgnoreCase("software")&&!engines[i].containsIgnoreCase("GDI"))continue;
   if(peer->getCurrentRenderingEngine()!=i)peer->setCurrentRenderingEngine(i);
   break;
  }
  const int actual=peer->getCurrentRenderingEngine();
  if(actual>=0&&actual<engines.size())append(juce::String("Window renderer | ")+engines[actual]);
  const auto installed=standalonePaint.attach(static_cast<HWND>(peer->getNativeHandle()));
  append(installed?"Window paint boundary | erase suppressed":"Window paint boundary unavailable | normal JUCE painting");
 }
 #endif
 void fitWings(int previousLeft){
  if(!viewportReady)return;
  using namespace sy85::ui;
  auto& pref=processor.workspace;
  const auto columns=contentColumns(pref);
  #if JUCE_WINDOWS
  // In independent mode a toggle or divider drag must not resize, move,
  // repaint or reflow the instrument's native peer.
  if(pref.detachedSides&&logicalWidth==workspaceMinWidth&&previousLeft==0){
   syncDetachedWings(false);return;
  }
  if(!pref.detachedSides)restoreEmbeddedWings();
  #endif
  // Reserved wings need no native resize or centre reflow on visibility changes.
  if(pref.reserveSides&&columns.total()==logicalWidth&&previousLeft==columns.left()){
   setSideVisibility();
   return;
  }
  const auto plan=wingResize(pref,previousLeft,getHeight());
  const int width=plan.width;
  const int shift=plan.shift;
  auto* window=processor.standalone()?getTopLevelComponent():nullptr;
  const int x=window?window->getX():0;
  const int y=window?window->getY():0;
  #if JUCE_WINDOWS
  // Do not touch a host HWND even if the plug-in is opened in a floating
  // Ableton window. Only our visible standalone top-level peer qualifies.
  if(window&&window!=this&&window->isOnDesktop()&&window->getPeer())
   standalonePaint.attach(static_cast<HWND>(window->getPeer()->getNativeHandle()));
  sy85::ui::NativeWingPaintBatch nativeBatch(window&&(width!=getWidth()||shift!=0)?standalonePaint.get():nullptr);
  #endif
  // JUCE may call resized synchronously on both constraint and size changes.
  // Commit the child layout once at the final size, before repositioning the peer.
  {
   juce::ScopedValueSetter<bool> batch(batchingWings,true);
   const int lo=scaledWidth(columns.total(),540),hi=scaledWidth(columns.total(),1350);
   const bool needsTemporaryLimits=getWidth()<lo||getWidth()>hi;
   if(!needsTemporaryLimits)setResizeLimits(lo,480,hi,1600);
   else
    setResizeLimits(std::min(lo,getWidth()),480,std::max(hi,getWidth()),1600);
   setSize(width,plan.height);
   if(needsTemporaryLimits)setResizeLimits(lo,480,hi,1600);
  }
  layoutWorkspace(true);
  updateStandaloneTitle();
  if(window&&window!=this&&window->isOnDesktop()){
   if(auto* display=juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds())){
    auto area=display->userArea;
    const int targetX=std::clamp(x+shift,area.getX(),std::max(area.getX(),area.getRight()-window->getWidth()));
    if(window->getX()!=targetX||window->getY()!=y)window->setTopLeftPosition(targetX,y);
   }
   // The native batch releases after all geometry/title changes are committed.
   // Other platforms and host windows retain normal JUCE invalidation.
  }
 }
 void showSamplePage(bool visible){
  if(showMulti&&visible)return;
  if(visible&&showLibrary)showLibrarian(false);
  showSamples=visible;sampleTools.setToggleState(visible,juce::dontSendNotification);
  envelope.cancelDrag();resizeForPanels();
 }
 int logicalWidth=1120,logicalHeight=sy85::ui::baseHeight; double panelScale=1.0;
 const std::vector<std::vector<int>> pages{{0,1,37,38,39,40,41,42},{29,30,31,32,33,34,35,36},{20,21,22,23},{24,25,26,27,28},{2,3,4,5,6,7,8,9},{12,13,14,15,16,17},{18,19,10,11,43},{44,45,46,47,48,49,50,51},{52,53,54},{55,56,57,58,59,60,61,62},{63,64}};
 std::span<const int> pageControls()const{
  const int n=page.getSelectedId()-1;
  static constexpr std::array<int,5> pitchLevels{sy85::eg::index(96),sy85::eg::index(97),sy85::eg::index(98),sy85::eg::index(99),sy85::eg::index(100)};
  if(n==2&&pitchLevelKnobs)return pitchLevels;
  if(n<0||n>=int(pages.size()))return {};
  return pages[n];
 }

 bool effectsVisible()const{return !showPerformance&&!showMulti&&page.getSelectedId()==8&&!showLibrary&&!showWaves;}
 void refreshEffects(){
  voiceEffects.setSnapshot({static_cast<const uint8_t*>(voice.getData()),voice.getSize()},processor.hardwareLive()&&hasInput()&&hasOutput(),libraryBusy()||slotUnconfirmed);
 }
 bool voiceControlsReady()const{return !workspaceAudition.active()&&!showPerformance&&!showMulti&&voice.getSize()==239&&!slotUnconfirmed&&!processor.recallBusy();}
 void syncPanel(){if(showPerformance||showMulti)return;juce::ScopedValueSetter<bool> guard(syncingUi,true);compare.setEnabled(voiceControlsReady()&&originalVoice.getSize()==239);envelope.setEnabled(voiceControlsReady());if(voice.getSize()==239)processor.applyNativeVoice({static_cast<const uint8_t*>(voice.getData()),voice.getSize()});scrollBody.repaint();for(int j=0;j<8;++j){int i=visibleIds[j]; if(i<0)continue; auto& p=sy85::parameters[i]; sliders[j].setEnabled(voiceControlsReady()&&!sy85::isEffectType(p));functions[j].setToggleState(i==selected,juce::dontSendNotification); if(sy85::isEffectType(p)&&voice.getSize()==239)sliders[j].setTooltip(juce::String(sy85::fx::name(static_cast<const uint8_t*>(voice.getData())[p.offset]).data())+" | Use named selector below");
 if(voice.getSize()==239 && dragGesture[j]<0)sliders[j].setValue(static_cast<const uint8_t*>(voice.getData())[p.offset],juce::dontSendNotification);} if(voice.getSize()!=239)lcd.setText("No voice loaded",juce::dontSendNotification);if(voice.getSize()==239){auto d=static_cast<const char*>(voice.getData());auto name=juce::String::fromUTF8(d+105,8).trim();auto desc=juce::String(sy85::patches::category(name.toStdString()));auto w=sy85::waves::reference({static_cast<const uint8_t*>(voice.getData()),voice.getSize()});if(w.preset()&&w.number>=1&&w.number<=244)desc+=" / "+juce::String(sy85::waves::names[w.number].data());lcd.setText("VOICE EDIT   "+name+"\n"+page.getText()+" | "+desc,juce::dontSendNotification);} refreshEffects();if(showEnvelope)envelope.setModel(sy85::eg::forPage(page.getSelectedId()-1),{static_cast<const uint8_t*>(voice.getData()),voice.getSize()},selected); }
 void loadPage(){juce::ScopedValueSetter<bool> guard(syncingUi,true);for(int k=0;k<11;++k)sectionButtons[k].setToggleState(k==page.getSelectedId()-1,juce::dontSendNotification);int n=page.getSelectedId()-1;if(n<0||n>=(int)pages.size())return;auto controls=pageControls();for(int j=0;j<8;++j){int i=j<(int)controls.size()?controls[j]:-1;visibleIds[j]=i;sliders[j].setVisible(!showPerformance&&!showMulti);labels[j].setVisible(!showPerformance&&!showMulti);functions[j].setVisible(!showPerformance&&!showMulti);functions[j].setEnabled(i>=0);if(i>=0){auto& p=sy85::parameters[i];labels[j].setText(p.name,juce::dontSendNotification);sliders[j].setTooltip(sy85::isEffectType(p)?"Use named FX selector below; algorithm changes read back the hardware.":"");sliders[j].setRange(p.minimum,p.maximum,1);}else{labels[j].setText("",juce::dontSendNotification);functions[j].setToggleState(false,juce::dontSendNotification);sliders[j].setEnabled(false);sliders[j].setRange(0,127,1);sliders[j].setValue(0,juce::dontSendNotification);}}updateEnvelopeControls();syncPanel();}
 juce::TextButton refresh{"Reconnect MIDI"},import{"Import SYX"},save{"Save patch SYX"},clear{"Clear"}; juce::TextButton request{"Receive Current Voice"}, send{"Send to Edit Buffer"};  juce::TextButton compare{"Restore selected"}; juce::ToggleButton autoExit{"Auto EXIT"}; juce::TextButton remoteExitButton{"Remote EXIT"}; sy85::ui::FineSlider exitDelay; sy85::RemoteExitSequence exitSequence; uint64_t voiceDeadline=0; bool dirty=false; juce::MemoryBlock originalVoice; int selected=0; juce::ComboBox parameter; sy85::ui::FineSlider cutoff; juce::Label cutoffLabel; juce::MemoryBlock voice; juce::TextEditor log; sy85::ui::InstrumentBrand title; juce::Label versionLabel; juce::Array<juce::MidiDeviceInfo> ins,outs; std::unique_ptr<juce::MidiInput> input; std::unique_ptr<juce::MidiOutput> output; std::unique_ptr<juce::FileChooser> chooser; juce::CriticalSection lock; juce::StringArray pending; juce::Array<juce::MidiMessage> received; juce::MemoryBlock latest;
 juce::TextButton sampleReceive{"Retrieve sample (SDS)"}, sampleCancel{"Cancel SDS"}, sampleSave{"Export PCM WAV"};
 sy85::ui::FineSlider sampleNumber, sampleDevice;
 std::unique_ptr<sy85::SdsTransport> sds;
 sy85::sds::Bytes sampleWav;
 std::optional<sy85::WaveReference> requestedWave;
 bool sdsActive() const {return sds && (sds->state()==sy85::sds::Session::State::header || sds->state()==sy85::sds::Session::State::data);}
 static uint64_t nowMs(){return uint64_t(juce::Time::getMillisecondCounterHiRes());}
 void cancelSds(){cancelPatchLoad();cancelExit();voiceDeadline=0;if(sdsActive())sds->cancel();sds.reset();requestedWave.reset();sampleCancel.setEnabled(false);}
 uint64_t bridgeStarted=0,loggedTx=0,lastTxLog=0,lastRetry=0;
 bool launchAttempted=false,bridgeWasReady=false;
 bool bridgeMode()const{return !processor.standalone()&&processor.getRouting()==sy85::MidiRouting::hybrid;}
 bool bridgeReady() const {return bridgeMode()&&processor.bridgeConnection().ready();}
 void launchBridge(bool automatic){
  auto exe=sy85::bridgeExecutable();
  if(!exe.existsAsFile()){append("Bundled MIDI helper missing. Reinstall the complete VST3 bundle.");return;}
  if(!exe.startAsProcess(automatic?"--auto":""))append("Unable to launch compiled bridge helper.");
 }
 void openBridge(){
  auto& connection=processor.bridgeConnection();
  connection.setListening(true);
  if(!connection.requested())connection.configure(true);
  bridgeStarted=nowMs();lastRetry=bridgeStarted;launchAttempted=connection.ready();bridgeWasReady=connection.ready();
 }
 void pollBridge(){
  if(!bridgeMode())return;
  auto& connection=processor.bridgeConnection();
  if(!connection.requested())openBridge();
  juce::Array<juce::MidiMessage> frames;processor.drainBridgeUi(frames);
  for(const auto& message:frames)handleIncomingMidiMessage(nullptr,message);
  const bool active=bridgeReady();
  if(active&&!bridgeWasReady){append("SysEx bridge connected");launchAttempted=true;}
  if(!active&&bridgeWasReady){slots={};hardwareBrowser.clearSelection();
   if(showMulti)disconnectMulti();songCatalog.clear();hardwareBrowser.setSongNames(songCatalog.entries());
   dirty=false;voiceDeadline=performanceDeadline=0;cancelPatchLoad();hardwareFollow.reset();exitSequence.disconnected();processor.resetPerformanceProof();sds.reset();requestedWave.reset();sampleCancel.setEnabled(false);
   {juce::ScopedLock guard(lock);received.clear();pending.clear();}
   append("MIDI disconnected | Local patch retained; reconnect will verify before live editing.");
   bridgeStarted=nowMs();launchAttempted=false;
  }
  bridgeWasReady=active;
  
  auto status=connection.getStatus();
  if(status==sy85::BridgeClient::Status::busy){bridgeStatus.setText("MIDI busy (other instance)",juce::dontSendNotification);if(!processor.recallBusy()&&nowMs()-lastRetry>=2000){lastRetry=nowMs();connection.configure(true);}return;}
  if(status==sy85::BridgeClient::Status::unavailable){bridgeStatus.setText("MIDI connection unavailable",juce::dontSendNotification);return;}
  if(!processor.recallBusy()&&!active&&!launchAttempted&&nowMs()-bridgeStarted>1000){launchAttempted=true;launchBridge(true);}
  auto sent=processor.getAutomationTxCount();
  bridgeStatus.setText(active?(processor.isAutomationArmed()?"Connected  |  Live editing":"Connected  |  Receive or send voice"):(launchAttempted&&nowMs()-bridgeStarted>6000?"MIDI unavailable | Diagnostics":"Connecting MIDI..."),juce::dontSendNotification);
  if(sent!=loggedTx&&nowMs()-lastTxLog>=1000){
   loggedTx=sent;lastTxLog=nowMs();append("Automation parameter messages queued to bridge (total): "+juce::String(juce::int64(sent)));
  }
 }
 bool hasOutput() const {return output!=nullptr || processor.managedMidi() || bridgeReady();}
 bool hasInput() const {return input!=nullptr || processor.managedMidi() || bridgeReady();}
 bool sendMidi(const juce::MidiMessage& m){
  if(processor.recallBusy()||processor.multiRecallOwned())return false;
  if(!sy85::allowedBridgeTx({m.getRawData(),size_t(m.getRawDataSize())})){append("SysEx TX rejected: unsupported command");return false;}
  if(bridgeReady()){
   if(processor.bridgeConnection().send(m))return true;
   append("Bridge TX failed");return false;
  }
  if(output){output->sendMessageNow(m);return true;}
  if(processor.managedMidi()){if(processor.queueSysEx(m))return true;append("TX queue full; message not sent");}
  else append("No MIDI connection; message not sent");
  return false;
 }

 void startSds(){if(libraryBusy()||slotUnconfirmed)return;processor.disarmPerformanceLive();dirty=false;envelope.cancelDrag();processor.disarmAutomation(true);cancelExit();voiceDeadline=0;if(!hasInput()||!hasOutput()||sdsActive()){append("Select both MIDI ports; finish any active transfer first");return;}processor.stopAudition();dirty=false;sampleWav.clear();sampleSave.setEnabled(false);{juce::ScopedLock guard(lock);received.clear();}try{requestedWave.reset();if(voice.getSize()==239)requestedWave=sy85::nativeVoice({static_cast<const uint8_t*>(voice.getData()),voice.getSize()}).wave;sds=std::make_unique<sy85::SdsTransport>((unsigned)sampleDevice.getValue(),(unsigned)sampleNumber.getValue(),[this](const auto& b){if(hasOutput())sendMidi(juce::MidiMessage(b.data(),(int)b.size()));});sds->start(nowMs());sampleCancel.setEnabled(true);append("Experimental SDS sample request sent");}catch(const std::exception& e){cancelSds();append(e.what());}}
 void append(const juce::String& s){
  auto line="["+juce::String((juce::int64)nowMs())+" ms] "+s+"\n";
  if(line.length()>50000)line=line.substring(0,50000)+" [truncated]\n";
  const int direction=s.startsWith("RX")||s.startsWith("F0 ")?1:s.startsWith("TX")||s.startsWith("Automation parameter messages")?2:0;
  logChars+=line.length();logHistory.push_back({line,direction});bool pruned=false;
  while(logChars>100000||logHistory.size()>2000){logChars-=logHistory.front().line.length();logHistory.pop_front();pruned=true;}
  if(logPaused)return;
  if(pruned)logNeedsRebuild=true;
  if(logNeedsRebuild)return;
  if(logVisible(logHistory.back())){log.moveCaretToEnd();log.insertTextAtCaret(line);}
 }
 bool sendExit(bool pressed){if(!hasOutput())return false;auto b=sy85::remoteExit(pressed);if(!sendMidi(juce::MidiMessage(b.data(),(int)b.size())))return false;append(pressed?"TX remote EXIT press":"TX remote EXIT release");return true;}
 void scheduleExit(sy85::RemoteExitSequence::Trigger trigger){
  exitSequence.schedule(trigger,nowMs(),uint64_t(exitDelay.getValue()),hasOutput()&&!sdsActive(),autoExit.getToggleState());
 }
 void cancelExit(){exitSequence.cancel(hasOutput(),[this](bool pressed){return sendExit(pressed);});}
 void tickExit(){exitSequence.tick(nowMs(),hasOutput(),sdsActive(),autoExit.getToggleState(),[this](bool pressed){return sendExit(pressed);});}

 void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& m) override {
  // Managed input already counted on the audio output path; direct/bridge
  // readback notes are observed once here, even if the hardware is silent.
  if(!processor.managedMidi())processor.observeMultiMidi(m);
  if(m.isMidiClock() || m.isActiveSense()) return;
  juce::ScopedLock guard(lock);
  if(m.isSysEx()){if(received.size()<256) received.add(m);}
  else {if((sy85::selectionByte({m.getRawData(),size_t(m.getRawDataSize())})||(m.getRawDataSize()==1&&(m.getRawData()[0]==0xfa||m.getRawData()[0]==0xfb)))&&received.size()<256)received.add(m);
   if(pending.size()<256) pending.add("RX "+m.getDescription()+" | "+juce::String::toHexString(m.getRawData(),m.getRawDataSize(),1).toUpperCase());}
 }
 void loadParameter(){juce::ScopedValueSetter<bool> guard(syncingUi,true);syncPanel();if(selected<0||size_t(selected)>=sy85::automationCount)return;auto& p=sy85::parameters[selected]; cutoff.setEnabled(voiceControlsReady()&&!sy85::isEffectType(p));cutoff.setRange(p.minimum,p.maximum,1); if(voice.getSize()==239 && cutoffGesture<0) cutoff.setValue(static_cast<const uint8_t*>(voice.getData())[p.offset],juce::dontSendNotification);}
 sy85::pf::Bytes historySnapshot(){
  if(showMulti)return processor.readMulti().raw;
  if(showPerformance)return processor.readPerformance().raw;
  juce::MemoryBlock b;processor.readVoice(b);
  if(!b.getSize())return {};
  auto* p=static_cast<const uint8_t*>(b.getData());return {p,p+b.getSize()};
 }
 void historyGesture(bool begin){if(begin)history.begin();else history.end();}
 void recordHistory(const sy85::pf::Bytes& a,const sy85::pf::Bytes& b,bool liveSafe){
  if(seenMidiEpoch==processor.midiEpoch())history.record(a,b,seenMidiEpoch,liveSafe);
 }
 bool canHistory(bool redo){
  return !libraryBusy()&&!slotUnconfirmed&&!showLibrary&&!showSamples&&!processor.isNative()&&
   seenMidiEpoch==processor.midiEpoch()&&!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands()&&
   history.can(historySnapshot(),seenMidiEpoch,redo);
 }
 bool applyHistory(bool redo,bool preferSoundParameter=false){
  if(!canHistory(redo))return false;
  const auto before=historySnapshot();const auto epoch=seenMidiEpoch;
  bool liveSent=false;
  const bool ok=history.step(before,epoch,redo,[&](const auto& expected,const auto& target,bool liveSafe){
   bool accepted=false;
   if(showMulti){
    processor.withMultiAuthority(epoch,[&]{
     if(multiLive.active()&&(!multiAuthority()||!multiLive.settled(expected)))return;
     accepted=processor.editMulti(expected,target);liveSent=accepted&&multiLive.active();
    });
   }else{
    processor.withPatchAuthority(epoch,showPerformance,[&]{
     if(historySnapshot()!=expected)return;
     const bool ready=liveSafe&&hasInput()&&hasOutput()&&!processor.isNative();
     if(showPerformance){
      auto p=processor.readPerformance();
      if(p.live&&!processor.settledPerformance())return;
      accepted=processor.editPerformance(expected,target);
      if(accepted&&ready&&p.live&&p.confirmed){
       if(!processor.readPerformance().live||(preferSoundParameter&&sy85::pf::singleLayerSwitchEdit(expected,target)>=0)){
        transmitPerformance();fxBulkUntil=nowMs()+300;
       }
       liveSent=true;
      }
     }else{
      if(!sy85::validSessionVoice(target))return;
      const bool wasLive=processor.hardwareLive();
      if(preferSoundParameter){
       // The graph already verifies the current Voice and connection. For a
       // reversible mapped parameter undo/redo, send the same lightweight
       // edit used during its slider sweep. Avoid bulk reset / auto EXIT.
       if(!graphSoundReady())return;
       if(ready&&wasLive)if(auto change=sy85::studio::soundHistoryParameter(expected,target)){
        selected=change->index;parameter.setSelectedId(selected+1,juce::dontSendNotification);
        const auto& field=sy85::parameters[selected];
        {juce::ScopedValueSetter<bool> guard(syncingUi,true);
         cutoff.setRange(field.minimum,field.maximum,1);cutoff.setValue(change->value,juce::dontSendNotification);}
        commit(false,false); // balance host gesture; do not add a new history entry
        accepted=historySnapshot()==target;
        if(!accepted){dirty=false;processor.disarmAutomation(true);slotUnconfirmed=true;return;}
        liveSent=true;
        if(!bridgeMode()){
         dirty=true;liveSent=flushDirectEdit();
         if(!liveSent){processor.disarmAutomation(true);slotUnconfirmed=true;append("History parameter TX rejected | Receive Voice before further edits");}
        }
        return;
       }
      }
      // Never restore a snapshot into a different patch/host recall.
      dirty=false;processor.rememberVoice(juce::MemoryBlock(target.data(),target.size()));
      pullVoice();latest=voice;accepted=historySnapshot()==target;
      if(accepted&&ready&&wasLive){transmit();fxBulkUntil=nowMs()+300;liveSent=true;}
     }
    });
   }
   return accepted;
  });
  if(ok){
   if(showMulti)refreshMulti();else if(showPerformance)refreshPerformance();else loadParameter();
   append(juce::String(redo?"Redo":"Undo")+(liveSent?" | Live edit requested":" | Local edit restored; explicit Send/Apply to audition"));
  }
  return ok;
 }
 void commit(bool gesture=false,bool addHistory=true){
  if(!voiceControlsReady()||selected<0||size_t(selected)>=sy85::automationCount||sy85::isEffectType(sy85::parameters[selected]))return;
  const auto before=historySnapshot();
  if(!gesture)processor.beginGesture(selected);
  processor.editHostParameter(selected,(int)cutoff.getValue());
  if(!gesture)processor.endGesture(selected);
  pullVoice();const auto after=historySnapshot();
  if(before.size()==239&&after.size()==239){
   bool single=true;for(size_t k=0;k<before.size()-2;++k)if(before[k]!=after[k]&&k!=size_t(sy85::parameters[selected].offset))single=false;
   if(single){if(addHistory)recordHistory(before,after,true);}else history.clear();
  }
  syncPanel();
 }
 bool flushDirectEdit(){
  if(!dirty||bridgeMode())return true;
  dirty=false;
  if(selected<0||size_t(selected)>=sy85::automationCount||sy85::isEffectType(sy85::parameters[selected])||
     !processor.hardwareLive()||sdsActive()||processor.isNative()||!hasOutput()||voice.getSize()!=239)return false;
  auto b=sy85::parameterChange(sy85::parameters[selected],(int)cutoff.getValue());
  if(!sendMidi(juce::MidiMessage(b.data(),(int)b.size())))return false;
  append("TX voice parameter | "+juce::String::toHexString(b.data(),(int)b.size(),1).toUpperCase());return true;
 }
 void updateEnvelopeControls(){
  const bool available=sy85::eg::forPage(page.getSelectedId()-1)!=sy85::eg::Kind::none;
  if(!available)showEnvelope=false;
  pitchKnobs.setVisible(page.getSelectedId()==3);pitchKnobs.setButtonText(pitchLevelKnobs?"Pitch rates":"Pitch levels");
  graphButton.setVisible(available);graphButton.setButtonText(showEnvelope?"Hide EG graph":"Show EG graph");
  graphButton.setToggleState(showEnvelope,juce::dontSendNotification);envelope.setVisible(available&&showEnvelope);
 }
 bool beginGraphEdit(int i){
  if(!voiceControlsReady()||sdsActive()||i<0||size_t(i)>=sy85::automationCount)return false;
  flushDirectEdit();
  selected=i;parameter.setSelectedId(i+1,juce::dontSendNotification);loadParameter();
  graphGesture=i;historyGesture(true);processor.beginGesture(i);return true;
 }
 void editGraph(int i,int value){
  if(graphGesture!=i||!voiceControlsReady()||sdsActive())return;
  if(i!=selected){flushDirectEdit();selected=i;parameter.setSelectedId(i+1,juce::dontSendNotification);loadParameter();}
  cutoff.setValue(value,juce::dontSendNotification);commit(true);
  if(!bridgeMode()&&processor.hardwareLive()&&!processor.isNative()&&hasOutput())dirty=true;
 }
 void endGraphEdit(int i){if(graphGesture==i){processor.endGesture(i);graphGesture=-1;historyGesture(false);flushDirectEdit();}}
 sy85::SlotHistory slots;
 juce::MemoryBlock cleanVoice;
 sy85::pf::Bytes cleanPerformance,readMixer;
 sy85::Monitor monitor;
 struct FxMonitorTransaction {
  sy85::pf::Bytes base;
  sy85::Monitor held;
  uint64_t epoch;
  int param,target;
 };
 std::optional<FxMonitorTransaction> fxMonitor;
 bool fxMaskUncertain=false;
 void abortFxMonitor(){
  if(!fxMonitor)return;
  fxMonitor.reset();fxMaskUncertain=true;
  append("FX readback interrupted | Logical mixer retained; check hardware levels before receiving or sending again");
 }
 bool finishFxMonitor(std::span<const uint8_t> reply){
  if(!fxMonitor)return false;
  auto tx=std::move(*fxMonitor);fxMonitor.reset();
  auto merged=sy85::mergeMonitoredFxReadback(tx.base,tx.held,reply,tx.param,tx.target);
  bool adopted=false;
  if(merged&&hasInput()&&hasOutput())
   processor.withPatchAuthority(tx.epoch,true,[&]{
    if(processor.readPerformance().raw!=tx.base)return;
    if(!processor.rememberPerformance(*merged,true))return;
    processor.armPerformanceLive(*merged,true);
    adopted=processor.readPerformance().live;
   });
  if(adopted){fxMaskUncertain=false;monitor=tx.held;append("RX FX topology verified | Mute/Solo retained; logical mixer levels preserved");return true;}
  processor.resetPerformanceProof();slotUnconfirmed=false;fxMaskUncertain=true;
  append("FX topology readback mismatch | Masked dump rejected; saved logical mixer retained. Check synth levels before receiving again");
  return false;
 }
 sy85::TimedPreview directPreview;
 void emitDirectPreview(sy85::PreviewNote n,bool on){
  if(output)output->sendMessageNow(on?juce::MidiMessage::noteOn(n.channel,n.key,juce::uint8(n.velocity)):juce::MidiMessage::noteOff(n.channel,n.key));
 }
 void stopDirectPreview(){directPreview.stop([this](auto n,bool on){emitDirectPreview(n,on);});}
 bool playAudition(int ch,int key,int vel){
  if(!sy85::validPreview({ch,key,vel})||processor.isNative())return false;
  if(output){directPreview.start({ch,key,vel},nowMs(),[this](auto n,bool on){emitDirectPreview(n,on);});return true;}
  if(processor.playTestNote(ch,key,vel)){if(bridgeReady())append("TX timed preview queued to bridge | Ch "+juce::String(ch)+" note "+juce::String(key));return true;}
  return false;
 }
 int previewLayer=-1;
 bool previewFullBuffer=false;
 uint64_t previewEnd=0,playDue=0,previewBufferAt=0;
 sy85::pf::Bytes previewBase;
 struct Echo{sy85::pf::Bytes bytes;uint64_t until;};
 std::vector<Echo> monitorEchoes;
 bool listening()const{return monitor.active()||previewLayer>=0;}
 bool echo(std::span<const uint8_t> b){
  for(const auto& x:monitorEchoes)if(x.until>=nowMs()&&std::equal(x.bytes.begin(),x.bytes.end(),b.begin(),b.end()))return true;
  return false;
 }
 bool temporary(const sy85::pf::Bytes& b){
  if(b.empty()||!sendMidi(juce::MidiMessage(b.data(),int(b.size()))))return false;
  monitorEchoes.push_back({b,nowMs()+900});return true;
 }
 void forgetMonitor(){
  stopDirectPreview();processor.releaseTestNote();playDue=previewEnd=previewBufferAt=0;previewLayer=-1;previewFullBuffer=false;monitor={};previewBase.clear();
 }
 bool monitorAuthority(){
  if(seenMidiEpoch!=processor.midiEpoch()||!hasInput()||!hasOutput()||processor.isNative()||slotUnconfirmed)return false;
  return showMulti?(multiLive.active()&&multiAuthority()):(showPerformance&&processor.readPerformance().live);
 }
 bool authorised(){return monitorAuthority()&&(showMulti?multiLive.settled(processor.readMulti().raw):processor.settledPerformance());}
 void lostMonitor(){
  forgetMonitor();
  if(showMulti){disconnectMulti();multiPanel.notify("Monitor interrupted | Check hardware levels and receive again");}
  else{processor.resetPerformanceProof();performancePanel.notify("Monitor interrupted | Check hardware and receive again");}
  append("Monitor interrupted | Restore on hardware before receiving again");
 }
 bool setMonitor(int p,int action){
  if(previewLayer>=0||!monitorAuthority()||p<0||p>=(showMulti?16:4))return false;
  auto next=monitor;next.toggle(p,action);
  auto raw=showMulti?processor.readMulti().raw:processor.readPerformance().raw;
  processor.releaseTestNote();
  for(int i=0;i<(showMulti?16:4);++i){
   if(next.silent(i)==monitor.silent(i))continue;
   if(!(showMulti?sy85::multi::value(raw,i,sy85::multi::Field::enabled):sy85::pf::value(raw,i,sy85::pf::Field::enabled)))continue;
   int volume=showMulti?sy85::multi::value(raw,i,sy85::multi::Field::volume):sy85::pf::value(raw,i,sy85::pf::Field::volume);
   if(!temporary(sy85::monitorLevel(showMulti,i,next.silent(i)?0:volume))){lostMonitor();return false;}
  }
  monitor=next;return true;
 }
 bool sendReference(const sy85::pf::Bytes& b,int l){
  using namespace sy85::pf;
  for(size_t k=0;k<liveFields.size();++k){
   auto f=liveFields[k];if(f.subgroup==l+1&&f.number<=1&&!temporary(livePacket(k,wireValue(b,f))))return false;
  }
  return true;
 }
 bool sendPreviewBuffer(const sy85::pf::Bytes& raw,int auditionLayer=-1){
  auto masked=sy85::monitoredPerformance(raw,monitor,auditionLayer);
  if(masked.empty())return false;
  bool sent=false;
  return processor.withPatchAuthority(seenMidiEpoch,true,[&]{
   sent=temporary(sy85::pf::editBuffer(masked));
  })&&sent;
 }
 bool stopPreview(bool clearDisplay=false){
  if(previewLayer<0)return true;
  stopDirectPreview();processor.releaseTestNote();playDue=0;
  const bool full=previewFullBuffer;
  // Avoid back-to-back full dumps when the picker is dismissed immediately.
  // The timer will restore the original after the minimum transfer interval.
  if(full&&clearDisplay&&previewBufferAt&&nowMs()<previewBufferAt+300){previewEnd=previewBufferAt+300;return true;}
  if(!authorised()||processor.readPerformance().raw!=previewBase||
     !(full?sendPreviewBuffer(previewBase):sendReference(previewBase,previewLayer))){lostMonitor();return false;}
  previewLayer=-1;previewFullBuffer=false;previewEnd=previewBufferAt=0;previewBase.clear();
  if(full&&clearDisplay)scheduleExit(sy85::RemoteExitSequence::Trigger::performanceSent);
  return true;
 }
 void stopMonitor(){
  stopDirectPreview();const bool restore=listening();
  processor.releaseTestNote();stopPreview();
  if(monitor.active()&&!setMonitor(0,3))forgetMonitor();
  if(restore){
   processor.bridgeConnection().flushUiCommands();
   for(int i=0;i<25&&processor.managedMidi()&&processor.hasOutgoingMidi();++i)juce::Thread::sleep(4);
  }
 }
 void findVoice(int l,juce::Component& anchor){
  using namespace sy85;
  auto before=processor.readPerformance().raw;
  if(!pf::layerUiEditable(before,l,editBusy())||!pf::assignableBank(before,l))return;
  auto epoch=processor.midiEpoch();
  auto safe=juce::Component::SafePointer<Editor>(this);
  auto box=std::make_unique<ui::SlotPicker>(false,true,authorised(),[](int b,int i){
   auto* f=pf::factoryVoiceAt(b,i);return juce::String(pf::slotLabel(i))+"   "+(f?f->name:"");
  },[safe,before,l,epoch](int b,int i,bool hear){
   if(!safe||epoch!=safe->processor.midiEpoch()||!safe->showPerformance||safe->processor.readPerformance().raw!=before)return false;
   auto next=candidateVoice(before,l,b,i);if(next.empty())return false;
   if(safe->previewFullBuffer){
    // A replacement/commit is a single full dump, not restore + dump.
    // No change to the stored logical patch until Assign is clicked.
    if(!safe->authorised()||nowMs()<safe->previewBufferAt+300)return false;
    safe->stopDirectPreview();safe->processor.releaseTestNote();safe->playDue=0;
    if(hear){
     if(!safe->sendPreviewBuffer(next,l)){safe->stopPreview(true);return false;}
     safe->previewBufferAt=nowMs();safe->previewEnd=0;safe->playDue=nowMs()+450;return true;
    }
    safe->previewLayer=-1;safe->previewFullBuffer=false;safe->previewEnd=safe->previewBufferAt=0;safe->previewBase.clear();
    if(!safe->processor.editPerformance(before,next)){safe->lostMonitor();return false;}
    safe->transmitPerformance(safe->monitor.active());
    return true;
   }
   if(!safe->stopPreview()||safe->editBusy())return false;
   if(!hear)return safe->performancePanel.onEdit(before,next);
   if(!safe->authorised())return false;
   // Reference aliases cannot be represented by live bank parameters.
   // Preserve the exact original bytes, and render M/S as temporary volumes.
   safe->previewFullBuffer=pf::factoryReferenceBank(before,l)||safe->monitor.active();
   safe->previewBase=before;safe->previewLayer=l;safe->previewEnd=0;
   if(!(safe->previewFullBuffer?safe->sendPreviewBuffer(next,l):safe->sendReference(next,l))){
    safe->stopPreview(true);return false;
   }
   safe->previewBufferAt=safe->previewFullBuffer?nowMs():0;safe->playDue=nowMs()+(safe->previewFullBuffer?450:150);return true;
  },[safe,epoch]{if(safe&&safe->processor.midiEpoch()==epoch)safe->stopPreview(true);});
  juce::CallOutBox::launchAsynchronously(std::move(box),anchor.getScreenBounds(),nullptr);
 }
 void tickMonitor(){
  directPreview.tick(nowMs(),[this](auto n,bool on){emitDirectPreview(n,on);});
  std::erase_if(monitorEchoes,[](const Echo& e){return e.until<nowMs();});
  if(listening()&&!monitorAuthority()){lostMonitor();return;}
  if(previewLayer<0)return;
  if(previewEnd&&nowMs()>=previewEnd){stopPreview(true);return;}
  if(playDue&&nowMs()>=playDue){
   playDue=0;auto v=[&](sy85::pf::Field f){return sy85::pf::value(previewBase,previewLayer,f);};
   using F=sy85::pf::Field;
   playAudition(hardwareBrowser.receiveChannel(),std::clamp(60,v(F::noteLow),v(F::noteHigh)),std::clamp(90,v(F::velLow),v(F::velHigh)));
  }
 }

 std::unique_ptr<DeviceWindow> deviceWindow;
 std::unique_ptr<DependencyWorkspace> dependencyWindow;
 juce::TextButton graphWorkspaceButton{"Graph"},hardwareEditorButton{"Hardware editor"};
 bool showGraphWorkspace=true;
 juce::MemoryBlock graphSnapshotBytes;
 bool graphSnapshotValid=false;
 struct StoredPatchRead {
  sy85::studio::dep::Slot slot;
  bool instrument=false;
  uint64_t epoch=0,deadline=0;
  juce::MemoryBlock expected;
 };
 std::optional<StoredPatchRead> storedPatchRead;
 sy85::studio::AutoStoredRead autoStoredRead;
 std::optional<sy85::studio::dep::Slot> storedReadLastSlot;
 uint64_t storedReadAfter=0,storedReadLastEpoch=0;
 std::string storedReadMessage;
 uint64_t nextGraphRefresh=0,graphSoundFastRefreshUntil=0;
 std::optional<sy85::studio::SoundDrag> graphSoundDrag;
 std::optional<sy85::studio::PerformanceDrag> graphPerformanceDrag;
 std::optional<sy85::studio::PerformanceHistoryRequest> pendingGraphPerformanceHistory;
 std::optional<sy85::studio::TrackDrag> graphTrackDrag;
 std::optional<sy85::studio::TrackHistoryRequest> pendingGraphTrackHistory;
 sy85::studio::GraphEditSession graphSession;
 uint64_t graphSessionEpoch=0;
 juce::MemoryBlock graphSessionState;
 juce::MidiOutput* graphSessionOutput=nullptr;
 juce::File graphSessionRecovery,graphSessionEditedCopy;
 struct PendingProjectPreview {
  sy85::studio::GraphPreviewCandidate candidate;
  sy85::studio::HierarchySelection selection;
  sy85::studio::Id root,target;
  uint64_t epoch,due,expires;
  juce::MemoryBlock state;
 };
 std::optional<PendingProjectPreview> pendingProjectPreview;
 struct PendingNativeTrackPreview {
  sy85::studio::TrackEditTicket ticket;
  sy85::studio::Bytes expected;
  int track;
  uint64_t visit,expires;
 };
 std::optional<PendingNativeTrackPreview> pendingNativeTrackPreview;
 bool queueNativeTrackPreview(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& raw,int track){
  pendingNativeTrackPreview.reset();
  if(track<0||track>=16||!sy85::multi::value(raw,track,sy85::multi::Field::enabled)||
     !sy85::studio::performanceTicketMatches(graphTrackBinding(raw,false),ticket))return false;
  if(graphTrackReady()&&playAudition(track+1,60,90))return true;
  pendingNativeTrackPreview=PendingNativeTrackPreview{ticket,raw,track,dependencyWindow->storedReadVisit(),nowMs()+4500};
  return true;
 }
 void tickNativeTrackPreview(){
  if(!pendingNativeTrackPreview)return;
  const auto& p=*pendingNativeTrackPreview;
  if(!graphIsVisible()||!dependencyWindow->followingHardware()||dependencyWindow->storedReadVisit()!=p.visit||
     !sy85::studio::performanceTicketMatches(graphTrackBinding(p.expected,false),p.ticket)){
   pendingNativeTrackPreview.reset();return;
  }
  if(nowMs()>=p.expires){
   dependencyWindow->soundNotice("Preview busy. Click Preview to retry.");
   pendingNativeTrackPreview.reset();return;
  }
  if(graphTrackReady()&&playAudition(p.track+1,60,90))pendingNativeTrackPreview.reset();
 }

 // Keep the original saved buffer until the user leaves the browser context.
 std::function<void()> afterGraphPreview;
 bool graphPreviewReturnRequested=false;
 int pendingGraphSong=-1;
 sy85::studio::Id pendingGraphSongAsset=0;
 uint64_t pendingGraphSongEpoch=0;
 int graphPreviewNote=60,graphPreviewVelocity=90;
 bool graphPreviewNoteSent=false;
 bool graphSessionOpened=false;int graphSessionLayer=-1,graphSessionChannel=1;bool graphSessionRanges=false;
 bool graphSessionRoute()const{
  return processor.standalone()&&graphSessionEpoch==processor.midiEpoch()&&
   graphSessionOutput==output.get()&&hasInput()&&hasOutput()&&!processor.isNative();
 }
 bool graphSessionAuthority(){
  if(!graphSessionRoute()||hardwareBrowser.receiveChannel()!=graphSessionChannel||!showMulti||!multiLive.active()||!multiAuthority()||
     processor.recallBusy()||processor.multiRecallOwned())return false;
  juce::MemoryBlock current;processor.getStateInformation(current);
  return current==graphSessionState;
 }
 // Draft assignments do not grant MIDI authority. Verify the separately
 // confirmed native Song and mixer, then use only the temporary edit buffer.
 bool projectPreviewRoute()const{
  return processor.standalone()&&graphIsVisible()&&dependencyWindow->draftActive()&&
   hasInput()&&hasOutput()&&!processor.isNative()&&processor.midiEpoch()==seenMidiEpoch&&
   !processor.recallBusy()&&!processor.multiRecallOwned();
 }
 juce::String queueProjectPreview(const sy85::studio::GraphPreviewCandidate& candidate){
  pendingProjectPreview.reset();pendingNativeTrackPreview.reset();
  if(!projectPreviewRoute())return "Connect standalone MIDI to hear this project patch.";
  if(showMulti&&(!multiLive.active()||!multiAuthority()))return "Receive the current Song to enable temporary previews.";
  if(!showMulti&&(showPerformance||sy85::pf::capture(candidate.buffer)))
   return "Preview this patch from a verified Song. No hardware change.";
  if(!showMulti&&(!processor.hardwareLive()||dirty||slotUnconfirmed))return "Receive the current Voice to enable previews.";
  if(!sy85::validPreview({hardwareBrowser.receiveChannel(),candidate.note,candidate.velocity}))return "Preview MIDI channel unavailable.";
  const auto ctx=dependencyWindow->browserContext(false);const auto now=nowMs();
  juce::MemoryBlock state;processor.getStateInformation(state);
  pendingProjectPreview=PendingProjectPreview{candidate,ctx.selection,ctx.root,ctx.target,
    processor.midiEpoch(),now,now+6500,std::move(state)};
  if(graphSession.active()&&graphSession.previewOnly()){
   stopDirectPreview();processor.releaseTestNote();
   dependencyWindow->auditioning(true,"PREVIEW | Loading selected sound...",true);
   return "Loading selected sound - audition remains open.";
  }
  return candidate.referenceLayers?"Preview queued: using current hardware Voices for missing local patches.":"Preview queued. Keep sequencer stopped; release any held notes.";
 }
 void tickProjectPreview(){
  if(!pendingProjectPreview)return;
  auto& p=*pendingProjectPreview;const auto now=nowMs();
  auto cancel=[this](juce::String why){pendingProjectPreview.reset();contextBrowser.setNotice(why);append("Project preview | "+why);};
  if(!projectPreviewRoute()||p.epoch!=processor.midiEpoch()){
   cancel("Preview cancelled: connection or graph changed.");return;
  }
  const auto ctx=dependencyWindow->browserContext(false);juce::MemoryBlock state;processor.getStateInformation(state);
  if(ctx.root!=p.root||ctx.target!=p.target||ctx.selection!=p.selection||
     dependencyWindow->projectPreviewCandidate()!=std::optional<sy85::studio::GraphPreviewCandidate>(p.candidate)||state!=p.state){
   cancel("Preview cancelled: selection or hardware snapshot changed.");return;
  }
  if(now>=p.expires){cancel("Preview busy. Select the current item again to retry.");return;}
  if(now<p.due||libraryBusy()||slotUnconfirmed||graphSoundDrag||graphPerformanceDrag||graphTrackDrag||
     pendingGraphPerformanceHistory||pendingGraphTrackHistory||processor.hasOutgoingMidi()||
     processor.bridgeConnection().hasPendingUiCommands())return;
  {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
  // Never change modes underneath held notes; wait for their release.
  const auto keys=processor.keyDisplay();
  if(std::any_of(keys.keys.begin(),keys.keys.end(),[](bool down){return down;}))return;
  if(!showMulti){
   auto candidate=std::move(p.candidate);pendingProjectPreview.reset();
   startWorkspaceAudition(std::move(candidate.buffer));return;
  }
  if(!multiLive.active()||!multiAuthority()){cancel("Preview requires a verified current Song.");return;}
  auto m=processor.readMulti();
  if(now<multiQuarantine||now<storedReadAfter||!m.active||!sy85::multi::valid(m.raw)||m.raw[31]!=multiSong||
     !multiLive.settled(m.raw))return;
  // Normal timer has processed input first. Recheck its queue immediately
  // before ownership, including MIDI brought in by the managed audio thread.
  if(processor.managedMidi()){
   juce::MidiBuffer incoming;processor.drainSysEx(incoming);
   for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());
  }
  {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
  if(!graphSession.beginPreview(p.candidate,m.raw,now)){cancel("Preview unavailable: unsupported patch data.");return;}
  graphPreviewNote=p.candidate.note;graphPreviewVelocity=p.candidate.velocity;
  graphPreviewReturnRequested=false;afterGraphPreview={};graphPreviewNoteSent=false;
  graphSessionEpoch=p.epoch;graphSessionState=std::move(state);graphSessionOutput=output.get();
  graphSessionChannel=hardwareBrowser.receiveChannel();
  pendingProjectPreview.reset();stopDirectPreview();processor.releaseTestNote();
  graphSessionOpened=false;graphSessionRecovery=juce::File{};graphSessionEditedCopy=juce::File{};
  processor.setGraphSessionRouting(true);startTimerHz(40);
  dependencyWindow->auditioning(true,"PREVIEW | Checking current Song...",true);
  patchStatus.setText("Temporary hardware preview",juce::dontSendNotification);
  contextBrowser.setNotice("Verifying and auditioning selected patch...");
  append("Project preview | Temporary edit buffer only; no stored bank write");
 }
 bool graphModeProbeReady(){
  return processor.standalone()&&graphIsVisible()&&showMulti&&nowMs()>=storedReadAfter&&graphBackupReady()&&graphTrackReady();
 }
 void startGraphModeProbe(bool instrument){
  if(!graphModeProbeReady())return;
  const auto target=dependencyWindow->editSessionTarget(instrument);
  if(!target)return;
  const auto capturedVisit=dependencyWindow->storedReadVisit();
  const auto [initialLayer,initialRanges]=dependencyWindow->editSessionLayer();
  const auto capturedEpoch=processor.midiEpoch();
  juce::MemoryBlock captured;processor.getStateInformation(captured);
  const auto name=juce::String(sy85::studio::dep::patchName(target->stored)).trim();
  juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,
   "Edit "+name+" live",
   "Stop playback, release any notes and preserve important unsaved hardware edits. Studio will temporarily load this exact patch in its edit buffer. Play the SY85, but do not change programs or use its panel controls. Return to Song restores the original buffer and saves an edited SYX copy locally. No stored patch or Song is written.",
   "Start editing","Cancel",this,juce::ModalCallbackFunction::create(
    [safe=juce::Component::SafePointer<Editor>(this),instrument,target,capturedVisit,capturedEpoch,captured,initialLayer,initialRanges](int result){
    if(!safe||!result||!safe->graphModeProbeReady()||capturedEpoch!=safe->processor.midiEpoch()||
       safe->dependencyWindow->editSessionTarget(instrument)!=target||safe->dependencyWindow->storedReadVisit()!=capturedVisit)return;
    juce::MemoryBlock current;safe->processor.getStateInformation(current);if(current!=captured)return;
    auto mixer=safe->processor.readMulti().raw;
    if(!safe->graphSession.begin(*target,mixer,safe->nowMs()))return;
    safe->stopDirectPreview();safe->processor.releaseTestNote();
    safe->graphSessionEpoch=capturedEpoch;safe->graphSessionState=current;
    safe->graphSessionOutput=safe->output.get();safe->graphSessionChannel=safe->hardwareBrowser.receiveChannel();
    safe->processor.setGraphSessionRouting(true);safe->startTimerHz(40);
    safe->graphSessionLayer=instrument?initialLayer:-1;safe->graphSessionRanges=instrument&&initialRanges;
    safe->graphSessionOpened=false;safe->graphSessionRecovery=juce::File{};safe->graphSessionEditedCopy=juce::File{};
    safe->dependencyWindow->auditioning(true,"LIVE SESSION | Verifying Song and selected patch...");
    safe->append("Graph live session | "+juce::String(sy85::studio::dep::slotName(target->slot)));
   }));
 }
 bool graphSessionSave(const sy85::studio::Bytes& raw,bool edited){
  auto dir=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
      .getChildFile("SY85Studio").getChildFile("Recovered Patches");
  if(!dir.createDirectory().wasOk())return false;
  auto name=juce::String(sy85::studio::dep::patchName(raw)).trim();
  auto file=dir.getNonexistentChildFile(juce::File::createLegalFileName((edited?"Graph edited - ":"Before graph session - ")+name),".syx");
  if(!file.replaceWithData(raw.data(),raw.size()))return false;
  (edited?graphSessionEditedCopy:graphSessionRecovery)=file;
  append(juce::String(edited?"Verified edited patch copy: ":"Original edit-buffer recovery: ")+file.getFullPathName());
  return true;
 }
 void graphSessionRefreshUI(){
  if(!dependencyWindow||!graphSessionOpened||graphSession.previewOnly())return;
  dependencyWindow->sessionEditor().update(graphSession.desired(),graphSession.editing(),graphSession.closing(),
   graphSession.canHistory(false),graphSession.canHistory(true));
 }
 void leaveGraphPreview(std::function<void()> next={}){
  if(!graphSession.active()||!graphSession.previewOnly())return;
  pendingProjectPreview.reset();afterGraphPreview=std::move(next);graphPreviewReturnRequested=true;
  stopDirectPreview();processor.releaseTestNote();
  dependencyWindow->auditioning(true,"Returning to verified Song...");
 }
 void graphSessionReturn(){
  if(!graphSessionAuthority()){graphSession.fail("Connection or local Song changed");finishGraphSession();return;}
  if(graphSession.close(nowMs())){stopDirectPreview();processor.releaseTestNote();graphSessionRefreshUI();}
 }
 void graphSessionReleaseKey(){
  if(auto held=graphSession.held();held&&graphSessionRoute()){
   auto b=held==25?sy85::remoteExit(false):held==13?sy85::remoteSong(false):sy85::remotePatchMode(held==11,false);
   sendMidi(juce::MidiMessage(b.data(),int(b.size())));
  }
 }
 void finishGraphSession(){
  const bool verified=graphSession.verified()&&graphSessionAuthority();
  const bool preview=graphSession.previewOnly();
  // A matching mixer was just read and no mode change/write took place.
  const bool declined=preview&&graphSession.dependencyMismatch()&&!graphSession.switched()&&graphSessionAuthority();
  if(graphSessionRoute())stopDirectPreview();else directPreview={};
  processor.releaseTestNote();
  processor.setGraphSessionRouting(false);startTimerHz(10);
  if(!verified&&!declined&&graphSessionRoute()){processor.clearOutgoingMidi();graphSessionReleaseKey();}
  auto message=juce::String(preview?"Preview | ":"Live session | ")+graphSession.reason();
  if(preview&&verified&&graphSession.repeatRejected())message="Selected Performance could not be verified; original Song restored.";
  else if(preview&&verified)message=graphPreviewNoteSent?(graphSession.hardwareReferences()?"Hardware-reference preview complete - Song restored and verified.":"Preview complete - Song restored and verified."):"Song restored; preview note unavailable.";
  append(message);
  if(!verified&&!declined){
   disconnectMulti();multiQuarantine=nowMs()+3000;
   if(graphSessionRecovery!=juce::File{})message+=". Original recovery: "+graphSessionRecovery.getFullPathName();
   if(graphSessionEditedCopy!=juce::File{})message+=". Edited copy: "+graphSessionEditedCopy.getFullPathName();
   message+=". Return the physical SY85 to the original Song manually and confirm/receive the mixer. No automatic recovery write was attempted after failure.";
  }else{
   // Both mode transitions were accepted on this hardware in dev.20.
   // The same original Song and every mixer byte were just verified. Retain
   // the existing live authority and mixer history; never adopt the VC/PF.
   readMixer=processor.readMulti().raw;multiQuarantine=nowMs()+500;
   if(graphSessionEditedCopy!=juce::File{})message+=" | Edited copy saved: "+graphSessionEditedCopy.getFileName();
  }
  if(dependencyWindow){dependencyWindow->showSession(false);dependencyWindow->auditioning(false,message);}
  graphSessionEpoch=0;graphSessionOutput=nullptr;graphSessionState.reset();graphSessionOpened=false;
  graphPreviewReturnRequested=false;
  auto navigate=std::move(afterGraphPreview);afterGraphPreview={};
  if(!verified||graphSession.repeatRejected())pendingProjectPreview.reset();
  else if(pendingProjectPreview){pendingProjectPreview->due=nowMs();pendingProjectPreview->expires=nowMs()+6500;}
  refreshMulti();refreshGraphSnapshot(true);updateGraphRead();
  if(preview){
   contextBrowser.setNotice(message);
   patchStatus.setText("Project editing | Preview only",juce::dontSendNotification);
   if(verified&&navigate)navigate();
  }
  if(!verified&&!declined){
   auto report=juce::String(graphSession.readbackReport());
   if(report.isNotEmpty()){
    report+="\n"+message;
    auto dir=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("SY85Studio").getChildFile("Recovered Patches");
    if(dir.createDirectory().wasOk()){
     auto file=dir.getNonexistentChildFile("Graph session readback mismatch",".txt");
     if(file.replaceWithText(report))message+="\nDiagnostic report: "+file.getFullPathName();
    }
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,"Live edit session stopped",
      message+"\nCopy the diagnostic report and paste it into the test conversation.",
      "Copy diagnostic report","Close",this,juce::ModalCallbackFunction::create([report](int result){
       if(result)juce::SystemClipboard::copyTextToClipboard(report);
      }));
   }else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Live edit session stopped",message);
  }else if(graphSessionEditedCopy!=juce::File{})
   juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,"Returned to Song",
    "Original edit buffer and Song mixer verified. Your edited copy was saved locally (not to a hardware bank):\n"+graphSessionEditedCopy.getFullPathName());
 }
 void tickGraphSession(){
  if(!graphSessionAuthority())graphSession.fail("Connection or local Song changed");
  if(graphSession.active())directPreview.tick(nowMs(),[this](auto n,bool on){emitDirectPreview(n,on);});
  if(processor.managedMidi()){
   juce::MidiBuffer incoming;processor.drainSysEx(incoming);
   for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());
  }
  juce::StringArray copy;juce::Array<juce::MidiMessage> frames;
  {juce::ScopedLock guard(lock);copy.swapWith(pending);frames.swapWith(received);}
  for(auto& line:copy)append(line);
  for(auto& m:frames){
   if(!graphSession.active())break;
   auto b=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));
   using Phase=sy85::studio::GraphEditSession::Phase;
   const auto phase=graphSession.phase();
   // Allow program announcements emitted by mode transitions themselves,
   // never during candidate staging, editing or restoration.
   const bool transitioning=phase==Phase::modePress||phase==Phase::modeRelease||phase==Phase::capture||phase==Phase::captureReply||
      phase==Phase::songPress||phase==Phase::songRelease||phase==Phase::postSetup||phase==Phase::postSetupReply||phase==Phase::postMixer||phase==Phase::postMixerReply;
   if((b.size()==1&&(b[0]==0xfa||b[0]==0xfb))||
      (!m.isSysEx()&&sy85::selectionByte(b)&&!transitioning)||
      (b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[3]==0x29&&!graphSession.echo(b,nowMs()))){
    graphSession.fail("Playback, program selection or external hardware edit interrupted the session");break;
   }
   if(m.isSysEx())graphSession.receive(b,nowMs());
  }
  graphSession.tick(nowMs(),graphSessionAuthority(),
   !processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands(),[this](const auto& data){
    bool sent=false;
    if(processor.withMultiAuthority(graphSessionEpoch,[&]{
     if(graphSessionAuthority())sent=sendMidi(juce::MidiMessage(data.data(),int(data.size())));
    })&&sent){
     append("TX graph live session | "+juce::String::toHexString(data.data(),int(data.size()),1).toUpperCase());return true;
    }
    return false;
   },[this](const auto& b){return graphSessionSave(b,false);},
     [this](const auto& b){return graphSessionSave(b,true);});
  if(!graphSession.active()){finishGraphSession();return;}
  if(graphSession.previewOnly()){
   if(!graphSession.editing())return;
   if(graphPreviewReturnRequested){graphSessionReturn();return;}
   if(pendingProjectPreview){
    // The newest row wins. Never audition a stale intermediate selection.
    const auto ctx=dependencyWindow->browserContext(false);
    auto& p=*pendingProjectPreview;
    if(p.epoch!=graphSessionEpoch||p.state!=graphSessionState||p.root!=ctx.root||p.target!=ctx.target||
       p.selection!=ctx.selection||dependencyWindow->projectPreviewCandidate()!=std::optional<sy85::studio::GraphPreviewCandidate>(p.candidate)){
     leaveGraphPreview();return;
    }
    if(graphSession.performance()!=bool(sy85::pf::capture(p.candidate.buffer))){
     // Changing synthesis mode needs a fresh original-buffer capture.
     stopDirectPreview();processor.releaseTestNote();graphSessionReturn();
     dependencyWindow->auditioning(true,"Changing audition mode - restoring original Song...");
     return;
    }
    const auto keys=processor.keyDisplay();
    if(std::any_of(keys.keys.begin(),keys.keys.end(),[](bool down){return down;})){if(nowMs()>=p.expires)leaveGraphPreview();return;}
    if(processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands())return;
    const auto candidate=p.candidate;pendingProjectPreview.reset();
    graphPreviewNote=candidate.note;graphPreviewVelocity=candidate.velocity;
    if(!graphSession.repeatPreview(candidate,nowMs())){leaveGraphPreview();return;}
    graphSessionOpened=false;
    dependencyWindow->auditioning(true,"PREVIEW | Loading selected sound...",true);
    if(!graphSession.editing())return;
   }
   if(!graphSessionOpened){
    graphSessionOpened=true;
    graphPreviewNoteSent=graphSessionAuthority()&&playAudition(graphSessionChannel,graphPreviewNote,graphPreviewVelocity);
    dependencyWindow->auditioning(true,graphSession.hardwareReferences()?"PREVIEW | Hardware-referenced Voices - click graph to return":"PREVIEW | Click another sound, or the graph to return",true);
    contextBrowser.setNotice("Audition active. Select more sounds, or click the graph to return to Song.");
   }
   return;
  }
  if(graphSession.editing()&&!graphSessionOpened){
   graphSessionOpened=true;
   const auto name=juce::String(sy85::studio::dep::patchName(graphSession.target().stored)).trim();
   dependencyWindow->sessionEditor().open(graphSession.performance(),name,graphSession.desired(),graphSessionLayer,graphSessionRanges);
   dependencyWindow->auditioning(true,"LIVE SESSION | "+name+" | temporary buffer");
   dependencyWindow->showSession(true);
   if(automaticPreview&&graphSessionAuthority()){
    int note=60,vel=90;bool playable=!graphSession.performance();
    if(graphSession.performance()){
     const auto& raw=graphSession.desired();using F=sy85::pf::Field;
     for(int l=0;l<4;++l)if(sy85::pf::value(raw,l,F::enabled)){
      note=std::clamp(note,sy85::pf::value(raw,l,F::noteLow),sy85::pf::value(raw,l,F::noteHigh));
      vel=std::clamp(vel,sy85::pf::value(raw,l,F::velLow),sy85::pf::value(raw,l,F::velHigh));playable=true;break;
     }
    }
    if(playable)playAudition(graphSessionChannel,note,vel);
   }
   append("Graph live session | Selected edit buffer verified");
  }
  graphSessionRefreshUI();
  if(graphSessionOpened&&dependencyWindow){
   auto keys=processor.keyDisplay();dependencyWindow->sessionEditor().updateKeys(keys.keys,keys.events);
  }
 }
 sy85::studio::VoiceAudition workspaceAudition;
 uint64_t workspaceAuditionEpoch=0;
 int workspaceAuditionChannel=1;
 juce::MidiOutput* workspaceAuditionOutput=nullptr;
 juce::File workspaceRecovery;
 bool workspaceAuditionRoute()const{
  return processor.standalone()&&workspaceAuditionEpoch==processor.midiEpoch()&&
   workspaceAuditionOutput==output.get()&&hasInput()&&hasOutput()&&!processor.isNative()&&
   workspaceAuditionChannel==hardwareBrowser.receiveChannel();
 }
 bool workspaceAuditionAuthority(){
  if(!workspaceAuditionRoute()||showMulti||showPerformance||processor.recallBusy()||
     processor.readMulti().active||processor.readPerformance().active)return false;
  auto raw=historySnapshot();
  return sy85::validSessionVoice(raw)&&sy85::editVoice(raw,raw[211])==workspaceAudition.original();
 }
 void finishWorkspaceAudition(){
  using R=sy85::studio::VoiceAudition::Result;
  const bool sameRoute=workspaceAuditionRoute();
  const auto result=workspaceAudition.result();
  const bool verified=(result==R::restored||result==R::restoredNoNote)&&workspaceAuditionAuthority();
  if(sameRoute){
   if(!verified)processor.clearOutgoingMidi();
   stopDirectPreview();processor.releaseTestNote();
   if(workspaceAudition.exitHeld()){
    auto release=sy85::remoteExit(false);sendMidi(juce::MidiMessage(release.data(),int(release.size())));
   }
  }else directPreview={};
  slotUnconfirmed=!verified;dirty=false;
  if(verified)processor.markHardwareReady(true);
  else {processor.disarmAutomation(true);readQuarantineUntil=nowMs()+2500;}
  auto message=verified?juce::String(workspaceAudition.reason()):
     juce::String("Audition stopped | Receive current Voice before editing");
  if(!verified&&workspaceAudition.candidateSent())message="Audition interrupted | Original not verified; see recovery backup in MIDI diagnostics";
  append("Asset audition | "+juce::String(workspaceAudition.reason()));
  if(workspaceRecovery!=juce::File{})append("Audition recovery backup: "+workspaceRecovery.getFullPathName());
  if(dependencyWindow)dependencyWindow->auditioning(false,message);
  if(graphIsVisible()&&dependencyWindow->draftActive())contextBrowser.setNotice(message);
  workspaceAuditionEpoch=0;workspaceAuditionOutput=nullptr;loadParameter();refreshLibrary();
 }
 void cancelWorkspaceAudition(const char* why){
  if(!workspaceAudition.active())return;
  workspaceAudition.cancel(why);finishWorkspaceAudition();
 }
 void startWorkspaceAudition(sy85::studio::Bytes raw){
  if(workspaceAudition.active()||!dependencyWindow)return;
  if(graphSoundDrag){dependencyWindow->soundNotice("Finish the slider edit before auditioning.");return;}
  if(!processor.standalone()){
   dependencyWindow->auditioning(false,"Audition requires standalone SY85 Studio for this development build.");return;
  }
  if(showMulti||showPerformance){
   dependencyWindow->auditioning(false,"Temporary audition is unavailable in Song or Performance mode. The selected Sound remains local; no mode change or MIDI write.");return;
  }
  if(libraryBusy()||slotUnconfirmed||dirty||!processor.hardwareLive()||!hasInput()||!hasOutput()||
     processor.isNative()||!sy85::validPreview({hardwareBrowser.receiveChannel(),60,90})||processor.midiEpoch()!=seenMidiEpoch||processor.hasOutgoingMidi()||
     processor.bridgeConnection().hasPendingUiCommands()){
   dependencyWindow->auditioning(false,"Receive a current Voice and wait for live editing before auditioning.");return;
  }
  // No stale readback or external selection may be pending when ownership begins.
  if(processor.managedMidi()){
   juce::MidiBuffer incoming;processor.drainSysEx(incoming);
   for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());
  }
  bool inboundPending=false;{juce::ScopedLock guard(lock);inboundPending=!received.isEmpty();}
  if(inboundPending){dependencyWindow->auditioning(false,"MIDI activity pending; wait a moment and retry.");return;}
  auto baseline=historySnapshot();
  if(!workspaceAudition.start(baseline,raw,nowMs()))return;
  stopDirectPreview();processor.releaseTestNote();processor.disarmAutomation(true);
  voiceEffects.cancelAutoApply();envelope.cancelDrag();dirty=false;slotUnconfirmed=true;
  workspaceAuditionEpoch=processor.midiEpoch();workspaceAuditionChannel=hardwareBrowser.receiveChannel();
  workspaceAuditionOutput=output.get();workspaceRecovery=juce::File{};
  dependencyWindow->auditioning(true,"AUDITION | Temporary Voice preview. Do not change the synth or MIDI settings.");
  append("Asset audition | Reading original Voice before any temporary write");loadParameter();
 }
 void tickWorkspaceAudition(){
  if(!workspaceAuditionAuthority()){cancelWorkspaceAudition("Connection, mode or local Voice changed; no further writes");return;}
  directPreview.tick(nowMs(),[this](auto n,bool on){emitDirectPreview(n,on);});
  if(processor.managedMidi()){
   juce::MidiBuffer incoming;processor.drainSysEx(incoming);
   for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());
  }
  juce::StringArray copy;juce::Array<juce::MidiMessage> frames;
  {juce::ScopedLock guard(lock);copy.swapWith(pending);frames.swapWith(received);}
  for(auto& line:copy)append(line);
  for(auto& m:frames){
   if(!workspaceAudition.active())break;
   const auto b=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));
   // Program/bank changes or a hardware parameter edit revoke authority.
   if(!m.isSysEx()||(b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[3]==0x29&&b[4]!=6)){
    workspaceAudition.cancel("Hardware changed during audition; no further writes");break;
   }
   workspaceAudition.receive(b,nowMs());
  }
  workspaceAudition.tick(nowMs(),!processor.hasOutgoingMidi(),[this](const auto& data){
   bool sent=false;
   return processor.withPatchAuthority(workspaceAuditionEpoch,false,[&]{
     if(workspaceAuditionAuthority())sent=sendMidi(juce::MidiMessage(data.data(),int(data.size())));
    })&&sent;
  },[this](const auto& original){
   auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
       .getChildFile("SY85Studio").getChildFile("Recovered Patches");
   if(!folder.createDirectory().wasOk())return false;
   auto file=folder.getNonexistentChildFile("Before asset audition",".syx");
   if(!file.replaceWithData(original.data(),original.size()))return false;
   workspaceRecovery=file;append("Original Voice backup: "+file.getFullPathName());return true;
  },[this]{return workspaceAuditionAuthority()&&playAudition(workspaceAuditionChannel,60,90);});
  if(!workspaceAudition.active())finishWorkspaceAudition();
 }
 bool graphSoundReady(bool settled=true){
  if(settled){juce::ScopedLock guard(lock);if(!received.isEmpty())return false;}
  return showGraphWorkspace&&!showLibrary&&!showSamples&&dependencyWindow&&dependencyWindow->followingHardware()&&voiceControlsReady()&&!libraryBusy()&&
   !dirty&&!processor.isNative()&&processor.hardwareLive()&&hasInput()&&hasOutput()&&
   seenMidiEpoch==processor.midiEpoch()&&(!settled||(!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands()))&&
   (!bridgeMode()||processor.isAutomationArmed());
 }
 std::optional<sy85::studio::SoundEditTicket> graphSoundBinding(const sy85::studio::Bytes& expected,bool settled=true){
  if(!graphSoundReady(settled)||!sy85::validSessionVoice(expected)||expected[2]>=16)return {};
  const auto epoch=processor.midiEpoch();
  std::optional<sy85::studio::SoundEditTicket> result;
  processor.withPatchAuthority(epoch,false,[&]{
   if(!graphSoundReady(settled))return;
   juce::MemoryBlock raw;uint64_t generation=0;processor.readVoice(raw,&generation);
   if(raw.getSize()==expected.size()&&std::equal(expected.begin(),expected.end(),static_cast<const uint8_t*>(raw.getData())))
    result=sy85::studio::SoundEditTicket{epoch,generation};
  });
  return result;
 }
 void collectGraphSoundInput(){
  // An already received selection/readback must be processed by the usual
  // timer before the graph can edit. Do not issue any requests here.
  if(processor.managedMidi()){
   juce::MidiBuffer incoming;processor.drainSysEx(incoming);
   for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());
  }else if(bridgeMode()){
   juce::Array<juce::MidiMessage> incoming;processor.drainBridgeUi(incoming);
   for(const auto& message:incoming)handleIncomingMidiMessage(nullptr,message);
  }
 }
 bool graphSoundEdit(sy85::studio::SoundEditTicket ticket,const sy85::studio::Bytes& expected,int index,int value){
  if(graphSoundDrag)return false;
  auto candidate=sy85::studio::soundParameterEdit(expected,index,value);
  if(!candidate||*candidate==expected)return false;
  collectGraphSoundInput();
  bool applied=false,deliveryRejected=false;
  processor.withPatchAuthority(ticket.epoch,false,[&]{
   auto current=graphSoundBinding(expected);
   if(!sy85::studio::soundEditTicketMatches(current,ticket))return;
   // Exactly the same host parameter, gesture, history and MIDI route as
   // the native editor. No program selection, mode switch or bulk patch.
   selected=index;parameter.setSelectedId(index+1,juce::dontSendNotification);
   const auto& field=sy85::parameters[index];
   {juce::ScopedValueSetter<bool> guard(syncingUi,true);
    cutoff.setRange(field.minimum,field.maximum,1);cutoff.setValue(value,juce::dontSendNotification);}
   commit();
   applied=historySnapshot()==*candidate;
   if(!applied){dirty=false;processor.disarmAutomation(true);slotUnconfirmed=true;return;}
   if(!bridgeMode()){
    dirty=true;
    if(!flushDirectEdit()){deliveryRejected=true;processor.disarmAutomation(true);slotUnconfirmed=true;}
   }
  });
  graphSoundFastRefreshUntil=nowMs()+1200;refreshGraphSnapshot(true);
  if(dependencyWindow){
   if(deliveryRejected)dependencyWindow->soundNotice("Local value changed; MIDI delivery rejected. Receive Voice before further edits.");
   else if(applied)dependencyWindow->soundNotice(bridgeMode()?"Parameter changed via existing automation route.":"Parameter change accepted by MIDI route.");
   else dependencyWindow->soundNotice("Current Voice changed or is not verified. No further edit sent.");
  }
  return applied;
 }
 // Begin/end a single host automation gesture; the whole sweep is one history
 // entry. During the gesture the graph's source stays pinned and only the
 // exact expected Voice bytes advance, not the whole dependency graph.
 bool beginGraphSoundDrag(sy85::studio::SoundEditTicket ticket,const sy85::studio::Bytes& expected,int index){
  if(graphSoundDrag||!sy85::studio::soundParameterAllowed(index))return false;
  collectGraphSoundInput();
  bool started=false;
  processor.withPatchAuthority(ticket.epoch,false,[&]{
   if(!sy85::studio::soundEditTicketMatches(graphSoundBinding(expected),ticket))return;
   graphSoundDrag.emplace(ticket,expected,index);
   processor.beginGesture(index);started=true;
  });
  if(!started&&dependencyWindow)dependencyWindow->soundNotice("Current Voice not verified. Try again after readback.");
  return started;
 }
 void finishGraphSoundDrag(const char* notice=nullptr,bool refresh=true){
  if(!graphSoundDrag)return;
  auto drag=std::move(*graphSoundDrag);graphSoundDrag.reset();
  processor.endGesture(drag.index);
  // History is only for an exact current Voice, never a replaced patch.
  processor.withPatchAuthority(drag.ticket.epoch,false,[&]{
   juce::MemoryBlock raw;uint64_t generation=0;processor.readVoice(raw,&generation);
   if(generation==drag.ticket.generation&&raw.getSize()==drag.expected.size()&&
      std::equal(drag.expected.begin(),drag.expected.end(),static_cast<const uint8_t*>(raw.getData())))
    recordHistory(drag.initial,drag.expected,true);
  });
  if(refresh){graphSoundFastRefreshUntil=nowMs()+1200;refreshGraphSnapshot(true);}
  if(notice&&dependencyWindow)dependencyWindow->soundNotice(notice);
 }
 void serviceGraphSoundDrag(){
  if(!graphSoundDrag)return;
  if(!dependencyWindow||!dependencyWindow->liveSoundGestureContext()){
   finishGraphSoundDrag();return;
  }
  collectGraphSoundInput();
  auto& drag=*graphSoundDrag;const auto now=nowMs();
  if(!sy85::studio::soundEditTicketMatches(graphSoundBinding(drag.expected,false),drag.ticket)){
   finishGraphSoundDrag("Voice or connection changed; remaining slider edits cancelled.");return;
  }
  if(drag.expired(now)){finishGraphSoundDrag("MIDI busy; final slider value was not sent.");return;}
  if(drag.done()){finishGraphSoundDrag();return;}
  // A transport queue or pending readback may be transient. Retain only the
  // newest requested value, and never send it before the queue is settled.
  if(!drag.ready(now)||!graphSoundReady())return;
  const auto candidate=sy85::studio::soundParameterEdit(drag.expected,drag.index,*drag.pending);
  if(!candidate){finishGraphSoundDrag("Unsupported slider value; edit cancelled.");return;}
  if(*candidate==drag.expected){drag.accepted(*candidate,now);if(drag.done())finishGraphSoundDrag();return;}
  bool applied=false,deliveryRejected=false;
  processor.withPatchAuthority(drag.ticket.epoch,false,[&]{
   if(!sy85::studio::soundEditTicketMatches(graphSoundBinding(drag.expected),drag.ticket))return;
   selected=drag.index;parameter.setSelectedId(selected+1,juce::dontSendNotification);
   const auto& field=sy85::parameters[selected];
   {juce::ScopedValueSetter<bool> guard(syncingUi,true);
    cutoff.setRange(field.minimum,field.maximum,1);cutoff.setValue(*drag.pending,juce::dontSendNotification);}
   commit(true,false);
   applied=historySnapshot()==*candidate;
   if(!applied){dirty=false;processor.disarmAutomation(true);slotUnconfirmed=true;return;}
   if(!bridgeMode()){
    dirty=true;
    if(!flushDirectEdit()){deliveryRejected=true;processor.disarmAutomation(true);slotUnconfirmed=true;}
   }
  });
  if(!applied){finishGraphSoundDrag("Voice changed or MIDI not ready; remaining edits cancelled.");return;}
  drag.accepted(*candidate,now);
  if(deliveryRejected){finishGraphSoundDrag("MIDI delivery rejected; receive Voice before further edits.");return;}
  if(drag.done())finishGraphSoundDrag();
 }
 void updateGraphSoundDrag(int index,int value,bool final){
  if(!graphSoundDrag)return;
  if(!graphSoundDrag->request(index,value,final,nowMs())){finishGraphSoundDrag("Invalid slider gesture; edit cancelled.");return;}
  serviceGraphSoundDrag();
 }
 bool graphSoundHistory(sy85::studio::SoundEditTicket ticket,const sy85::studio::Bytes& expected,bool redo){
  if(graphSoundDrag)return false;
  collectGraphSoundInput();
  bool applied=false;
  processor.withPatchAuthority(ticket.epoch,false,[&]{
   auto current=graphSoundBinding(expected);
   if(sy85::studio::soundEditTicketMatches(current,ticket))applied=applyHistory(redo,true);
  });
  graphSoundFastRefreshUntil=nowMs()+1200;refreshGraphSnapshot(true);return applied;
 }
 // Identity survives a pending parameter transmission or the known local
 // edit-buffer/EXIT transfer. Writability still requires full MIDI readiness.
 bool graphPerformanceIdentityReady(){
  if(!showGraphWorkspace||showLibrary||showSamples||!dependencyWindow||!dependencyWindow->followingHardware()||!showPerformance||showMulti||slotUnconfirmed||
     workspaceAudition.active()||monitor.active()||fxMaskUncertain||processor.isNative()||!hasInput()||!hasOutput()||
     seenMidiEpoch!=processor.midiEpoch())return false;
  const auto p=processor.readPerformance();
  return p.active&&p.confirmed&&p.live&&sy85::pf::layout(p.raw);
 }
 bool graphPerformanceReady(bool settled=true){
  if(!graphPerformanceIdentityReady()||libraryBusy())return false;
  if(settled){
   {juce::ScopedLock guard(lock);if(!received.isEmpty())return false;}
   if(processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands()||!processor.settledPerformance())return false;
  }
  return true;
 }
 std::optional<sy85::studio::PerformanceEditTicket> graphPerformanceBinding(const sy85::studio::Bytes& expected,bool settled=true){
  if(settled?!graphPerformanceReady():!graphPerformanceIdentityReady())return {};
  const auto epoch=processor.midiEpoch();
  std::optional<sy85::studio::PerformanceEditTicket> ticket;
  processor.withPatchAuthority(epoch,true,[&]{
   if(settled?!graphPerformanceReady():!graphPerformanceIdentityReady())return;
   const auto p=processor.readPerformance();
   if(p.raw==expected)ticket=sy85::studio::PerformanceEditTicket{epoch,p.recallGeneration,graphPerformanceGeneration};
  });
  return ticket;
 }
 bool graphPerformanceHistoryAvailable(bool redo){
  return graphPerformanceIdentityReady()&&!pendingGraphPerformanceHistory&&!graphPerformanceDrag&&!graphSoundDrag&&history.can(historySnapshot(),seenMidiEpoch,redo);
 }
 bool graphPerformanceEdit(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& expected,sy85::studio::PerformanceParameter key,int value){
  if(graphPerformanceDrag||graphSoundDrag||pendingGraphPerformanceHistory)return false;
  auto candidate=sy85::studio::performanceMixEdit(expected,key,value);
  if(!candidate)return false;if(*candidate==expected)return true;
  collectGraphSoundInput();bool applied=false;
  processor.withPatchAuthority(ticket.epoch,true,[&]{
   if(!sy85::studio::performanceTicketMatches(graphPerformanceBinding(expected),ticket))return;
   // Use exactly the existing native edit action. Layer enable/disable
   // intentionally uses the verified edit-buffer transfer, just as before.
   if(performancePanel.onEdit)applied=performancePanel.onEdit(expected,*candidate);
  });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);
  if(applied&&dependencyWindow)dependencyWindow->soundNotice(sy85::studio::performanceSwitch(key)?
   "Layer switch requested in Performance edit buffer.":"Performance mix change accepted.");
  return applied;
 }
 bool graphPerformanceKeyRange(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& expected,int layer,int low,int high){
  if(graphPerformanceDrag||graphSoundDrag||pendingGraphPerformanceHistory)return false;
  auto next=sy85::studio::performanceKeyRangeEdit(expected,layer,low,high);
  if(!next)return false;if(*next==expected)return true;
  collectGraphSoundInput();bool applied=false;
  processor.withPatchAuthority(ticket.epoch,true,[&]{
   if(!sy85::studio::performanceTicketMatches(graphPerformanceBinding(expected),ticket))return;
   if(performancePanel.onEdit)applied=performancePanel.onEdit(expected,*next);
  });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);return applied;
 }
 bool beginGraphPerformanceDrag(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& expected,sy85::studio::PerformanceParameter key){
  if(graphPerformanceDrag||graphSoundDrag||pendingGraphPerformanceHistory||sy85::studio::performanceSwitch(key)||!sy85::studio::performanceMixSpec(key))return false;
  collectGraphSoundInput();bool started=false;
  processor.withPatchAuthority(ticket.epoch,true,[&]{
   if(!sy85::studio::performanceTicketMatches(graphPerformanceBinding(expected),ticket))return;
   if(key.layer>=0&&!sy85::pf::layerUiEditable(expected,key.layer,false))return;
   graphPerformanceDrag.emplace(ticket,expected,key);started=true;
  });
  if(!started&&dependencyWindow)dependencyWindow->soundNotice("Performance not verified. Wait for MIDI or receive current Performance.");
  return started;
 }
 void finishGraphPerformanceDrag(const char* notice=nullptr,bool refresh=true){
  if(!graphPerformanceDrag)return;
  auto drag=std::move(*graphPerformanceDrag);graphPerformanceDrag.reset();
  processor.withPatchAuthority(drag.ticket.epoch,true,[&]{
   auto p=processor.readPerformance();
   if(p.recallGeneration==drag.ticket.recall&&graphPerformanceGeneration==drag.ticket.selection&&p.raw==drag.expected)
    recordHistory(drag.initial,drag.expected,true);
  });
  if(refresh){graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);}
  if(notice&&dependencyWindow)dependencyWindow->soundNotice(notice);
 }
 bool graphPerformanceInputClear(){juce::ScopedLock guard(lock);return received.isEmpty();}
 void serviceGraphPerformanceDrag(){
  using namespace sy85::studio;
  if(!graphPerformanceDrag)return;
  auto& drag=*graphPerformanceDrag;
  if(!dependencyWindow||!dependencyWindow->livePerformanceGestureContext(drag.key)){
   finishGraphPerformanceDrag();return;
  }
  collectGraphSoundInput();
  if(!graphPerformanceReady(false)||!performanceTicketMatches(graphPerformanceBinding(drag.expected,false),drag.ticket)){
   finishGraphPerformanceDrag("Performance or connection changed; remaining edits cancelled.");return;
  }
  if(drag.expired(nowMs())){finishGraphPerformanceDrag("MIDI busy; final value not staged.");return;}
  if(drag.done()){finishGraphPerformanceDrag();return;}
  if(!drag.pending)return;
  {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
  auto candidate=performanceMixEdit(drag.expected,drag.key,*drag.pending);
  if(!candidate){finishGraphPerformanceDrag("Unsupported mix value.");return;}
  if(*candidate==drag.expected){drag.accepted(*candidate);if(drag.done())finishGraphPerformanceDrag();return;}
  bool applied=false;
  processor.withPatchAuthority(drag.ticket.epoch,true,[&]{
   if(!graphPerformanceReady(false)||!performanceTicketMatches(graphPerformanceBinding(drag.expected,false),drag.ticket))return;
   {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
   // Processor edits feed the same bounded Performance LiveStream as the
   // native faders. The timer handles transport; no duplicate MIDI sender.
   applied=processor.editPerformance(drag.expected,*candidate);
  });
  if(!applied){finishGraphPerformanceDrag("Performance changed; remaining edits cancelled.");return;}
  drag.accepted(std::move(*candidate));
  if(drag.done())finishGraphPerformanceDrag();
 }
 void updateGraphPerformanceDrag(sy85::studio::PerformanceParameter key,int value,bool final){
  if(!graphPerformanceDrag)return;
  if(!graphPerformanceDrag->request(key,value,final,nowMs())){finishGraphPerformanceDrag("Invalid mix gesture; edit cancelled.");return;}
  serviceGraphPerformanceDrag();
 }
 bool graphPerformanceHistory(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& expected,bool redo){
  using namespace sy85::studio;
  if(graphPerformanceDrag||graphSoundDrag||!graphPerformanceHistoryAvailable(redo))return false;
  collectGraphSoundInput();
  if(!performanceTicketMatches(graphPerformanceBinding(expected,false),ticket))return false;
  pendingGraphPerformanceHistory=PerformanceHistoryRequest{ticket,expected,redo,nowMs()+3500};
  serviceGraphPerformanceHistory();
  if(pendingGraphPerformanceHistory){
   graphSoundFastRefreshUntil=nowMs()+3500;refreshGraphSnapshot(true);
   if(dependencyWindow)dependencyWindow->soundNotice(redo?"Redo queued; waiting for MIDI.":"Undo queued; waiting for MIDI.");
  }
  return true;
 }
 void serviceGraphPerformanceHistory(){
  using namespace sy85::studio;
  if(!pendingGraphPerformanceHistory)return;
  const auto action=*pendingGraphPerformanceHistory;
  const auto current=graphPerformanceBinding(action.expected,false);
  const bool context=dependencyWindow&&dependencyWindow->livePerformanceHistoryContext(action.ticket,action.expected);
  const bool available=history.can(action.expected,action.ticket.epoch,action.redo)&&!graphPerformanceDrag&&!graphSoundDrag;
  const auto state=action.state(current,context,available,graphPerformanceReady(),nowMs());
  if(state==PerformanceHistoryRequest::State::wait)return;
  pendingGraphPerformanceHistory.reset();
  bool applied=false;
  if(state==PerformanceHistoryRequest::State::ready)
   processor.withPatchAuthority(action.ticket.epoch,true,[&]{
    if(performanceTicketMatches(graphPerformanceBinding(action.expected),action.ticket))applied=applyHistory(action.redo,true);
   });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);
  if(dependencyWindow)dependencyWindow->soundNotice(applied?(action.redo?"Redo staged for live MIDI.":"Undo staged for live MIDI."):
   "History cancelled: Performance changed or MIDI did not settle.");
  if(!applied)append("Graph Performance history cancelled | Context changed or MIDI not ready");
 }
 bool graphTrackIdentityReady(){
  if(!showGraphWorkspace||showLibrary||showSamples||!dependencyWindow||!dependencyWindow->followingHardware()||!showMulti||slotUnconfirmed||monitor.active()||
     workspaceAudition.active()||processor.isNative()||processor.multiRecallOwned()||seenMidiEpoch!=processor.midiEpoch()||
     !multiLive.active()||!multiAuthority())return false;
  auto m=processor.readMulti();
  return m.active&&sy85::multi::valid(m.raw)&&m.raw[31]==multiSong;
 }
 bool graphTrackReady(bool settled=true){
  if(!graphTrackIdentityReady()||libraryBusy()||nowMs()<multiQuarantine)return false;
  if(settled){
   {juce::ScopedLock guard(lock);if(!received.isEmpty())return false;}
   if(processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands()||!multiLive.settled(processor.readMulti().raw))return false;
  }
  return true;
 }
 std::optional<sy85::studio::TrackEditTicket> graphTrackBinding(const sy85::studio::Bytes& expected,bool settled=true){
  if(settled?!graphTrackReady():!graphTrackIdentityReady())return {};
  std::optional<sy85::studio::TrackEditTicket> ticket;
  const auto epoch=processor.midiEpoch();
  processor.withMultiAuthority(epoch,[&]{
   if(settled?!graphTrackReady():!graphTrackIdentityReady())return;
   if(processor.readMulti().raw==expected)ticket=sy85::studio::TrackEditTicket{epoch,seenMultiRecallRevision,graphTrackGeneration};
  });return ticket;
 }
 bool graphTrackHistoryAvailable(bool redo){
  return graphTrackIdentityReady()&&!graphTrackDrag&&!pendingGraphTrackHistory&&history.can(historySnapshot(),seenMidiEpoch,redo);
 }
 bool graphTrackEdit(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& expected,sy85::studio::TrackParameter key,int value){
  if(graphTrackDrag||pendingGraphTrackHistory)return false;
  auto next=sy85::studio::trackMixEdit(expected,key,value);
  if(!next)return false;if(*next==expected)return true;
  collectGraphSoundInput();bool accepted=false;
  processor.withMultiAuthority(ticket.epoch,[&]{
   if(!sy85::studio::performanceTicketMatches(graphTrackBinding(expected),ticket))return;
   if(multiPanel.onEdit)accepted=multiPanel.onEdit(expected,*next);
  });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);return accepted;
 }
 bool beginGraphTrackDrag(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& expected,sy85::studio::TrackParameter key){
  if(graphTrackDrag||pendingGraphTrackHistory||!sy85::studio::trackMixEditable(expected,key))return false;
  collectGraphSoundInput();bool started=false;
  processor.withMultiAuthority(ticket.epoch,[&]{
   if(!sy85::studio::performanceTicketMatches(graphTrackBinding(expected),ticket))return;
   graphTrackDrag.emplace(ticket,expected,key);started=true;
  });return started;
 }
 void finishGraphTrackDrag(const char* notice=nullptr){
  if(!graphTrackDrag)return;
  auto drag=std::move(*graphTrackDrag);graphTrackDrag.reset();
  processor.withMultiAuthority(drag.ticket.epoch,[&]{
   if(graphTrackGeneration==drag.ticket.selection&&seenMultiRecallRevision==drag.ticket.recall&&processor.readMulti().raw==drag.expected)
    recordHistory(drag.initial,drag.expected,true);
  });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);
  if(notice&&dependencyWindow)dependencyWindow->soundNotice(notice);
 }
 void serviceGraphTrackDrag(){
  using namespace sy85::studio;
  if(!graphTrackDrag)return;auto& drag=*graphTrackDrag;
  if(!dependencyWindow||!dependencyWindow->liveTrackGestureContext(drag.key)){finishGraphTrackDrag();return;}
  collectGraphSoundInput();
  if(!graphTrackReady(false)||!performanceTicketMatches(graphTrackBinding(drag.expected,false),drag.ticket)){
   finishGraphTrackDrag("Song or connection changed; remaining edits cancelled.");return;
  }
  if(drag.expired(nowMs())){finishGraphTrackDrag("MIDI busy; final value not staged.");return;}
  if(drag.done()){finishGraphTrackDrag();return;}
  if(!drag.pending)return;
  {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
  auto next=trackMixEdit(drag.expected,drag.key,*drag.pending);
  if(!next){finishGraphTrackDrag("Unsupported mix value.");return;}
  if(*next==drag.expected){drag.accepted(*next);if(drag.done())finishGraphTrackDrag();return;}
  bool accepted=false;
  processor.withMultiAuthority(drag.ticket.epoch,[&]{
   if(!graphTrackReady(false)||!performanceTicketMatches(graphTrackBinding(drag.expected,false),drag.ticket))return;
   {juce::ScopedLock guard(lock);if(!received.isEmpty())return;}
   accepted=processor.editMulti(drag.expected,*next);
  });
  if(!accepted){finishGraphTrackDrag("Song changed; remaining edits cancelled.");return;}
  drag.accepted(std::move(*next));if(drag.done())finishGraphTrackDrag();
 }
 void updateGraphTrackDrag(sy85::studio::TrackParameter key,int value,bool final){
  if(!graphTrackDrag)return;
  if(!graphTrackDrag->request(key,value,final,nowMs())){finishGraphTrackDrag("Invalid mix gesture; edit cancelled.");return;}
  serviceGraphTrackDrag();
 }
 bool graphTrackHistory(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& expected,bool redo){
  using namespace sy85::studio;
  if(!graphTrackHistoryAvailable(redo))return false;
  collectGraphSoundInput();
  if(!performanceTicketMatches(graphTrackBinding(expected,false),ticket))return false;
  pendingGraphTrackHistory=TrackHistoryRequest{ticket,expected,redo,nowMs()+3500};
  serviceGraphTrackHistory();
  if(pendingGraphTrackHistory){graphSoundFastRefreshUntil=nowMs()+3500;refreshGraphSnapshot(true);}
  return true;
 }
 void serviceGraphTrackHistory(){
  using namespace sy85::studio;
  if(!pendingGraphTrackHistory)return;
  const auto a=*pendingGraphTrackHistory;
  const auto state=a.state(graphTrackBinding(a.expected,false),
   dependencyWindow&&dependencyWindow->liveTrackHistoryContext(a.ticket,a.expected),
   !graphTrackDrag&&history.can(a.expected,a.ticket.epoch,a.redo),graphTrackReady(),nowMs());
  if(state==TrackHistoryRequest::State::wait)return;
  pendingGraphTrackHistory.reset();bool accepted=false;
  if(state==TrackHistoryRequest::State::ready)
   processor.withMultiAuthority(a.ticket.epoch,[&]{
    if(performanceTicketMatches(graphTrackBinding(a.expected),a.ticket))accepted=applyHistory(a.redo);
   });
  graphSoundFastRefreshUntil=nowMs()+1500;refreshGraphSnapshot(true);
  if(dependencyWindow)dependencyWindow->soundNotice(accepted?(a.redo?"Redo staged for live MIDI.":"Undo staged for live MIDI."):
    "History cancelled: Song changed or MIDI did not settle.");
 }
 void refreshGraphSnapshot(bool force=false){
  if(!dependencyWindow||dependencyWindow->hasDraft()||workspaceAudition.active()||graphSoundDrag||graphPerformanceDrag||graphTrackDrag)return;
  if(!force&&(!showGraphWorkspace||showLibrary||showSamples||dependencyWindow->soundInteracting()||nowMs()<nextGraphRefresh))return;
  const auto now=nowMs();nextGraphRefresh=now+(now<graphSoundFastRefreshUntil?100:1000);
  // Only local host-state capture and graph import. No requests or mode changes.
  juce::MemoryBlock state;processor.getStateInformation(state);
  if(!force&&graphSnapshotValid&&state==graphSnapshotBytes){dependencyWindow->refreshSoundReadiness();return;}
  auto project=sy85::studio::preserveLegacyProject({static_cast<const uint8_t*>(state.getData()),state.getSize()});
  if(!project){append("Graph snapshot unavailable | Local state could not be decoded");return;}
  if(dependencyWindow->setSnapshot(std::move(*project))){
   graphSnapshotBytes=std::move(state);graphSnapshotValid=true;
  }else if(force)graphSnapshotValid=false;
 }
 void openDependencyTree(){
  if(workspaceAudition.active())return;
  showLibrary=showSamples=false;
  libraryButton.setToggleState(false,juce::dontSendNotification);
  sampleTools.setToggleState(false,juce::dontSendNotification);
  showGraphWorkspace=true;
  if(dependencyWindow){
   dependencyWindow->setLibrary(processor.library());
   dependencyWindow->handleGraphAction(100,patchActions);
   nextGraphRefresh=0;refreshGraphSnapshot(false);
  }
  resizeForPanels();
 }
 void openCurrentGraphEditor(){
  if(workspaceAudition.active()||!dependencyWindow||dependencyWindow->hasDraft())return;
  juce::MemoryBlock state;processor.getStateInformation(state);
  if(!graphSnapshotValid||state!=graphSnapshotBytes){
   refreshGraphSnapshot(true);
   append("Graph root changed | Select the editor again after refresh");return;
  }
  showGraphWorkspace=false;showLibrary=showSamples=false;
  libraryButton.setToggleState(false,juce::dontSendNotification);
  sampleTools.setToggleState(false,juce::dontSendNotification);
  resizeForPanels();
 }
 void selectHardwareEditor(int choice){
  if(choice<1||choice>4||workspaceAudition.active())return;
  if(choice!=1&&!prepareModeSwitch())return;
  showGraphWorkspace=false;showSamples=showLibrary=false;
  sampleTools.setToggleState(false,juce::dontSendNotification);libraryButton.setToggleState(false,juce::dontSendNotification);
  // Explicit advanced tools only. Normal graph navigation never switches hardware mode.
  if(choice==2&&voiceEditorButton.onClick)voiceEditorButton.onClick();
  if(choice==3&&performanceButton.onClick)performanceButton.onClick();
  if(choice==4&&multiButton.onClick)multiButton.onClick();
  resizeForPanels();
 }
 void showHardwareEditors(){showPatchActions();}

 int infoStep=-1;
 uint64_t infoEpoch=0,infoDeadline=0;
 juce::String infoText,infoWire,infoHeader;
 void displayInfo(juce::String state){
  if(deviceWindow)deviceWindow->update(infoHeader+state+"\n\n"+infoText,infoWire,infoStep>=0);
 }
 void nextInfo(){
  static const char* sections[]={"SYSTEM","SEQUENCER","MIDI IDENTITY"};
  if(++infoStep==3){
   infoStep=-1;displayInfo("Refresh complete. See individual response status below.");return;
  }
  infoText<<sections[infoStep]<<"\n";
  auto b=infoStep==0?sy85::info::systemRequest():infoStep==1?sy85::songsetup::request():sy85::info::inquiry();
  if(!sendMidi(juce::MidiMessage(b.data(),int(b.size())))){
   infoStep=-1;displayInfo("Request failed. Check the MIDI connection and bridge version.");return;
  }
  infoWire<<"TX  "<<juce::String(sy85::info::hex(b))<<"\n\n";
  infoDeadline=nowMs()+1800;
  // SS has no transaction token. Keep later Song navigation outside this reply window.
  if(infoStep==1)multiQuarantine=std::max(multiQuarantine,infoDeadline+300);
  displayInfo("Reading "+juce::String(sections[infoStep])+" ...");
 }
 void refreshInfo(){
  if(infoStep>=0)return;
  infoHeader=juce::String("SY85 Studio ")+studioDisplayVersion+" (binary "+JucePlugin_VersionString+")    |    Device Information\n"
   +bridgeStatus.getText()+"    |    SysEx device 1    |    Ch "+juce::String(hardwareBrowser.receiveChannel())+"\n"
   +"Firmware: no documented SY85 version request. Identity probe is optional in MIDI.\n";
  infoText.clear();infoWire.clear();
  if(!hasInput()||!hasOutput()||processor.isNative()){displayInfo("Offline. Connect MIDI input and output in hardware mode.");return;}
  if(libraryBusy()||nowMs()<multiQuarantine||processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands()
     ||seenMidiEpoch!=processor.midiEpoch()){displayInfo("MIDI busy. Refresh when the current operation finishes.");return;}
  infoEpoch=processor.midiEpoch();nextInfo();
 }
 void openInfo(){
  if(!deviceWindow){
   deviceWindow=std::make_unique<DeviceWindow>([this]{refreshInfo();});
   deviceWindow->setLookAndFeel(&getLookAndFeel());
   deviceWindow->addToDesktop();
  }
  deviceWindow->centreAroundComponent(this,680,560);deviceWindow->setVisible(true);deviceWindow->toFront(true);
  refreshInfo();
 }
 void tickInfo(){
  if(infoStep<0)return;
  if(infoEpoch!=processor.midiEpoch()||!hasInput()||!hasOutput()||processor.isNative()){
   infoStep=-1;displayInfo("Connection changed. Refresh for a new snapshot.");return;
  }
  if(nowMs()>infoDeadline){
   infoText<<(infoStep==2?"No identity reply. Firmware unknown.":"No valid reply before timeout.")<<"\n\n";
   nextInfo();
  }
 }
 bool consumeInfo(const juce::MidiMessage& m){
  if(infoStep<0||!m.isSysEx()||infoEpoch!=processor.midiEpoch()||nowMs()>infoDeadline)return false;
  sy85::info::View b(m.getRawData(),size_t(m.getRawDataSize()));
  bool match=infoStep==2?(b.size()>=5&&b[1]==126&&b[3]==6&&b[4]==2):
   (b.size()>=16&&b[1]==67&&b[3]==122&&b[14]=='S'&&b[15]==(infoStep?'S':'Y'));
  if(!match)return false;
  bool ok=infoStep==2?sy85::info::identity(b):sy85::info::setup(b,infoStep?'S':'Y');
  if(infoWire.length()<16000&&b.size()<=1024)infoWire<<(ok?"RX  ":"Rejected RX  ")<<juce::String(sy85::info::hex(b))<<"\n\n";
  if(ok){infoText<<"Validated "<<int(b.size())<<" bytes\n"<<juce::String(sy85::info::describe(b))<<"\n";nextInfo();}
  return true;
 }


 bool prepareModeSwitch(){
  stopDirectPreview();
  if(listening())stopMonitor();
  return !libraryBusy()&&!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands();
 }
 void switchMode(bool perf,bool explicitRequest=false){
  stopDirectPreview();processor.releaseTestNote();
  flushDirectEdit();slotUnconfirmed=false;setPerformanceView(perf);
  hardwareBrowser.clearSelection();
  juce::MemoryBlock current;processor.readVoice(current);const auto performance=processor.readPerformance().raw;
  const bool empty=perf?performance.empty():current.getSize()==0;
  const bool clean=perf?performance==cleanPerformance:current==cleanVoice;
  const bool ready=!processor.isNative()&&hasInput()&&hasOutput()&&seenMidiEpoch==processor.midiEpoch();
  // The tab click is an explicit request to activate this project sound.
  // On host recall, slot metadata is not proof. Select its slot (or A1 as
  // a mode carrier for older projects), verify a fresh edit-buffer reply,
  // then send the saved edit buffer only. Never write a stored bank.
  if(explicitRequest&&ready&&!processor.standalone()&&!empty&&(!clean||!slots.last[perf])){
   sy85::pf::Bytes saved;
   if(perf){if(!sy85::pf::layout(performance)){hardwareBrowser.setMessage("Saved Performance layout unsupported | Retained offline");return;}saved=performance;}
   else {auto* b=static_cast<const uint8_t*>(current.getData());saved.assign(b,b+current.getSize());if(!sy85::validSessionVoice(saved)){hardwareBrowser.setMessage("Saved Voice invalid | Retained offline");return;}}
   auto ref=processor.recalledSlots()[perf].value_or(sy85::ProgramSelect{perf,0,0,uint8_t(processor.programChannel())});
   ref.channel=uint8_t(processor.programChannel());
   pullVoice();
   if(selectHardwareProgram(ref)){
    modeRestore=std::move(saved);modeRestoreEpoch=slots.epoch;hardwareBrowser.followSelection(ref);hardwareBrowser.setMessage("Selecting mode | Restoring saved project edit buffer");
   }
   return;
  }
  // Standalone can restore a full local edit buffer at startup without its slot.
  // Preserve those bytes before selecting A1 or returning to a confirmed slot.
  bool recovered=false;
  if(ready&&processor.standalone()&&!empty&&(!slots.last[perf]||!clean)){
   auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
      .getChildFile("SY85Studio").getChildFile("Recovered Patches");
   auto file=folder.getNonexistentChildFile(perf?"Performance":"Voice",".syx");
   if(!folder.createDirectory().wasOk()||!file.replaceWithData(perf?performance.data():current.getData(),
                                                        perf?performance.size():current.getSize())){
    append("Patch backup failed | Local edits retained");return;
   }
   recovered=true;append("Preserved local patch | "+file.getFullPathName());
  }
  const auto slot=sy85::modeRecallTarget(slots,perf,empty||recovered,clean||recovered,processor.programChannel(),ready);
  if(!slot){
   hardwareBrowser.setMessage(empty?"No patch loaded | Select a hardware slot":clean?"Local view | Select a hardware slot":"Local patch retained | Select explicitly to replace");return;
  }
  const bool first=!slots.last[perf];
  if(selectHardwareProgram(*slot)){
   hardwareBrowser.followSelection(*slot);
   if(first)hardwareBrowser.setMessage("Selecting A1 | Awaiting actual hardware readback");
  }
 }
 bool keyPressed(const juce::KeyPress& key,juce::Component* originatingComponent)override{
  const auto mods=key.getModifiers();const int code=key.getKeyCode();
  const bool command=mods.isCtrlDown()||mods.isCommandDown();
  const bool undo=command&&!mods.isAltDown()&&!mods.isShiftDown()&&(code=='z'||code=='Z');
  const bool redo=command&&!mods.isAltDown()&&((!mods.isShiftDown()&&(code=='y'||code=='Y'))||(mods.isShiftDown()&&(code=='z'||code=='Z')));
  const bool navigate=mods.isAltDown()&&!mods.isShiftDown()&&!mods.isCtrlDown()&&!mods.isCommandDown()&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey);
  if(!undo&&!redo&&!navigate)return false;
  auto* focus=juce::Component::getCurrentlyFocusedComponent();if(!focus)focus=originatingComponent;
  bool belongs=false;
  for(auto* c=focus;c;c=c->getParentComponent()){
   if(dynamic_cast<juce::TextEditor*>(c)||dynamic_cast<juce::ComboBox*>(c)||(navigate&&dynamic_cast<juce::Slider*>(c)))return false;
   if(c==this){belongs=true;break;}
   #if JUCE_WINDOWS
   if(c==&browserWing||c==&diagnosticWing){belongs=true;break;}
   #endif
  }
  if(!belongs||juce::Component::getCurrentlyModalComponent()!=nullptr)return false;
  if(showGraphWorkspace&&!showLibrary&&!showSamples){
   if(undo||redo){if(dependencyWindow&&!graphSoundDrag&&!graphPerformanceDrag&&!graphTrackDrag)dependencyWindow->graphHistory(redo);return true;}
   return false; // graph navigation never operates the hardware browser
  }
  if(undo||redo)return applyHistory(redo);
  if(showLibrary||showSamples||showWaves||processor.isNative()||browserBusy()
     ||processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands()||!hasInput()||!hasOutput())return false;
  return hardwareBrowser.navigateShortcut(code==juce::KeyPress::leftKey?-1:1);
 }
 bool editBusy() const{return graphSession.active()||storedPatchRead.has_value()||workspaceAudition.active()||processor.recallBusy()||nowMs()<fxBulkUntil||deferredBrowse.active()||explicitMultiPending||infoStep>=0||previewLayer>=0||sdsActive()||multiDeadline||voiceDeadline||performanceDeadline||slotReadDue||pendingPfLoad||exitSequence.busy()||songModeSequence.busy()||songCatalog.active()||pendingBrowseSong>=0||setupProbeDeadline||nowMs()<readQuarantineUntil;}
 bool libraryBusy() const{return monitor.active()||editBusy();}
 bool browserBusy()const{return editBusy()||(monitor.active()&&!showPerformance);}
 void refreshLibrary(){librarian.setContext(!slotUnconfirmed&&(showPerformance?sy85::pf::validRaw(processor.readPerformance().raw):voice.getSize()==239),libraryBusy());hardwareBrowser.setContext(hasInput()&&hasOutput(),browserBusy(),libraryBusy());}
 void refreshPerformance(){
  if(!showPerformance)return;auto p=processor.readPerformance();
  performancePanel.setSnapshot(p.raw,editBusy()||slotUnconfirmed,p.confirmed,p.live);
  performancePanel.monitoring(fxMonitor?fxMonitor->held:monitor,authorised()&&!editBusy());
  if(monitor.active())performancePanel.notify("Temporary mix | Edits retained; muted levels restored on unmute");
  if(fxMonitor)performancePanel.notify("FX readback | Mute/Solo retained");
  if(fxMaskUncertain)performancePanel.notify("Logical mixer retained | Verify hardware format, then Send, or reselect patch");
  if(previewLayer>=0)performancePanel.notify("Temporary voice | Assign to keep, Cancel to restore");
  juce::String name="No performance loaded";
  if(p.raw.size()>113)name=juce::String::fromUTF8(reinterpret_cast<const char*>(p.raw.data()+105),8).trim();
  juce::String desc=juce::String(sy85::patches::category(name.toStdString()));if(sy85::pf::layout(p.raw)){int n=0;for(int i=0;i<4;++i)n+=sy85::pf::value(p.raw,i,sy85::pf::Field::enabled);desc+=" / "+juce::String(n)+" active layers";}lcd.setText("PERFORMANCE EDIT   "+name+"\n"+(slotUnconfirmed?((slotReadDue||performanceDeadline)?"Awaiting SY85 selection":"Not synced - Receive Performance"):desc),juce::dontSendNotification);
  request.setEnabled(hasInput()&&hasOutput()&&!libraryBusy()&&!fxMaskUncertain);
  if(exitSequence.busy())performancePanel.notify("Finishing transfer | Remote EXIT pending");
  send.setEnabled(hasOutput()&&!libraryBusy()&&!slotUnconfirmed&&p.confirmed&&sy85::pf::layout(p.raw));
  save.setEnabled(!slotUnconfirmed&&sy85::pf::validRaw(p.raw));
 }
 void setPerformanceView(bool visible,bool updateProcessor=true){
  ++graphPerformanceGeneration;history.clear();
  voiceEffects.cancelAutoApply();performancePanel.cancelEffectAutoApply();
  if(showMulti){disconnectMulti();showMulti=false;multiPanel.clearActivity();processor.takeMultiActivity();multiPanel.setVisible(false);multiButton.setToggleState(false,juce::dontSendNotification);libraryButton.setEnabled(true);patchesButton.setEnabled(true);followSynth.setEnabled(true);hardwareBrowser.setEnabled(true);import.setEnabled(true);import.setButtonText("Import SYX");}

  showSamples=showLibrary=false;sampleTools.setToggleState(false,juce::dontSendNotification);libraryButton.setToggleState(false,juce::dontSendNotification);
  showPerformance=visible;hardwareBrowser.setScope(visible);patchesButton.setButtonText("Browser");if(updateProcessor)processor.setPerformanceActive(visible);
  dirty=false;envelope.cancelDrag();voiceEditorButton.setToggleState(!visible,juce::dontSendNotification);performanceButton.setToggleState(visible,juce::dontSendNotification);performancePanel.setVisible(visible);
  request.setButtonText(visible?"Receive Performance":"Receive Current Voice");send.setButtonText("Send to Edit Buffer");
  if(visible){
   processor.stopAudition();showLibrary=showSamples=showWaves=showEnvelope=false;
   librarian.setVisible(false);libraryButton.setToggleState(false,juce::dontSendNotification);waveBrowser.setVisible(false);waveButton.setToggleState(false,juce::dontSendNotification);
   envelope.setVisible(false);graphButton.setVisible(false);pitchKnobs.setVisible(false);
   sampleTools.setToggleState(false,juce::dontSendNotification);
  }
  for(auto& b:sectionButtons)b.setVisible(!visible);
  for(auto* c:std::initializer_list<juce::Component*>{&compare,&waveButton,&sampleTools})c->setVisible(!visible);
  if(visible){for(auto& c:sliders)c.setVisible(false);for(auto& c:labels)c.setVisible(false);for(auto& c:functions)c.setVisible(false);refreshPerformance();}
  else{loadPage();save.setEnabled(voice.getSize()==239||latest.getSize()!=0);}
  resizeForPanels();
 }
 void cancelSongOperations(){
  pendingBrowseSong=-1;verifiedBrowseSong=-1;browseExpected.clear();browsePreserveLocal=false;startupMultiSync=false;explicitMultiPending=false;recallBrowse=false;
  if(remoteBrowseInProgress){
   multiQuarantine=std::max(multiQuarantine,songNavigation.quarantine(nowMs()));
   songNavigation.cancel(songModeEpoch==processor.midiEpoch()&&hasOutput(),[this](uint8_t key,bool pressed){return sendNavigation(key,pressed);});
   remoteBrowseInProgress=false;
  }
  if(setupProbeDeadline){multiQuarantine=std::max({multiQuarantine,setupProbeDeadline+100,nowMs()+200});setupProbeDeadline=0;}
  if(songCatalog.active()){multiQuarantine=std::max(multiQuarantine,songCatalog.quarantine(nowMs()));songCatalog.cancel();hardwareBrowser.setMessage("Song name read cancelled | Names received are retained");}
  // Do not send to a newly connected device after an epoch change.
  if(songModeSequence.busy())multiQuarantine=std::max(multiQuarantine,nowMs()+400);
  songModeSequence.cancel(songModeEpoch==processor.midiEpoch()&&hasOutput(),[this](bool pressed){return sendSongMode(pressed);});
 }
 void disconnectMulti(){
  ++graphTrackGeneration;graphTrackDrag.reset();pendingGraphTrackHistory.reset();
  history.clear();panReportExpected.clear();panReport.clear();
  autoSongScanPending=false;autoMultiSyncPending=false;
  if(showMulti)forgetMonitor();
  if(multiDeadline)multiQuarantine=std::max({multiQuarantine,multiDeadline+100,nowMs()+200});
  multiDeadline=0;multiIntent=sy85::multi::ReadIntent::receive;multiLive.reset();multiPanel.clearConfirmation();
  if(!processor.recallBusy()&&!processor.multiRecallOwned())processor.bridgeConnection().discardCommands();processor.clearOutgoingMidi();cancelSongOperations();
  multiPanel.notify("Offline | Select the matching Song on the SY85 before receiving or applying.");
 }
 void setMultiView(bool updateProcessor=true){
  if(showMulti)return;
  setPerformanceView(false,updateProcessor);
  if(updateProcessor)processor.setMultiActive();
  showMulti=true;autoSongScanPending=!processor.multiRecallOwned();autoMultiSyncPending=!processor.multiRecallOwned();showPerformance=false;dirty=false;processor.disarmAutomation(true);processor.stopAudition();processor.resetPerformanceProof();
  showLibrary=showSamples=showWaves=showEnvelope=false;
  librarian.setVisible(false);samplePage.setVisible(false);waveBrowser.setVisible(false);envelope.setVisible(false);
  for(auto& b:sectionButtons)b.setVisible(false);
  for(auto& c:sliders)c.setVisible(false);for(auto& c:labels)c.setVisible(false);for(auto& c:functions)c.setVisible(false);
  for(auto* c:std::initializer_list<juce::Component*>{&compare,&waveButton,&sampleTools,&graphButton,&pitchKnobs,&voiceEffects})c->setVisible(false);
  voiceEditorButton.setToggleState(false,juce::dontSendNotification);performanceButton.setToggleState(false,juce::dontSendNotification);multiButton.setToggleState(true,juce::dontSendNotification);
  slotUnconfirmed=false;if(!processor.recallBusy()&&!processor.multiRecallOwned())processor.bridgeConnection().discardCommands();processor.clearOutgoingMidi();libraryButton.setEnabled(false);followSynth.setEnabled(false);hardwareBrowser.setEnabled(true);
  request.setButtonText("Refresh from Synth");send.setButtonText("Apply saved mixer");import.setButtonText("Import Multi SYX");import.setEnabled(true);
  multiPanel.setVisible(true);multiPanel.setBackup(processor.readMultiBackup());
  auto mu=processor.readMulti();if(sy85::multi::valid(mu.raw))multiPanel.selectSong(mu.raw[31]);
  hardwareBrowser.setSongScope(multiPanel.selectedSong());
  hardwareBrowser.setSongNames(songCatalog.entries());
  refreshMulti();resizeForPanels();
 }
 void refreshMulti(){
  if(dependencyWindow&&dependencyWindow->setSongSnapshots(songCatalog.snapshots()))syncContextBrowser();
  if(!showMulti)return;
  auto m=processor.readMulti();bool valid=sy85::multi::valid(m.raw);
  juce::String name=valid?juce::String::fromUTF8(reinterpret_cast<const char*>(m.raw.data()+sy85::multi::nameOffset),8).trim():juce::String("No Multi received");
  lcd.setText("MULTI EDIT   "+name+"\n16 MIDI channels  /  "+(multiLive.active()?juce::String("Live mixer"):juce::String("Local mixer")),juce::dontSendNotification);
  const bool ready=hasInput()&&hasOutput()&&nowMs()>=multiQuarantine;
  multiPanel.monitoring(monitor,(output!=nullptr||processor.canPreview())&&authorised(),valid&&readMixer!=m.raw);
  const bool working=processor.multiRecallOwned()||explicitMultiPending||multiDeadline||songModeSequence.busy()||songCatalog.active()||pendingBrowseSong>=0||setupProbeDeadline;
  multiPanel.setSnapshot(m.raw,working,multiLive.active(),ready);
  hardwareBrowser.setContext(ready,libraryBusy());
  hardwareBrowser.allowSongScan(canScanSongs());
  hardwareBrowser.followSong(multiPanel.selectedSong());
  request.setEnabled(ready&&multiPanel.confirmedSong()&&!libraryBusy());send.setEnabled(ready&&multiPanel.confirmedSong()&&valid&&m.raw[31]==multiPanel.selectedSong()&&!libraryBusy());save.setEnabled(valid);import.setEnabled(!libraryBusy());
 }
 bool sendSongMode(bool pressed){
  if(!hasOutput()||songModeEpoch!=processor.midiEpoch())return false;
  auto b=sy85::remoteSong(pressed);
  if(!sendMidi(juce::MidiMessage(b.data(),int(b.size()))))return false;
  append(pressed?"TX remote SONG press":"TX remote SONG release");return true;
 }
 void enterSongMode(){
  if(!showMulti||multiLive.active()||multiPanel.confirmedSong()||libraryBusy()||!hasInput()||!hasOutput()||processor.isNative()||nowMs()<multiQuarantine||processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands())return;
  songModeEpoch=processor.midiEpoch();
  if(songModeSequence.manual(nowMs())){multiPanel.notify("Entering SONG mode | Confirm the actual Song number on the synth");refreshMulti();}
 }
 bool sendNavigation(uint8_t key,bool pressed){
  if(!showMulti||!hasOutput()||songModeEpoch!=processor.midiEpoch()||processor.isNative()){append("Song navigation TX blocked | Mode, MIDI endpoint or epoch changed");return false;}
  auto b=key==0?sy85::songsetup::request():key==13?sy85::remoteSong(pressed):sy85::remoteSongStep(key==33,pressed);
  if(key!=0&&key!=13&&key!=32&&key!=33)return false;
  bool accepted=false;
  if(!processor.withMultiAuthority(songModeEpoch,[&]{accepted=sendMidi(juce::MidiMessage(b.data(),int(b.size())));})||!accepted){append("Song navigation TX rejected | MIDI transport or authority");return false;}
  if(key==0)append("TX Song navigation SS read | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());
  else append(juce::String("TX remote ")+(key==13?"SONG":key==33?"INC":"DEC")+(pressed?" press":" release"));
  return true;
 }
 void serviceGraphSongSelection(){
  if(pendingGraphSong<0)return;
  if(pendingGraphSongEpoch==processor.midiEpoch()&&(remoteBrowseInProgress||pendingBrowseSong>=0||multiDeadline||songModeSequence.busy()))return;
  const auto wanted=pendingGraphSong;pendingGraphSong=-1;
  const auto m=processor.readMulti();
  const bool matched=pendingGraphSongEpoch==processor.midiEpoch()&&showMulti&&multiLive.active()&&multiAuthority()&&
   sy85::multi::valid(m.raw)&&m.raw[31]==wanted&&multiLive.settled(m.raw);
  dependencyWindow->auditioning(false,matched?"Song selected - local edits not deployed":"Song selection not verified - previous project retained");
  if(matched&&dependencyWindow->selectVerifiedSong(m.raw,pendingGraphSongAsset)){
   dependencyWindow->auditioning(false,"Hardware Song "+juce::String(wanted+1)+" selected | Project edits not deployed");
   syncContextBrowser();
   contextBrowser.setNotice("Song "+juce::String(wanted+1)+" selected on hardware. Local edits retained; not deployed.");
  }else{
   syncContextBrowser();
   contextBrowser.setNotice(matched?"Hardware Song selected but project cannot open it. Project retained.":"Song selection not verified. Project retained; read the physical Song and retry.");
  }
 }
 bool chooseGraphSong(const sy85::studio::BrowserContext& ctx,const sy85::studio::BrowserChoice& choice){
  if(!showMulti||!hasInput()||!hasOutput()||processor.isNative())return false;
  const int song=dependencyWindow->browserSongTarget(ctx,choice);
  if(song<0||song>=sy85::multi::songs)return false;
  if(!automaticSongSelection){contextBrowser.setNotice("Automatic Song selection is disabled. Enable it to synchronize the project and synth.");return true;}
  if(libraryBusy()||nowMs()<multiQuarantine){contextBrowser.setNotice("MIDI busy - choose the Song again when ready.");return true;}
  pendingGraphSongAsset=choice.asset;
  chooseSongTarget(song);
  pendingGraphSong=song;pendingGraphSongEpoch=processor.midiEpoch();
  if(remoteBrowseInProgress||pendingBrowseSong>=0||multiDeadline){
   dependencyWindow->auditioning(true,"Selecting Song "+juce::String(song+1)+" on hardware...");
   contextBrowser.setNotice("Waiting for Song number and mixer readback.");
  }else serviceGraphSongSelection();
  return true;
 }
 void chooseSongTarget(int song){
  using namespace sy85::multi;
  autoSongScanPending=false;autoMultiSyncPending=false;
  append("Song selection requested | Song "+juce::String(song+1));
  auto blocked=[this](const juce::String& reason){append("Song selection blocked | "+reason);hardwareBrowser.setMessage(reason);};
  if(!showMulti||song<0||song>=songs){blocked("Invalid Song target or mode");return;}
  if(libraryBusy()){blocked("Wait for active MIDI operation, then retry");return;}
  if(song==multiPanel.selectedSong()&&multiLive.active()){append("Song already selected and live");return;}
  if(hasInput()&&hasOutput()&&nowMs()<multiQuarantine){blocked("Wait for the previous read to settle, then choose again");return;}
  const auto local=processor.readMulti().raw;
  const bool drained=!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands();
  if(!drained||(multiLive.active()&&!multiLive.settled(local))){
   blocked("Wait for live mixer edits to finish, then choose again");return;
  }
  const bool safe=browseMayReplace(local,readMixer,multiLive.active()&&multiLive.settled(local),drained);
  const int verifiedCurrent=multiLive.active()&&multiAuthority()&&sy85::multi::valid(local)&&multiLive.settled(local)?int(local[31]):-1;
  disconnectMulti();multiPanel.selectSong(song);
  // Selection itself is non-destructive. A dirty or recalled mixer blocks
  // replacement, not remote navigation; explicit Receive remains necessary.
  browsePreserveLocal=!safe;
  if(!safe)append("Local mixer retained | Navigation only; no automatic mixer replacement");
  if(!hasInput()||!hasOutput()||processor.isNative()||nowMs()<multiQuarantine){
   blocked("Local target Song "+juce::String(song+1)+" | MIDI unavailable or settling; retry");
   refreshMulti();return;
  }
  // Explicit browser action only. Verified remote steps are enabled by default;
  // number readback does not prove active Song mode or stopped transport.
  songModeEpoch=processor.midiEpoch();
  if(automaticSongSelection){
   if(songNavigation.begin(song,nowMs(),verifiedCurrent)){
    pendingBrowseSong=song;browseExpected=local;remoteBrowseInProgress=true;
    hardwareBrowser.setMessage("Selecting Song "+juce::String(song+1)+" on SY85 | Checking each step");
    multiPanel.notify("Remote Song navigation | Keep synth stopped and do not touch its controls");
    append("Song navigation started | Song "+juce::String(song+1));
   }else blocked("Navigation state not idle; retry");
  }else if(browsePreserveLocal){
   blocked("Manual selection | Local mixer retained; explicitly Receive to replace");
  }else if(songModeSequence.manual(nowMs())){
   pendingBrowseSong=song;browseExpected=local;
   hardwareBrowser.setMessage("Entering SONG mode | Loading Song "+juce::String(song+1)+" mixer");
   multiPanel.notify("Loading addressed mixer offline | Confirm matching number on synth");
  }
  refreshMulti();
 }
 void confirmSongTarget(){
  using namespace sy85::multi;
  if(!showMulti||!multiPanel.confirmedSong()||libraryBusy())return;
  const auto local=processor.readMulti().raw;
  if(!browseMayReplace(local,readMixer,false,false)){
   multiPanel.notify("Song confirmed | Local edits kept: Apply saved mixer or explicitly Receive");return;
  }
  requestMulti(multiPanel.selectedSong(),ReadIntent::receive);
 }
 bool canProbeSongSetup(){
  return showMulti&&!multiLive.active()&&!multiPanel.confirmedSong()&&!libraryBusy()&&!processor.isNative()&&hasInput()&&hasOutput()&&nowMs()>=multiQuarantine&&!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands();
 }
 void startSongSetupProbe(){
  if(!canProbeSongSetup())return;
  setupProbeEpoch=processor.midiEpoch();
  auto b=sy85::songsetup::request();
  if(sendMidi(juce::MidiMessage(b.data(),int(b.size())))){
   setupProbeDeadline=nowMs()+3000;
   append("TX read-only Seq Setup SS request | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());
   multiPanel.notify("Reading Song setup for diagnostics (no changes)");
   if(!showLog&&diagnostics.onClick)diagnostics.onClick();
  }else multiPanel.notify("Song setup read failed | Check MIDI");
  refreshMulti();
 }
 bool canScanSongs(){
  if(!showMulti||libraryBusy()||processor.isNative()||!hasInput()||!hasOutput()||nowMs()<multiQuarantine||
     processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands())return false;
  return !multiLive.active()||(multiAuthority()&&multiLive.settled(processor.readMulti().raw));
 }
 void startSongScan(bool missingOnly=false){
  if(!canScanSongs())return;
  autoSongScanPending=false;songCatalogEpoch=processor.midiEpoch();
  songCatalog.begin(nowMs(),missingOnly);hardwareBrowser.setSongNames(songCatalog.entries());
  if(songCatalog.active())hardwareBrowser.setMessage("Reading Song names | No Song selected or written");
  refreshMulti();
 }
 void tickSongOperations(){
  // Only a user tab click sets this request. A host-state restore never does.
  if(explicitMultiPending){
   if(!showMulti||explicitMultiEpoch!=processor.midiEpoch()||nowMs()>explicitMultiUntil){explicitMultiPending=false;return;}
   explicitMultiPending=false; // readiness check must exclude this request itself
   if(!canProbeSongSetup()){explicitMultiPending=true;return;}
   const auto local=processor.readMulti().raw;
   if(!automaticSongSelection){enterSongMode();return;}
   const bool hasSaved=sy85::multi::valid(local);
   const int target=hasSaved?int(local[31]):-1;
   songModeEpoch=processor.midiEpoch();
   if(songNavigation.begin(target,nowMs())){
    recallBrowse=hasSaved;startupMultiSync=!hasSaved;remoteBrowseInProgress=true;browseExpected=local;
    pendingBrowseSong=hasSaved?target:0;browsePreserveLocal=false;
    if(hasSaved)multiPanel.selectSong(target);
    multiPanel.notify("Selecting saved Song | Checking hardware without writing mixer");
   }
   return;
  }
  if(autoSongScanPending&&songCatalog.complete())autoSongScanPending=false;
  if(autoSongScanPending&&canScanSongs()){startSongScan(true);return;}
  if(autoMultiSyncPending&&canProbeSongSetup()){
   autoMultiSyncPending=false;
   auto local=processor.readMulti().raw;
   // Host recall remains explicit; standalone snapshots are backed up before replacement.
   if(processor.standalone()||sy85::multi::browseMayReplace(local,readMixer,false,false)){
    songModeEpoch=processor.midiEpoch();
    if(songNavigation.begin(-1,nowMs())){
     startupMultiSync=true;remoteBrowseInProgress=true;browseExpected=local;
     pendingBrowseSong=0; // busy sentinel until current hardware number is known
     browsePreserveLocal=false;
     multiPanel.notify("Synchronising current hardware Song");
    }
   }
   return;
  }
  if(remoteBrowseInProgress){
   const bool current=showMulti&&hasInput()&&hasOutput()&&!processor.isNative()&&songModeEpoch==processor.midiEpoch()&&processor.readMulti().raw==browseExpected;
   const bool drained=!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands();
   songNavigation.tick(nowMs(),current,drained,[this](uint8_t key,bool pressed){return sendNavigation(key,pressed);});
   auto result=songNavigation.result();
   if(result==sy85::songsetup::Navigation::Result::none)return;
   const bool startup=startupMultiSync;startupMultiSync=false;
   if(startup&&result==sy85::songsetup::Navigation::Result::selected&&current){
    pendingBrowseSong=songNavigation.destination();multiPanel.selectSong(pendingBrowseSong);
   }
   const bool selected=result==sy85::songsetup::Navigation::Result::selected&&current&&songNavigation.destination()==pendingBrowseSong;
   multiQuarantine=std::max(multiQuarantine,songNavigation.quarantine(nowMs()));
   songNavigation.cancel(songModeEpoch==processor.midiEpoch()&&hasOutput(),[this](uint8_t key,bool pressed){return sendNavigation(key,pressed);});
   remoteBrowseInProgress=false;
   if(selected){
    if(browsePreserveLocal){
     pendingBrowseSong=-1;verifiedBrowseSong=-1;browseExpected.clear();browsePreserveLocal=false;
     append("Song number matched | Local mixer retained; explicit Receive required");
     hardwareBrowser.setMessage("Hardware Song matched | Local mixer retained; confirm and Receive to replace");
     multiPanel.notify("Hardware Song matched | Local mixer retained; confirm LCD and explicitly Receive");
     return;
    }
    verifiedBrowseSong=pendingBrowseSong;
    append("Song navigation readback matched | Song "+juce::String(verifiedBrowseSong+1)+" | Mixer read next");
    multiPanel.notify("Song number readback matched | Reading addressed mixer");
   }else{
    pendingBrowseSong=-1;verifiedBrowseSong=-1;browseExpected.clear();browsePreserveLocal=false;recallBrowse=false;
    append("Song navigation stopped | No further keys; manual selection required");
    hardwareBrowser.setMessage("Navigation stopped | Confirm actual Song on synth; local mixer retained");
    multiPanel.notify("Remote navigation stopped | Retry or use manual selection");
   }
   return;
  }
  if(songModeSequence.busy()){
   auto connected=showMulti&&hasInput()&&hasOutput()&&songModeEpoch==processor.midiEpoch();
   songModeSequence.tick(nowMs(),connected,false,true,[this](bool pressed){return sendSongMode(pressed);});
   if(!songModeSequence.busy()){multiQuarantine=std::max(multiQuarantine,nowMs()+400);multiPanel.notify(pendingBrowseSong>=0?"Reading addressed mixer next | Number confirmation still required":"Check SONG mode and select the matching number on the SY85");}
  }
  if(pendingBrowseSong>=0&&!songModeSequence.busy()&&nowMs()>=multiQuarantine){
   int song=pendingBrowseSong;pendingBrowseSong=-1;
   if(showMulti&&songModeEpoch==processor.midiEpoch()&&processor.readMulti().raw==browseExpected)
    requestMulti(song,sy85::multi::ReadIntent::browse);
   else{verifiedBrowseSong=-1;browseExpected.clear();recallBrowse=false;multiPanel.notify("Song browse cancelled | Local mixer retained");}
  }
  if(setupProbeDeadline&&(!hasInput()||!hasOutput()||setupProbeEpoch!=processor.midiEpoch()||nowMs()>setupProbeDeadline)){
   setupProbeDeadline=0;multiQuarantine=std::max(multiQuarantine,nowMs()+300);
   multiPanel.notify("Seq Setup read timed out | No Song status inferred");append("Seq Setup SS read timed out");
  }
  if(!songCatalog.active())return;
  if(!hasInput()||!hasOutput()||songCatalogEpoch!=processor.midiEpoch()||songCatalog.expired(nowMs())){
   multiQuarantine=std::max(multiQuarantine,songCatalog.quarantine(nowMs()));songCatalog.cancel();
   hardwareBrowser.setMessage("Song read stopped | Names received are retained");return;
  }
  if(auto song=songCatalog.next(nowMs())){
   auto b=sy85::multi::request(*song);
   bool sent=false;
   if(processor.withMultiAuthority(songCatalogEpoch,[&]{sent=sendMidi(juce::MidiMessage(b.data(),int(b.size())));})&&sent&&songCatalog.sent(*song,nowMs())){
    append("TX Song name request | Song "+juce::String(*song+1));
    hardwareBrowser.setMessage("Reading Song "+juce::String(*song+1)+" of 10");
   }else{songCatalog.cancel();multiQuarantine=nowMs()+300;hardwareBrowser.setMessage("Song read failed | Try again");}
  }
 }
 // Explicit, non-selecting numbered MU read. Apply and Verify compare only
 // the mixer fields; verification is read-only and preserves existing authority on a match.
 bool multiAuthority()const{
  return sy85::multi::readAuthority(multiPanel.confirmedSong(),multiPanel.selectedSong(),multiSong,hasInput()&&hasOutput(),processor.midiEpoch()==multiEpoch);
 }
 bool multiReadAuthority()const{
  return sy85::multi::readIntentAuthority(multiIntent,multiPanel.confirmedSong(),multiPanel.selectedSong(),multiSong,hasInput()&&hasOutput(),processor.midiEpoch()==multiEpoch);
 }
 bool canCopyPanReport(){
  return showMulti&&!libraryBusy()&&!panReport.isEmpty()&&panReportEpoch==processor.midiEpoch()&&processor.readMulti().raw==panReportExpected;
 }
 void requestMulti(int song,bool apply){requestMulti(song,apply?sy85::multi::ReadIntent::apply:sy85::multi::ReadIntent::receive);}
 void requestMulti(int song,sy85::multi::ReadIntent intent){
  using namespace sy85::multi;
  if(!showMulti||libraryBusy()||nowMs()<multiQuarantine||!hasInput()||!hasOutput()||song<0||song>=songs||song!=multiPanel.selectedSong())return;
  if(intent==ReadIntent::browse?(multiPanel.confirmedSong()||multiLive.active()):!multiPanel.confirmedSong())return;
  processor.releaseTestNote();auto saved=processor.readMulti();
  if(intent==ReadIntent::browse&&saved.raw!=browseExpected)return;
  if(intent!=ReadIntent::receive&&intent!=ReadIntent::browse&&(!valid(saved.raw)||saved.raw[31]!=song))return;
  if(intent==ReadIntent::verify&&((multiLive.active()&&!multiLive.settled(saved.raw))||processor.bridgeConnection().hasPendingUiCommands()||processor.hasOutgoingMidi())){
   multiPanel.notify("Mixer edits still queued | Wait, then Verify again");return;
  }
  ++graphTrackGeneration;graphTrackDrag.reset();pendingGraphTrackHistory.reset();
  panReportExpected.clear();panReport.clear();
  // Request does NOT select a Song. The user must select the same Song on the synth.
  multiEpoch=processor.midiEpoch();if(intent!=ReadIntent::verify)multiLive.reset();multiSong=song;multiIntent=intent;
  if(!processor.withMultiAuthority(multiEpoch,[&]{
   processor.bridgeConnection().clearCommands();processor.bridgeConnection().discardReceived();processor.clearSysEx();
   {juce::ScopedLock guard(lock);received.clear();}
   auto b=sy85::multi::request(song);
   if(sendMidi(juce::MidiMessage(b.data(),int(b.size())))){
    multiDeadline=nowMs()+3000;multiPanel.notify(intent==ReadIntent::verify?juce::String("Verifying saved mixer..."):intent==ReadIntent::browse?"Reading Song "+juce::String(song+1)+" mixer offline...":"Waiting for matching Song "+juce::String(song+1)+" Multi data...");append("TX Multi request | Song "+juce::String(song+1));
   }else {multiLive.reset();multiIntent=ReadIntent::receive;recallBrowse=false;verifiedBrowseSong=-1;browseExpected.clear();multiPanel.notify("Unable to send Multi request");}
  }))disconnectMulti();
  refreshMulti();
 }
 void receiveMulti(std::span<const uint8_t> raw){
  using namespace sy85::multi;
  if(remoteBrowseInProgress){
   if(sy85::multi::parameter(raw)){if(!echo(raw)){disconnectMulti();multiPanel.notify("Mixer changed during navigation | Local data retained");}return;}
   if(songNavigation.receive(raw,nowMs())){
    auto n=sy85::songsetup::selected(raw);
    if(raw.size()<=1024)append("RX Song navigation SS | "+juce::String::toHexString(raw.data(),int(raw.size()),1).toUpperCase());
    append(n?"Song navigation readback | Song "+juce::String(*n+1):"Song navigation readback invalid");
   }
   return;
  }
  if(setupProbeDeadline){
   if(nowMs()<=setupProbeDeadline&&setupProbeEpoch==processor.midiEpoch()&&sy85::songsetup::valid(raw)){
    setupProbeDeadline=0;multiQuarantine=std::max(multiQuarantine,nowMs()+300);
    auto n=sy85::songsetup::candidate(raw);
    append("RX Seq Setup SS | "+juce::String(int(raw.size()))+" bytes | "+juce::String::toHexString(raw.data(),int(raw.size()),1).toUpperCase());
    auto selected=sy85::songsetup::selected(raw);
    append(selected?"SS Song number "+juce::String(*selected+1)+" (verified layout, wire offset 37)":n?"SS unverified Song candidate "+juce::String(*n+1)+" (wire offset 37)":"SS Song number unavailable");
    multiPanel.notify("Seq Setup captured | Compare the number on the synth; diagnostic only");
   }else if(nowMs()<=setupProbeDeadline&&setupProbeEpoch==processor.midiEpoch()&&raw.size()>=16&&raw.size()<=1024&&raw[14]=='S'&&raw[15]=='S'){
    append("RX Seq Setup SS rejected | "+juce::String(int(raw.size()))+" bytes | "+juce::String::toHexString(raw.data(),int(raw.size()),1).toUpperCase());
   }
   return;
  }
  if(songCatalog.active()&&sy85::multi::parameter(raw)&&!echo(raw)){
   // A hardware mixer adjustment is not a catalogue reply. Stop the name
   // read and process the live update with ordinary authority checks.
   multiQuarantine=std::max(multiQuarantine,songCatalog.quarantine(nowMs()));songCatalog.cancel();
   hardwareBrowser.setMessage("Song name scan interrupted | Refresh to complete");
  }
  if(songCatalog.active()){
   if(songCatalogEpoch==processor.midiEpoch()&&songCatalog.receive(raw,nowMs())){
    hardwareBrowser.setSongNames(songCatalog.entries());
    append("RX Song name | Song "+juce::String(int(raw[31])+1));
    if(!songCatalog.active()){multiQuarantine=nowMs()+300;hardwareBrowser.setMessage(multiLive.active()?"Song names read | Live mixer retained":"Song names read | Choose a Song");}
   }
   return;
  }
  if((multiLive.active()&&!multiAuthority())||(multiDeadline&&!multiReadAuthority())){disconnectMulti();return;}
  if(sy85::multi::parameter(raw)){if(echo(raw))return;if(previewLayer>=0){lostMonitor();return;}
   if(auto msg=sy85::multi::parse(raw);msg&&monitor.active()&&msg->param==2&&monitor.silent(msg->part)){lostMonitor();return;}
   if(multiDeadline){disconnectMulti();multiPanel.notify("Hardware has changed during read | Select Song and try again");return;}
   if(multiLive.active()){
    bool accepted=false;
    const bool current=processor.withMultiAuthority(multiEpoch,[&]{
     auto before=processor.readMulti().raw,after=before;
     accepted=multiLive.receive(after,raw,nowMs())&&processor.editMulti(before,after);
    });
    if(!current||!accepted){disconnectMulti();multiPanel.notify("Conflicting hardware Multi update | Local mixer kept; receive or apply again");}
   }
   return;
  }
  if(!matches(raw,multiSong,multiDeadline,nowMs())){
   if(raw.size()>=16&&raw[14]=='M'&&raw[15]=='U'){append("Multi: ignored nonmatching MU ("+juce::String(int(raw.size()))+" bytes)");append(juce::String::toHexString(raw.data(),int(raw.size()),1).toUpperCase());}return;
  }
  const auto intent=multiIntent;
  multiDeadline=0;multiIntent=ReadIntent::receive;multiQuarantine=nowMs()+200;
  if(!processor.withMultiAuthority(multiEpoch,[&]{
   auto hardware=Bytes(raw.begin(),raw.end());
   if(songCatalog.capture(hardware))hardwareBrowser.setSongNames(songCatalog.entries());
   if(intent==ReadIntent::browse&&!songCatalog.complete())autoSongScanPending=true;
   auto saved=processor.readMulti().raw;
   if(intent==ReadIntent::browse){
    multiLive.reset();
    const bool unchanged=saved==browseExpected;browseExpected.clear();
    if(recallBrowse){
     recallBrowse=false;
     const bool verified=unchanged&&verifiedBrowseSong==multiSong&&songModeEpoch==multiEpoch;
     verifiedBrowseSong=-1;
     if(!verified){multiPanel.notify("Recall cancelled | Local mixer retained");return;}
     readMixer=hardware;
     // Exact supported wire match (including unmapped bytes), not just Song number.
     if(multiLive.arm(hardware)&&multiLive.settled(saved)){
      multiPanel.confirmReadback();multiPanel.notify("Live | Saved mixer already matches hardware");
      append("Explicit Multi recall | Verified Song and mixer match; no writes");
     }else{
      multiLive.reset();
      // Verified addressed Song: one explicit Apply if the name also matches;
      // otherwise require physical confirmation, protecting a different Song.
      if(sameSongName(saved,hardware))multiPanel.confirmReadback();
      multiPanel.notify("Saved mixer retained | Apply saved mixer to restore hardware");
      append("Explicit Multi recall | Hardware differs; no automatic mixer writes");
     }
     return;
    }
    if(unchanged&&processor.standalone()&&valid(saved)&&saved!=hardware&&saved!=readMixer){
     auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("SY85Studio").getChildFile("Recovered Mixers");
     auto file=folder.getNonexistentChildFile("Song "+juce::String(int(saved[31])+1),".syx");
     if(!folder.createDirectory().wasOk()||!file.replaceWithData(saved.data(),saved.size())){
      multiPanel.notify("Backup failed | Local mixer retained; explicitly save before refreshing");return;
     }
     append("Preserved local mixer | "+file.getFullPathName());
    }
    if(!unchanged||!processor.replaceMulti(hardware)){multiPanel.notify("Browser read cancelled | Local mixer retained");return;}
    readMixer=hardware;
    bool readbackMatched=verifiedBrowseSong==multiSong&&songModeEpoch==multiEpoch;verifiedBrowseSong=-1;
    if(readbackMatched&&multiLive.arm(hardware)){
     multiPanel.confirmReadback();
     hardwareBrowser.setMessage("Loaded Song "+juce::String(multiSong+1)+" | Hardware matched");
     multiPanel.notify("Live | Song number and mixer readback matched; keep synth stopped and on this Song");
     append("RX Multi | Automatic Song selection confirmed | Song "+juce::String(multiSong+1));
     return;
    }
    hardwareBrowser.setMessage("Loaded Song "+juce::String(multiSong+1)+(readbackMatched?" | SS number matched; confirm LCD":" | Select same number on synth"));
    multiPanel.notify(readbackMatched?"Song number matched | Confirm Song Play LCD to go live":"Mixer loaded offline | Confirm hardware number to enable live editing");
    append("RX offline Song mixer | Song "+juce::String(multiSong+1)+" | No live authority");
    return;
   }
   if(intent==ReadIntent::verify){
    panReportExpected=saved;panReportEpoch=multiEpoch;panReport=juce::String(sy85::multi::panReport(saved,hardware));
    readMixer=hardware;auto diff=differences(saved,hardware);
    if(!diff){multiLive.reset();multiPanel.notify("Verification failed: no comparable mixer");return;}
    if(diff->empty()){multiPanel.notify(multiLive.active()?"Verified Song dump: 16 mixer parts match | Live":"Verified Song dump: 16 mixer parts match | Offline");append("RX Multi verification | All supported mixer fields match");}
    else{
     multiLive.reset();multiPanel.clearConfirmation();multiPanel.notify("Verification: "+juce::String(int(diff->size()))+" differences | Local mixer kept");
     for(const auto& d:*diff)append("Multi verify | Ch "+juce::String(d.part+1)+" "+d.field+": saved "+juce::String(d.expected)+", hardware "+juce::String(d.actual));
    }
    return;
   }
   auto target=intent==ReadIntent::apply?mergeMixer(hardware,saved):hardware;
   if(target.empty()||!processor.replaceMulti(target)){disconnectMulti();multiPanel.notify("Cannot apply unsupported/external assignment change | Local mixer kept");return;}
   if(saved!=target)history.clear();readMixer=hardware;multiLive.arm(hardware);
   multiPanel.notify("Live | Keep Song "+juce::String(multiSong+1)+" selected on the synth. Changes target that current Multi.");
   append("RX Multi | Song "+juce::String(multiSong+1)+" | 16 parts | checksum valid");
  }))disconnectMulti();
  refreshMulti();
 }
 void tickMulti(){
  using namespace sy85::multi;
  if((multiLive.active()&&!multiAuthority())||(multiDeadline&&!multiReadAuthority()))disconnectMulti();
  if(multiDeadline&&nowMs()>multiDeadline){
   disconnectMulti();multiPanel.notify("Multi receive timed out | Check Song, device number and MIDI connection.");append("Multi read timed out");
  }
  serviceGraphTrackDrag();
  if(multiLive.active()&&!multiDeadline&&(!showGraphWorkspace||graphPerformanceInputClear())){
   const bool current=processor.withMultiAuthority(multiEpoch,[&]{
    auto raw=processor.readMulti().raw;
    multiLive.flush(raw,3,[this](const Bytes& b){if(sy85::suppressMonitorLevel(monitor,true,b))return true; if(!(monitor.active()?temporary(b):sendMidi(juce::MidiMessage(b.data(),int(b.size())))))return false;
     if(auto msg=sy85::multi::parse(b);msg&&msg->param==1){
      int level=monitor.silent(msg->part)?0:sy85::multi::value(processor.readMulti().raw,msg->part,sy85::multi::Field::volume);
      if(!temporary(sy85::monitorLevel(true,msg->part,level)))return false;
     }
     if(auto msg=sy85::multi::parse(b);msg&&msg->param==5)append("TX Multi | Ch "+juce::String(msg->part+1)+" Pan "+((msg->value&64)?juce::String("VCE"):juce::String(std::max(-31,(msg->value&63)-32)))+" | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());else append("TX Multi | Ch "+juce::String(int(b[5]))+" | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());return true;},nowMs());
   });
   if(!current||!multiLive.active()){disconnectMulti();multiPanel.notify("MIDI send or mixer authority failed | Local mixer retained; receive or apply again");}
  }
  serviceGraphTrackHistory();refreshMulti();if(showLog&&!logPaused&&logNeedsRebuild)rebuildLog();
 }
 sy85::studio::StoredReadStatus graphStoredReadStatus(sy85::studio::dep::Slot slot){
  using namespace sy85::multi::dependencies;
  sy85::studio::StoredReadStatus status;
  if(!graphIsVisible()||!dependencyWindow->followingHardware()||(!showMulti&&!showPerformance)||
     !missingStoredSlot(processor.readMultiBackup(),slot))return status;
  status.offered=true;
  status.pending=storedPatchRead&&storedPatchRead->slot==slot;
  status.enabled=!storedPatchRead&&nowMs()>=storedReadAfter&&graphBackupReady()&&
    (showMulti?graphTrackReady():graphPerformanceReady());
  if(status.pending)status.message="Reading "+slotName(slot)+" (no mode change or memory write)...";
  else if(storedReadLastSlot==slot&&storedReadLastEpoch==processor.midiEpoch()&&!storedReadMessage.empty())
   status.message=storedReadMessage;
  else if(!status.enabled)status.message="Wait for a verified, idle MIDI connection to read "+slotName(slot)+".";
  else status.message="Read "+slotName(slot)+" directly from the connected SY85. No memory write.";
  return status;
 }
 bool storedReadCurrent(const StoredPatchRead& pending){
  if(!graphIsVisible()||!dependencyWindow->followingHardware()||processor.midiEpoch()!=pending.epoch||
     dependencyWindow->storedPatchTarget(pending.instrument)!=pending.slot||
     !(showMulti?graphTrackIdentityReady():graphPerformanceIdentityReady()))return false;
  juce::MemoryBlock current;processor.getStateInformation(current);
  return current==pending.expected;
 }
 void finishStoredRead(std::string reason,bool refresh=true){
  if(!storedPatchRead)return;
  const auto pending=std::move(*storedPatchRead);storedPatchRead.reset();
  storedReadAfter=std::max(nowMs()+1200,pending.deadline+600);
  storedReadLastSlot=pending.slot;storedReadLastEpoch=pending.epoch;
  storedReadMessage=std::move(reason);
  append("Stored patch read | "+juce::String(storedReadMessage));
  if(refresh&&dependencyWindow){dependencyWindow->refreshSoundReadiness();updateGraphRead();}
 }
 void startStoredRead(sy85::studio::dep::Slot slot,bool instrument){
  using namespace sy85::multi::dependencies;
  if(!graphStoredReadStatus(slot).enabled||dependencyWindow->storedPatchTarget(instrument)!=slot)return;
  autoStoredRead.markAttempt({slot,instrument,dependencyWindow->storedReadVisit(),processor.midiEpoch()},nowMs());
  juce::MemoryBlock expected;processor.getStateInformation(expected);
  if(!graphSnapshotValid||expected!=graphSnapshotBytes){
   storedReadLastSlot=slot;storedReadLastEpoch=processor.midiEpoch();
   storedReadMessage="Graph snapshot changed. Check the selection and press Read again.";
   refreshGraphSnapshot(true);return;
  }
  auto request=storedRequest(slot);
  if(request.empty())return;
  const auto epoch=processor.midiEpoch();
  storedReadLastSlot.reset();storedReadMessage.clear();
  storedPatchRead=StoredPatchRead{slot,instrument,epoch,nowMs()+3000,std::move(expected)};
  bool sent=false;
  auto action=[&]{if(storedReadCurrent(*storedPatchRead))sent=sendMidi(juce::MidiMessage(request.data(),int(request.size())));};
  if(showMulti)processor.withMultiAuthority(epoch,action);
  else processor.withPatchAuthority(epoch,true,action);
  if(!sent){finishStoredRead("Patch request could not be sent. Try again.");return;}
  append("TX stored patch read | "+juce::String(slotName(slot))+" | "+juce::String::toHexString(request.data(),int(request.size()),1).toUpperCase());
  dependencyWindow->refreshSoundReadiness();updateGraphRead();
 }
 void tickStoredRead(){
  if(!storedPatchRead)return;
  if(!storedReadCurrent(*storedPatchRead))finishStoredRead("Read cancelled: graph, patch or MIDI connection changed.");
  else if(nowMs()>=storedPatchRead->deadline)finishStoredRead("No matching stored-patch reply. Stop playback, check MIDI, then retry or attach a backup.");
 }
 void tickAutoStoredRead(){
  using namespace sy85::studio;
  std::optional<StoredReadTarget> target;
  bool ready=false;
  if(graphIsVisible()&&dependencyWindow->followingHardware()&&(showMulti||showPerformance)){
   for(bool instrument:{false,true}){
    if(auto slot=dependencyWindow->missingStoredPatchTarget(instrument)){
     auto status=graphStoredReadStatus(*slot);
     if(status.offered){
      target=StoredReadTarget{*slot,instrument,dependencyWindow->storedReadVisit(),processor.midiEpoch()};
      ready=status.enabled;
      break;
     }
    }
   }
  }
  const auto now=nowMs();
  autoStoredRead.observe(target,now);
  if(target&&storedPatchRead&&storedPatchRead->slot==target->slot&&
     storedPatchRead->instrument==target->instrument&&storedPatchRead->epoch==target->epoch){
   autoStoredRead.markAttempt(*target,now);return;
  }
  if(auto request=autoStoredRead.take(now,ready))startStoredRead(request->slot,request->instrument);
 }
 bool consumeStoredPatchReply(std::span<const uint8_t> raw){
  using namespace sy85::multi::dependencies;
  if(!addressedPatchFrame(raw)){
   // A requested stored slot must not be substituted with an edit-buffer
   // dump. No edit-buffer read can be active during this transaction.
   if(storedPatchRead&&patchDumpFrame(raw)){append("RX unexpected edit-buffer dump during stored patch read ignored");return true;}
   return false;
  }
  // Addressed dumps never enter the native edit-buffer path, even on
  // timeout, mode changes, unsolicited dumps or wrong addresses.
  if(!storedPatchRead||nowMs()>=storedPatchRead->deadline||!matchesStoredReply(raw,storedPatchRead->slot)){
   append("RX unmatched stored patch dump ignored | "+juce::String::toHexString(raw.data(),32,1).toUpperCase()+
    " | "+juce::String(int(raw.size()))+" bytes");return true;
  }
  if(!storedReadCurrent(*storedPatchRead)){finishStoredRead("Read cancelled: graph or connection changed.");return true;}
  auto next=appendStoredReply(processor.readMultiBackup(),raw,storedPatchRead->slot);
  if(!next){finishStoredRead("Stored patch archive conflict or limit. Existing backup retained.");return true;}
  const auto pending=std::move(*storedPatchRead);storedPatchRead.reset();
  storedReadAfter=nowMs()+400;storedReadLastSlot.reset();storedReadMessage.clear();
  if(!graphBackupReady()||!processor.replaceGraphBackup(std::move(*next),pending.epoch,pending.expected)){
   storedReadLastSlot=pending.slot;storedReadLastEpoch=pending.epoch;
   storedReadMessage="Project changed during patch read. Existing backup retained.";
   append(juce::String(storedReadMessage));dependencyWindow->refreshSoundReadiness();return true;
  }
  append("RX stored patch | "+juce::String(slotName(pending.slot))+" | "+juce::String(patchName(raw)).trim()+" | exact address and checksum verified; local archive only");
  multiPanel.setBackup(processor.readMultiBackup());
  if(showMulti)refreshMulti();
  nextGraphRefresh=0;refreshGraphSnapshot(true);updateGraphRead();
  return true;
 }
 bool graphBackupReady(){
  return showGraphWorkspace&&!showLibrary&&!showSamples&&dependencyWindow&&!dependencyWindow->hasDraft()&&
   !libraryBusy()&&!graphSoundDrag&&!graphPerformanceDrag&&!graphTrackDrag&&!pendingGraphPerformanceHistory&&!pendingGraphTrackHistory;
 }
 void graphBackupMessage(juce::String message,bool error=false){
  append("Patch backup | "+message);
  juce::AlertWindow::showMessageBoxAsync(error?juce::MessageBoxIconType::WarningIcon:juce::MessageBoxIconType::InfoIcon,
    "Graph patch backup",message);
 }
 bool applyGraphBackup(sy85::multi::Bytes bytes,uint64_t epoch,const juce::MemoryBlock& expected){
  if(!graphBackupReady()||!processor.replaceGraphBackup(std::move(bytes),epoch,expected)){
   graphBackupMessage("The project, connection or editing context changed. No backup replaced. Please try again.",true);return false;
  }
  multiPanel.setBackup(processor.readMultiBackup());
  if(showMulti)refreshMulti();
  nextGraphRefresh=0;refreshGraphSnapshot(true);
  return true;
 }
 void showGraphBackup(juce::Component& anchor){
  using namespace sy85::multi::dependencies;
  if(!graphBackupReady()){graphBackupMessage("Finish the current edit, transfer or draft before managing a project backup.",true);return;}
  const auto backup=processor.readMultiBackup();
  juce::MemoryBlock expected;processor.getStateInformation(expected);const auto epoch=processor.midiEpoch();
  auto handle=[safe=juce::Component::SafePointer<Editor>(this),expected,epoch,backup](int choice){
    if(!safe||choice==0)return;
    if(choice==1){
     if(!safe->graphBackupReady())return;
     safe->chooser=std::make_unique<juce::FileChooser>("Attach your memory-addressed SY85 patch backup",juce::File{},"*.syx");
     safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,expected,epoch](const auto& fc){
      if(!safe||fc.getResult()==juce::File{})return;
      auto file=fc.getResult();juce::MemoryBlock data;
      if(file.getSize()<=0||file.getSize()>int64_t(maxArchiveBytes)||!file.loadFileAsData(data)){
       safe->graphBackupMessage("Invalid or oversized backup (maximum 512 KiB). Nothing changed.",true);return;
      }
      auto imported=importBackup({static_cast<const uint8_t*>(data.getData()),data.getSize()});
      if(!imported){safe->graphBackupMessage("Not a valid SY85 SYNTH ALL or memory-addressed VC/DR/PF backup. Edit-buffer, Song and unsupported frames are not accepted. Nothing changed.",true);return;}
      auto stats=sy85::studio::patchBackupSummary(imported->archive);
      if(!stats||!safe->applyGraphBackup(std::move(imported->archive),epoch,expected))return;
      safe->graphBackupMessage("Attached "+juce::String(int(stats->records))+" patch records ("+juce::String(int(stats->slots))+
       " addresses; "+juce::String(int(stats->ambiguous))+" ambiguous). The hierarchy now uses the archived candidates where unique. No MIDI sent. Save your project to retain the backup.");
     });
    }else if(choice==2&&!backup.empty()){
     safe->chooser=std::make_unique<juce::FileChooser>("Export attached SY85 patch backup",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SY85-patch-backup.syx"),"*.syx");
     safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,backup](const auto& fc){
      if(!safe||fc.getResult()==juce::File{})return;auto file=fc.getResult().withFileExtension(".syx");
      const bool ok=file.replaceWithData(backup.data(),backup.size());safe->graphBackupMessage(ok?"Backup exported. No MIDI sent.":"Backup export failed.",!ok);
     });
    }else if(choice==3&&!backup.empty()){
     if(safe->applyGraphBackup({},epoch,expected))safe->graphBackupMessage("Removed the embedded patch backup. Current settings and hardware are unchanged.");
    }
   };
  if(backup.empty()){handle(1);return;}
  juce::PopupMenu menu;
  menu.addItem(1,"Replace project patch backup (.syx)");
  menu.addItem(2,"Export attached patch backup (.syx)");
  menu.addItem(3,"Remove attached backup (local only)");
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),std::move(handle));
 }
 void showMultiDependencies(){
  if(!showMulti||libraryBusy())return;
  using namespace sy85::multi;
  const auto backup=processor.readMultiBackup();const auto mu=processor.readMulti().raw;
  juce::PopupMenu menu;
  menu.addItem(1,"Import SYNTH ALL / patch backup (.syx)");
  menu.addItem(2,"Export dependency report (.txt)",valid(mu));
  menu.addItem(3,"Export embedded patch backup (.syx)",!backup.empty());
  menu.addItem(4,"Remove embedded backup from project",!backup.empty());
  menu.addItem(5,"Asset workspace (offline)",valid(mu));
  auto epoch=processor.midiEpoch();
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&multiPanel),
   [safe=juce::Component::SafePointer<Editor>(this),epoch](int choice){
    if(!safe||!safe->showMulti||safe->libraryBusy()||safe->processor.midiEpoch()!=epoch)return;
    if(choice==1){
     safe->chooser=std::make_unique<juce::FileChooser>("Import memory-addressed Voice/Drum/Performance SYX backup",juce::File{},"*.syx");
     safe->chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,epoch](const auto& fc){
      if(!safe||!safe->showMulti||safe->libraryBusy()||safe->processor.midiEpoch()!=epoch||fc.getResult()==juce::File{})return;
      const auto f=fc.getResult();juce::MemoryBlock data;
      if(f.getSize()<=0||f.getSize()>int64_t(dependencies::maxArchiveBytes)||!f.loadFileAsData(data)){
       safe->multiPanel.notify("Invalid backup file or exceeds 512 KiB");return;
      }
      const auto* p=static_cast<const uint8_t*>(data.getData());auto imported=dependencies::importBackup({p,data.getSize()});
      if(!imported||!safe->processor.replaceMultiBackup(std::move(imported->archive),epoch)){
       safe->multiPanel.notify("Backup rejected | Requires valid SYNTH ALL or addressed VC/DR/PF");return;
      }
      safe->multiPanel.setBackup(safe->processor.readMultiBackup());safe->refreshMulti();
      safe->multiPanel.notify("Embedded "+juce::String(int(imported->records))+" backup records | Save DAW project; review Dependencies");
      safe->append("Multi backup attached locally (no MIDI transmitted) | System frames skipped: "+juce::String(int(imported->systemSkipped)));
     });
    }else if(choice==2){
     auto report=dependencies::report(safe->processor.readMulti().raw,safe->processor.readMultiBackup());
     safe->multiPanel.notify("Backup references "+juce::String(report.covered)+"/"+juce::String(report.references)+" | Missing/ambiguous "+juce::String(report.missing+report.ambiguous)+" | See report");
     safe->chooser=std::make_unique<juce::FileChooser>("Export Multi dependency report",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MultiDependencies.txt"),"*.txt");
     safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,report](const auto& fc){
      if(!safe||fc.getResult()==juce::File{})return;auto f=fc.getResult().withFileExtension(".txt");
      safe->append(f.replaceWithText(juce::String(report.text))?"Dependency report saved":"Dependency report export failed");
     });
    }else if(choice==3){
     auto snapshot=safe->processor.readMultiBackup();if(snapshot.empty())return;
     safe->chooser=std::make_unique<juce::FileChooser>("Export embedded backup",juce::File{},"*.syx");
     safe->chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,snapshot](const auto& fc){
      if(!safe||fc.getResult()==juce::File{})return;auto f=fc.getResult().withFileExtension(".syx");
      safe->append(f.replaceWithData(snapshot.data(),snapshot.size())?"Embedded backup exported":"Backup export failed");
     });
    }else if(choice==5){safe->openDependencyTree();
    }else if(choice==4&&safe->processor.replaceMultiBackup({},epoch)){safe->multiPanel.setBackup({});safe->refreshMulti();safe->multiPanel.notify("Embedded backup removed locally");}
   });
 }
 void requestPerformance(bool verifyOnly=false){
  if(fxMaskUncertain&&!verifyOnly&&!slotRead){performancePanel.notify("Masked hardware levels uncertain | Verify format then Send, or reselect patch");return;}
  if(libraryBusy()||!hasInput()||!hasOutput()){performancePanel.notify("MIDI connection and no active transfer required");return;}
  if(!slotRead&&!verifyOnly&&!slotUnconfirmed)hardwareBrowser.clearSelection();
  ++graphPerformanceGeneration;performanceProbe=verifyOnly;
  processor.resetPerformanceProof();processor.disarmAutomation(true);processor.stopAudition();dirty=false;
  if(!hardwareRead){if(bridgeMode())processor.bridgeConnection().discardReceived();
  {juce::ScopedLock guard(lock);received.clear();}}
  auto b=sy85::pf::request();if(sendMidi(juce::MidiMessage(b.data(),int(b.size())))){performanceDeadline=nowMs()+2500;append("TX Performance edit-buffer request");}
  refreshPerformance();
 }
 void transmitPerformance(bool retainMonitor=false){
  if((retainMonitor?editBusy():libraryBusy())||!hasOutput())return;
  auto p=processor.readPerformance();if(!p.confirmed||!sy85::pf::layout(p.raw)){append("Receive matching hardware Performance before sending");return;}
  bool sent=false;
  try{
   auto b=sy85::pf::editBuffer(retainMonitor?sy85::monitoredPerformance(p.raw,monitor):p.raw);
   processor.withPatchAuthority(seenMidiEpoch,true,[&]{
    if(processor.readPerformance().raw!=p.raw)return;
    processor.disarmPerformanceLive();
    sent=sendMidi(juce::MidiMessage(b.data(),int(b.size())));
    if(sent)processor.armPerformanceLive(p.raw,hasInput()&&hasOutput());
   });
   if(sent){fxMaskUncertain=false;append("TX Performance edit buffer queued");scheduleExit(sy85::RemoteExitSequence::Trigger::performanceSent);refreshPerformance();performancePanel.notify("Performance edit buffer queued | Check the synth in Performance mode");}
   else if(monitor.active())lostMonitor();
  }catch(const std::exception& e){append(e.what());if(monitor.active())lostMonitor();}
 }
 bool stageLibraryPerformance(std::span<const uint8_t> raw){
  if(libraryBusy()||!sy85::pf::layout(raw))return false;
  processor.disarmPerformanceLive();processor.disarmAutomation(true);processor.stopAudition();processor.bridgeConnection().clearCommands();processor.bridgeConnection().discardReceived();processor.clearSysEx();
  {juce::ScopedLock guard(lock);received.clear();}
  if(!processor.rememberPerformance(raw))return false;history.clear();processor.forgetSlot(true);
  slotUnconfirmed=false;setPerformanceView(true);append("Library Performance staged locally; explicit Send required");return true;
 }
 void capturePerformanceToLibrary(){
  if(libraryBusy())return;auto p=processor.readPerformance();if(!sy85::pf::validRaw(p.raw))return;
  try{auto& c=processor.library();size_t n=0;for(;n<c.banks().size();++n)if(c.banks()[n].name=="Performances")break;if(n==c.banks().size())n=c.create("Performances");c.add(n,p.raw);librarian.refreshFromModel();performancePanel.notify("Captured in Performances bank | Save library to keep");}catch(const std::exception& e){performancePanel.notify(e.what());}
 }
 void showHardwareBrowser(){
  startPanelTrace();
  const auto previousLeft=sy85::ui::contentColumns(processor.workspace).left();
  showSlots=true;sy85::ui::permanentBrowser(processor.workspace);patchesButton.setVisible(false);
  fitWings(previousLeft);
 }
 void showLibrarian(bool visible){
  if(showMulti&&visible)return;
  if(visible&&showSamples)showSamplePage(false);
  showLibrary=visible;libraryButton.setToggleState(visible,juce::dontSendNotification);librarian.setVisible(visible);
  if(visible){envelope.cancelDrag();refreshLibrary();}
  resizeForPanels();
 }
 bool stageLibraryVoice(std::span<const uint8_t> raw){
  if(sy85::pf::layout(raw))return stageLibraryPerformance(raw);
  if(libraryBusy()||!sy85::validSessionVoice(raw)||raw[2]>=16)return false;
  processor.resetPerformanceProof();if(showPerformance)setPerformanceView(false);
  dirty=false;processor.disarmAutomation(true);envelope.cancelDrag();processor.stopAudition();
  processor.bridgeConnection().clearCommands();processor.bridgeConnection().discardReceived();processor.clearSysEx();
  {juce::ScopedLock guard(lock);received.clear();}
  history.clear();slotUnconfirmed=false;processor.forgetSlot(false);processor.rememberVoice(juce::MemoryBlock(raw.data(),raw.size()),false);pullVoice();originalVoice=voice;latest=voice;
  send.setEnabled(hasOutput());save.setEnabled(true);compare.setEnabled(true);cutoff.setEnabled(true);loadParameter();refreshWaveBrowser();refreshLibrary();
  append("Library voice staged locally; explicit Send required");return true;
 }
 bool stageGraphWave(sy85::studio::SoundEditTicket ticket,const sy85::studio::Bytes& expected,int n){
  if(graphSoundDrag||graphPerformanceDrag||graphTrackDrag||!dependencyWindow||dependencyWindow->hasDraft())return false;
  collectGraphSoundInput();bool applied=false;
  try{
   processor.withPatchAuthority(ticket.epoch,false,[&]{
    if(!sy85::studio::soundEditTicketMatches(graphSoundBinding(expected),ticket))return;
    applied=processor.stagePresetWave(n,ticket.generation);
   });
   if(applied){
    // Same deliberately local staging path as the legacy waveform browser.
    history.clear();dirty=false;envelope.cancelDrag();processor.stopAudition();pullVoice();latest=voice;loadParameter();
    append("Graph: preset waveform staged locally. Use Tools > Advanced > Hardware recovery > Send to Edit Buffer to apply.");
    refreshGraphSnapshot(true);
   }
  }catch(const std::exception& e){append(e.what());}
  return applied;
 }
 void refreshWaveBrowser(){if(showWaves)waveBrowser.setVoice({static_cast<const uint8_t*>(voice.getData()),voice.getSize()},libraryBusy()||slotUnconfirmed,processor.hardwareLive());}
 void stageWave(int n){
  history.clear();
  if(libraryBusy()||slotUnconfirmed)return;
  try{
   // Refuse if a host recall replaced the voice since the displayed snapshot.
   if(!processor.stagePresetWave(n,seenPatchGeneration)){restoreSession();refreshWaveBrowser();return;}
   dirty=false;envelope.cancelDrag();processor.stopAudition();pullVoice();latest=voice;
   loadParameter();refreshWaveBrowser();
   append("Preset waveform "+juce::String(n)+" staged locally; Send to Edit Buffer to apply");
  }catch(const std::exception& e){append(e.what());refreshWaveBrowser();}
 }
 void requestCurrentVoice(){
  if(!slotRead&&!slotUnconfirmed)hardwareBrowser.clearSelection();
  processor.resetPerformanceProof();if(sdsActive())return;dirty=false;envelope.cancelDrag();processor.stopAudition();processor.disarmAutomation(true);cancelExit();dirty=false;
  if(!hardwareRead&&bridgeMode())processor.bridgeConnection().discardReceived();
  if(!hasInput()||!hasOutput()){append("MIDI not connected. Check MIDI diagnostics.");return;}
  slotUnconfirmed=true;loadParameter();save.setEnabled(false);send.setEnabled(false);
  if(!hardwareRead){juce::ScopedLock guard(lock);received.clear();}
  auto b=sy85::requestVoice();if(sendMidi(juce::MidiMessage(b.data(),int(b.size())))){voiceDeadline=nowMs()+2000;append("TX edit buffer request (device 1)");}
 }
 std::optional<uint64_t> beginEffectAutoApply(const sy85::pf::Bytes& expected,bool performance){
  if(showMulti||showPerformance!=performance||libraryBusy()||slotUnconfirmed||processor.isNative()||!hasInput()||!hasOutput()
     ||seenMidiEpoch!=processor.midiEpoch()||processor.hasOutgoingMidi()||processor.bridgeConnection().hasPendingUiCommands())return {};
  if(performance){if(!authorised()||processor.readPerformance().raw!=expected)return {};}
  else{
   if(!processor.hardwareLive()||dirty||!effectsVisible())return {};
   juce::MemoryBlock current;processor.readVoice(current);
   if(current.getSize()!=expected.size()||!std::equal(expected.begin(),expected.end(),static_cast<const uint8_t*>(current.getData())))return {};
  }
  return seenMidiEpoch;
 }
 void applyEffectGesture(const sy85::pf::Bytes& expected,uint64_t epoch,bool performance){
  if(showMulti||showPerformance!=performance||libraryBusy()||slotUnconfirmed||processor.isNative()||!hasInput()||!hasOutput()
     ||epoch!=seenMidiEpoch||processor.bridgeConnection().hasPendingUiCommands()||processor.hasOutgoingMidi())return;
  // A full edit buffer is the only hardware-tested FX writer. Do not
  // broaden the individual parameter TX allowlist. No store, no offline recall.
  processor.withPatchAuthority(epoch,performance,[&]{
   if(performance){
    auto p=processor.readPerformance();if(!p.confirmed||p.raw!=expected)return;
    transmitPerformance();
   }else{
    if(!effectsVisible())return;
    juce::MemoryBlock current;processor.readVoice(current);
    if(current.getSize()!=expected.size()||!std::equal(expected.begin(),expected.end(),static_cast<const uint8_t*>(current.getData())))return;
    transmit();
   }
   fxBulkUntil=nowMs()+300;append("FX auto apply | Edit-buffer request on release");
  });
 }
 bool chooseEffectCommand(const sy85::pf::Bytes& packet,bool performance,juce::String description){
  if(editBusy()||slotUnconfirmed||showMulti||showPerformance!=performance||!hasInput()||!hasOutput()||processor.isNative())return false;
  voiceEffects.cancelAutoApply();performancePanel.cancelEffectAutoApply();
  if(packet.empty()||(performance?!processor.readPerformance().live:!processor.hardwareLive()))return false;
  if(!sy85::fx::isTypePacket(packet)&&!sy85::fx::isRoutingPacket(packet))return false;
  if(monitor.active()&&(!performance||!authorised())){append("Wait for mixer edits to settle before changing FX");return false;}
  history.clear();
  auto base=processor.readPerformance().raw;
  auto held=monitor;
  stopDirectPreview();processor.releaseTestNote();
  bool sent=false;
  processor.withPatchAuthority(seenMidiEpoch,performance,[&]{
   if(performance&&processor.readPerformance().raw!=base)return;
   dirty=false;processor.disarmAutomation(true);processor.disarmPerformanceLive();processor.resetPerformanceProof();
   sent=sendMidi(juce::MidiMessage(packet.data(),int(packet.size())));
  });
  if(!sent){if(held.active())lostMonitor();append("FX command failed | Receive current patch before retry");slotUnconfirmed=true;return false;}
  // Keep the synth's current mask in place. Pause the ordinary monitor
  // authority check during readback, then only accept a matching masked
  // buffer; restore the logical base volumes before adopting it.
  if(held.active()){fxMonitor=FxMonitorTransaction{std::move(base),held,seenMidiEpoch,packet[7],packet[9]};monitor={};}
  if(performance)performancePanel.invalidateEffectCapture();else voiceEffects.invalidateCapture();
  slotUnconfirmed=true;slotRead=false;slotReadDue=nowMs()+350;if(!performance)loadParameter();else refreshPerformance();
  append(description+" | Requesting fresh edit buffer");refreshLibrary();return true;
 }
 bool chooseEffectType(int unit,int algorithm,bool performance){
  return chooseEffectCommand(sy85::fx::typePacket(performance,unit,algorithm),performance,"FX algorithm selected");
 }
 bool chooseEffectRouting(int routing,bool performance){
  return chooseEffectCommand(sy85::fx::routingPacket(performance,routing),performance,"FX routing selected");
 }
 bool browseHardwareProgram(sy85::ProgramSelect p){
  if(!showPerformance||!monitor.active())return selectHardwareProgram(p,true);
  if(!p.performance||!p.valid()||editBusy()||!authorised()||processor.isNative())return false;
  const auto epoch=processor.midiEpoch();browseBase=processor.readPerformance().raw;
  bool restored=false;
  processor.withPatchAuthority(epoch,true,[&]{
   if(processor.readPerformance().raw==browseBase&&authorised())restored=setMonitor(0,3);
  });
  if(!restored){browseBase.clear();append("Cannot safely clear M/S | Retry after mixer settles");return false;}
  if(!deferredBrowse.start(p,epoch,nowMs())){browseBase.clear();return false;}
  append("Restoring temporary mixer levels before Performance selection");
  refreshPerformance();refreshLibrary();return true;
 }
 void tickDeferredBrowse(){
  if(!deferredBrowse.active())return;
  const auto epoch=processor.midiEpoch();
  const bool authority=showPerformance&&!showMulti&&!slotUnconfirmed&&!monitor.active()&&authorised()&&processor.readPerformance().raw==browseBase;
  const auto result=deferredBrowse.poll(epoch,nowMs(),authority,!processor.bridgeConnection().hasPendingUiCommands()&&!processor.hasOutgoingMidi());
  if(result==sy85::DeferredBrowse::Result::cancelled){
   browseBase.clear();processor.resetPerformanceProof();fxMaskUncertain=true;
   hardwareBrowser.setMessage("Selection cancelled | Verify synth levels before editing");
   append("Deferred Performance selection cancelled | No program change sent");return;
  }
  if(result!=sy85::DeferredBrowse::Result::ready)return;
  auto p=deferredBrowse.take();browseBase.clear();
  // Hold the same host/connection authority across queue clearing and selection.
  if(p&&!processor.withPatchAuthority(epoch,true,[&]{
   if(selectHardwareProgram(*p,true))hardwareBrowser.followSelection(*p);
  }))append("Deferred Performance selection cancelled | Host state changed");
 }
 bool selectHardwareProgram(sy85::ProgramSelect p,bool preview=false){
  browserPreview.cancel();stopDirectPreview();processor.releaseTestNote();
  if(showMulti||libraryBusy()||!p.valid()||!hasInput()||!hasOutput())return false;
  history.clear();voiceEffects.resetCapture();performancePanel.resetEffectCapture();
  dirty=false;envelope.cancelDrag();processor.disarmAutomation(true);processor.resetPerformanceProof();processor.stopAudition();
  slotUnconfirmed=true;loadParameter();save.setEnabled(false);send.setEnabled(false);
  processor.bridgeConnection().clearCommands();processor.clearSysEx();{juce::ScopedLock guard(lock);received.clear();}
  bool sent=false;
  if(bridgeReady())sent=processor.bridgeConnection().selectProgram(p);
  else if(processor.managedMidi())sent=processor.queueProgram(p);
  else if(output){for(auto& m:sy85::programMessages(p))output->sendMessageNow(juce::MidiMessage(m.data(),int(m.size())));sent=true;}
  if(!sent){hardwareBrowser.setMessage("Unable to queue program selection");return false;}
  slots.begin(p,processor.midiEpoch());hardwareFollow.expectEcho(p,nowMs());slotRead=true;slotReadDue=nowMs()+350;setPerformanceView(p.performance);
  if(preview&&automaticPreview&&graphIsVisible())browserPreview.begin(p,processor.midiEpoch(),nowMs());
  append("TX internal program selection | auto receive queued");
  refreshLibrary();return true;
 }
 void tickBrowserPreview(){
  if(!browserPreview.target)return;
  const auto target=*browserPreview.target;const auto epoch=processor.midiEpoch();
  bool current=automaticPreview&&graphIsVisible()&&dependencyWindow&&dependencyWindow->followingHardware()&&!showMulti&&
    target.performance==showPerformance&&target.channel==hardwareBrowser.receiveChannel()&&hasInput()&&hasOutput()&&
    !processor.isNative()&&(browserPreview.confirmed?
     slots.last[target.performance]&&sy85::ProgramPreview::same(*slots.last[target.performance],target)&&!slots.pending&&!slotUnconfirmed:
     slots.pending&&sy85::ProgramPreview::same(*slots.pending,target));
  bool ready=false;int note=60,vel=90;
  if(current&&browserPreview.confirmed){
   if(target.performance){
    auto p=processor.readPerformance();current=p.raw==cleanPerformance;ready=current&&graphPerformanceReady();
    if(ready){
     using F=sy85::pf::Field;
     ready=false;for(int l=0;l<4;++l)if(sy85::pf::value(p.raw,l,F::enabled)){
      note=std::clamp(note,sy85::pf::value(p.raw,l,F::noteLow),sy85::pf::value(p.raw,l,F::noteHigh));
      vel=std::clamp(vel,sy85::pf::value(p.raw,l,F::velLow),sy85::pf::value(p.raw,l,F::velHigh));ready=true;break;
     }
    }
   }else{
    juce::MemoryBlock currentVoice;processor.readVoice(currentVoice);current=currentVoice==cleanVoice;ready=current&&graphSoundReady();
   }
  }
  if(auto p=browserPreview.take(epoch,nowMs(),current,ready))playAudition(p->channel,note,vel);
 }
 void followHardwareSelection(const sy85::HardwareSelection& event){
  if(voiceDeadline||performanceDeadline)readQuarantineUntil=std::max({readQuarantineUntil,voiceDeadline?voiceDeadline+100:0,performanceDeadline?performanceDeadline+100:0});
  forgetMonitor();voiceEffects.resetCapture();performancePanel.resetEffectCapture();const auto due=sy85::followReadDue(nowMs(),std::max(slotReadDue,readQuarantineUntil),voiceDeadline,performanceDeadline);
  dirty=false;envelope.cancelDrag();processor.disarmAutomation(true);processor.resetPerformanceProof();
  slotUnconfirmed=true;voiceDeadline=performanceDeadline=0;cancelPatchLoad();
  if(showPerformance)refreshPerformance();else loadParameter();
  if(sdsActive()){append("Hardware selection during SDS | Patch editing suspended");return;}
  processor.bridgeConnection().discardCommands();processor.clearOutgoingMidi();cancelExit();
  if(event.program){
   juce::MemoryBlock current;processor.readVoice(current);
   const bool edited=event.program->performance?
    (!processor.readPerformance().raw.empty()&&processor.readPerformance().raw!=cleanPerformance):
    (current.getSize()!=0&&current!=cleanVoice);
   if(edited&&event.program->performance!=showPerformance){
    slotUnconfirmed=false;hardwareBrowser.clearSelection();hardwareBrowser.setMessage("Local edits retained | Receive to replace");return;
   }
  }
  if(!event.program||!followSynth.getToggleState()||processor.isNative()||!hasInput()||!hasOutput()){
   hardwareBrowser.setMessage("Hardware changed | Receive current patch to resync");
   append(event.program?"Hardware selection | Auto follow unavailable or disabled":"Hardware selection outside supported internal Voice/Performance slots | Live editing suspended");
   return;
  }
  const auto p=*event.program;
  slots.begin(p,processor.midiEpoch());hardwareRead=true;slotRead=true;slotReadDue=due;
  if(showPerformance!=p.performance)setPerformanceView(p.performance);
  hardwareBrowser.followSelection(p);
  append(juce::String("RX hardware selection | ")+juce::String(p.performance?sy85::ui::performanceBankLabel(p.bank):sy85::ui::voiceBankLabel(p.bank))+"/"+juce::String(int(p.slot)+1)+" | Readback queued");
 }
 bool loadLibraryPatch(std::span<const uint8_t> raw){
  if(!stageLibraryVoice(raw))return false;
  slotUnconfirmed=false;
  if(!hasOutput()||!hasInput()){append("Patch loaded offline; no hardware connection");return true;}
  if(sy85::pf::layout(raw)){
   if(processor.readPerformance().confirmed)transmitPerformance();
   else {requestPerformance(true);pendingPfLoad=performanceDeadline!=0;if(pendingPfLoad)performancePanel.notify("Loading patch | Checking hardware Performance format");}
  }else transmit();
  return true;
 }
 void transmit(){processor.resetPerformanceProof();dirty=false;envelope.cancelDrag();processor.stopAudition();cancelExit();voiceDeadline=0;dirty=false;processor.disarmAutomation(true);pullVoice(); if(!hasOutput()||voice.getSize()!=239)return; try{auto b=sy85::editVoice({static_cast<const uint8_t*>(voice.getData()),voice.getSize()},static_cast<const uint8_t*>(voice.getData())[211]);if(sendMidi(juce::MidiMessage(b.data(),(int)b.size()))){processor.markHardwareReady(hasOutput());scheduleExit(sy85::RemoteExitSequence::Trigger::voiceSent);append("TX voice edit buffer queued; selected value "+juce::String((int)cutoff.getValue()));}}catch(const std::exception& e){append(e.what());}}
 void timerCallback() override {
  if(graphSession.active()){tickGraphSession();return;}
  if(workspaceAudition.active()){tickWorkspaceAudition();return;}
  tickStoredRead();
  refreshGraphSnapshot();updateGraphRead();tickAutoStoredRead();
  finishPanelTrace();
  updateStandaloneTitle();
  #if JUCE_WINDOWS
  prepareStandaloneWindow();
  centreStandaloneAtLaunch();
  syncDetachedWings(false);
  #endif
  if(seenMidiEpoch!=processor.midiEpoch()){processor.clearKeys();multiPanel.clearActivity();processor.takeMultiActivity();forgetMonitor();slots={};readMixer.clear();monitorEchoes.clear();hardwareBrowser.clearSelection();if(showMulti)disconnectMulti();seenMidiEpoch=processor.midiEpoch();songCatalog.clear();hardwareBrowser.setSongNames(songCatalog.entries());cancelPatchLoad();voiceDeadline=performanceDeadline=0;hardwareFollow.reset();if(!processor.recallBusy()&&!processor.multiRecallOwned())processor.bridgeConnection().discardReceived();{juce::ScopedLock guard(lock);received.clear();pending.clear();}exitSequence.disconnected();}
  if(routing.getSelectedId()!=static_cast<int>(processor.getRouting())+1){if(showMulti)disconnectMulti();
   songCatalog.clear();hardwareBrowser.setSongNames(songCatalog.entries());exitSequence.disconnected();routing.setSelectedId(static_cast<int>(processor.getRouting())+1,juce::dontSendNotification);scan();
  }
  auto perfState=processor.readPerformance();if(perfState.recallGeneration!=seenPerformanceRecall){slots={};cleanVoice.reset();cleanPerformance.clear();hardwareBrowser.clearSelection();if(showMulti){disconnectMulti();readMixer.clear();multiPanel.setBackup(processor.readMultiBackup());auto recalled=processor.readMulti();if(sy85::multi::valid(recalled.raw))multiPanel.selectSong(recalled.raw[31]);}seenPerformanceRecall=perfState.recallGeneration;performanceDeadline=0;cancelPatchLoad();slotUnconfirmed=false;cancelExit();}auto muState=processor.readMulti();if(muState.active!=showMulti){if(muState.active)setMultiView(false);else setPerformanceView(perfState.active,false);}
  if(!showMulti&&perfState.active!=showPerformance){performanceDeadline=0;cancelPatchLoad();cancelExit();setPerformanceView(perfState.active,false);}
  restoreSession();
  pollBridge();
  for(const auto& line:processor.takeRecallTrace())append(line);
  const auto [recallRevision,recallResult,wasRestore]=processor.recallStatus();
  if(recallRevision!=seenRecallRevision){
   seenRecallRevision=recallRevision;
   using R=sy85::ProjectRecall::Result;
   if(!showMulti&&recallResult!=R::none){
    slotUnconfirmed=false;
    const auto message=recallResult==R::pending?"Verifying saved patch | Please wait":
       recallResult==R::verified?(processor.patchLive()?"Verified edit buffer | Live editing":"Previously verified | Local patch retained"):
       recallResult==R::mismatch?"Hardware differs | Local patch retained":
       "Patch synchronisation incomplete | Local patch retained";
    append(message);hardwareBrowser.setMessage(message);
    if(recallResult==R::verified&&wasRestore&&processor.patchLive()){auto ref=processor.recalledSlots()[showPerformance];if(ref){slots.last[showPerformance]=ref;hardwareBrowser.followSelection(*ref);}}
    if(!showPerformance&&!showMulti)loadParameter();else if(showPerformance)refreshPerformance();
   }
  }
  tickMonitor();tickInfo();
  if(showPerformance){
   auto keys=processor.keyDisplay();performancePanel.updateKeys(keys.keys,keys.events);
   if(dependencyWindow&&graphIsVisible())dependencyWindow->updateKeys(keys.keys,keys.events);
  }
  const auto activity=processor.takeMultiActivity();
  const auto trace=processor.takePreviewTrace(); // Audio-block output, not a hardware acknowledgement.
  for(int ch=1;ch<=16;++ch){
   const auto bit=sy85::midiActivityBit(ch);
   if(trace&bit)append("TX Multi preview MIDI out Note on | Ch "+juce::String(ch)+" | "+juce::String::toHexString(0x90+ch-1).toUpperCase()+" 3C 5A");
   if(trace&(bit<<16))append("TX Multi preview MIDI out Note off | Ch "+juce::String(ch)+" | "+juce::String::toHexString(0x80+ch-1).toUpperCase()+" 3C 00");
  }
  if(showMulti){
   using MR=sy85::multi::ProjectRestore::Result;
   const auto [revision,result,proof]=processor.multiRecallStatus();
   if(revision!=seenMultiRecallRevision){
    seenMultiRecallRevision=revision;++graphTrackGeneration;graphTrackDrag.reset();pendingGraphTrackHistory.reset();if(result!=MR::none){autoSongScanPending=false;autoMultiSyncPending=false;}
    if(result==MR::pending){multiLive.reset();multiPanel.clearConfirmation();multiPanel.notify("Restoring saved Song | Please wait");hardwareBrowser.setMessage("Restoring saved Song and mixer");}
    else if(result==MR::verified&&proof){
     if(auto raw=processor.takeMultiRecallProof()){
      multiEpoch=processor.midiEpoch();multiSong=(*raw)[31];readMixer=*raw;
      multiPanel.selectSong(multiSong);multiPanel.confirmReadback();multiLive.arm(*raw);
      songCatalog.capture(*raw);hardwareBrowser.setSongNames(songCatalog.entries());
      hardwareBrowser.setMessage("Restored Song "+juce::String(multiSong+1)+" | Hardware matched");
      multiPanel.notify("Live | Project Song and mixer verified; keep synth stopped and on this Song");
      autoSongScanPending=!songCatalog.complete();
     }else {multiPanel.notify("Hardware verification expired | Local mixer retained");}
    }else if(result!=MR::none){multiLive.reset();multiPanel.clearConfirmation();multiPanel.notify("Multi recall incomplete | Local mixer retained; select Song and receive or apply");hardwareBrowser.setMessage("Local mixer retained | See MIDI diagnostics before applying");}
   }
   if(processor.multiRecallOwned()){
    {juce::ScopedLock guard(lock);received.clear();pending.clear();}
    refreshMulti();patchStatus.setText("Restoring saved Multi...",juce::dontSendNotification);return;
   }
   multiPanel.updateActivity(activity,nowMs());
   if(processor.managedMidi()){juce::MidiBuffer incoming;processor.drainSysEx(incoming);for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());}
   juce::StringArray copy;juce::Array<juce::MidiMessage> frames;{juce::ScopedLock guard(lock);copy.swapWith(pending);frames.swapWith(received);}
   for(auto& s:copy)append(s);
   for(auto& m:frames){if(consumeInfo(m))continue;if(m.isSysEx()){const auto raw=std::span<const uint8_t>(m.getRawData(),size_t(m.getRawDataSize()));if(!consumeStoredPatchReply(raw))receiveMulti(raw);}else if(multiLive.active()||multiDeadline||songCatalog.active()||songModeSequence.busy()||pendingBrowseSong>=0||setupProbeDeadline){disconnectMulti();multiPanel.notify("External bank/program selection | Read cancelled; select matching Song and receive again");}}
   bridgeStatus.setText(hasInput()&&hasOutput()?"MIDI connected | Multi":"MIDI unavailable | Multi",juce::dontSendNotification);
   const bool draft=graphIsVisible()&&dependencyWindow->draftActive();
   patchStatus.setText(draft?(multiLive.active()?"Hardware Song "+juce::String(multiSong+1)+" | Project edits local":"Project editing | Hardware not verified"):multiLive.active()?"Live Multi editing":"Local Multi mixer",juce::dontSendNotification);
   patchStatus.setColour(juce::Label::textColourId,!draft&&multiLive.active()?StudioLook::ready():StudioLook::accent());
   tickSongOperations();tickMulti();serviceGraphSongSelection();tickNativeTrackPreview();tickProjectPreview();return;
  }
  if(processor.managedMidi())bridgeStatus.setText(processor.hardwareLive()?"Settings MIDI | Live editing":"MIDI via Audio/MIDI Settings",juce::dontSendNotification);
  if(processor.usesDirectPorts())bridgeStatus.setText(hasInput()&&hasOutput()?(processor.hardwareLive()?"Direct MIDI | Live editing":"Direct MIDI | Connected"):"Direct MIDI | Select ports in diagnostics",juce::dontSendNotification);
  bridgeStatus.setColour(juce::Label::textColourId,bridgeReady()||processor.hardwareLive()?StudioLook::ready():StudioLook::muted());
  if(showPerformance&&hasInput()&&hasOutput())bridgeStatus.setText(processor.readPerformance().live?"Connected | Performance live":"Connected | Performance local",juce::dontSendNotification);
  if(!showPerformance&&effectsVisible())refreshEffects();
  if(slotUnconfirmed&&hasInput()&&hasOutput())bridgeStatus.setText((slotReadDue||voiceDeadline||performanceDeadline)?"Loading patch | Syncing":"Patch not synced | Choose a patch",juce::dontSendNotification);
  updateModeStatus();if(!showPerformance&&slotUnconfirmed){lcd.setText((slotReadDue||voiceDeadline)?"SELECTING PATCH\nAwaiting actual SY85 voice":"PATCH NOT SYNCED\nSelect again or receive current voice",juce::dontSendNotification);save.setEnabled(false);}parameter.setEnabled(!showPerformance);cutoff.setEnabled(voiceControlsReady()&&selected>=0&&size_t(selected)<sy85::automationCount&&!sy85::isEffectType(sy85::parameters[selected]));
  request.setEnabled(hasInput()&&hasOutput()&&!libraryBusy());
  send.setEnabled(hasOutput()&&voice.getSize()==239&&!libraryBusy()&&!showPerformance&&!slotUnconfirmed);
  if(processor.managedMidi()){juce::MidiBuffer incoming;processor.drainSysEx(incoming);for(const auto meta:incoming)handleIncomingMidiMessage(nullptr,meta.getMessage());}
  juce::StringArray copy; juce::Array<juce::MidiMessage> frames;
  {juce::ScopedLock guard(lock);copy.swapWith(pending);frames.swapWith(received);}
  for(auto& s:copy) append(s);
  for(auto& m:frames){
   if(processor.recallBusy())continue;
   if(consumeInfo(m))continue;
   if(!m.isSysEx()){
    if(auto event=hardwareFollow.input({m.getRawData(),size_t(m.getRawDataSize())},uint8_t(hardwareBrowser.receiveChannel()),nowMs()))followHardwareSelection(*event);
    continue;
   }
   try {auto raw=m.getRawData();
    if(consumeStoredPatchReply({raw,size_t(m.getRawDataSize())}))continue;
    voiceEffects.cancelAutoApply();performancePanel.cancelEffectAutoApply();
    if(auto fxObservation=sy85::fx::observe({raw,size_t(m.getRawDataSize())})){
     const auto o=*fxObservation;
     append("RX FX"+juce::String(o.unit+1)+" parameter "+juce::String(o.parameter+1)+" | raw "+juce::String(o.rawValue)+" | "+juce::String::toHexString(raw,m.getRawDataSize(),1).toUpperCase());
     // A hardware effect edit has unknown packed bytes. Do not apply the
     // raw value to an assumed offset or keep a falsely live edit buffer.
     if(!slotUnconfirmed&&!voiceDeadline&&!performanceDeadline&&!sdsActive()){
      if(o.group==1&&showPerformance&&processor.readPerformance().live){
       if(monitor.active()||previewLayer>=0)lostMonitor();
       history.clear();performancePanel.invalidateEffectCapture();processor.disarmPerformanceLive();processor.resetPerformanceProof();append("FX state changed | Read synth to capture the updated buffer");
      }else if(o.group==2&&!showPerformance&&processor.hardwareLive()){
       history.clear();voiceEffects.invalidateCapture();dirty=false;processor.disarmAutomation(true);append("FX state changed | Read synth to capture the updated buffer");
      }
     }
     continue;
    }
    if(m.getRawDataSize()>=3 && raw[0]==240 && raw[1]==126){if(sds)sds->input(raw,(size_t)m.getRawDataSize(),nowMs());continue;} if(m.getRawDataSize()==11 && raw[0]==0xf0 && raw[1]==0x43 && raw[2]==0x10 && raw[3]==0x29 && raw[4]==2 && raw[5]==0 && raw[10]==0xf7 && raw[6]<128 && raw[7]<128 && raw[8]==0 && raw[9]<128){ int id=raw[6]*128+raw[7], value=raw[9]; if(showPerformance||slotUnconfirmed||voiceDeadline||performanceDeadline||sdsActive()||!processor.hardwareLive()){append("RX Voice parameter | No synced Voice");continue;} if((id==2||id==3)&&value<=90){history.clear();if(!libraryBusy()&&processor.hardwareLive()){processor.disarmAutomation(true);dirty=false;slotUnconfirmed=true;slotRead=false;hardwareRead=true;slotReadDue=nowMs()+350;append("Hardware FX algorithm changed | Receiving fresh voice");}continue;} append("RX parameter "+juce::String(id)+" = "+juce::String(value)); for(int i=0;i<(int)std::size(sy85::parameters);++i){auto& p=sy85::parameters[i]; if(p.number==id && value>=p.minimum && value<=p.maximum && voice.getSize()==239){processor.receiveHostParameter(i,value);pullVoice(); if(i==selected){dirty=false;loadParameter();} syncPanel(); break;}} continue;} if(sy85::pf::performanceParameter({raw,size_t(m.getRawDataSize())})){
     if(echo({raw,size_t(m.getRawDataSize())}))continue;if(previewLayer>=0){lostMonitor();continue;}
     if(monitor.active()&&m.getRawDataSize()==11&&raw[5]>=1&&raw[5]<=4&&raw[7]==2&&monitor.silent(raw[5]-1)){lostMonitor();continue;}
     if(!showPerformance||slotUnconfirmed||voiceDeadline||performanceDeadline||sdsActive()){append("RX Performance parameter | No synced Performance");continue;}
     if((sy85::fx::isTypePacket({raw,size_t(m.getRawDataSize())})||sy85::fx::isRoutingPacket({raw,size_t(m.getRawDataSize())}))&&!libraryBusy()&&processor.readPerformance().live){history.clear();processor.resetPerformanceProof();slotUnconfirmed=true;slotRead=false;hardwareRead=true;slotReadDue=nowMs()+350;append("Hardware FX topology changed | Receiving fresh Performance");continue;}
     if(processor.readPerformance().live){
      auto result=processor.receivePerformanceParameter({raw,size_t(m.getRawDataSize())});
      if(result==sy85::pf::LiveStream::Rx::accepted)append("RX Performance parameter | "+juce::String::toHexString(raw,m.getRawDataSize(),1).toUpperCase());
      if(result==sy85::pf::LiveStream::Rx::conflict){processor.resetPerformanceProof();append("Performance state changed on hardware | Receive Performance to resync | "+juce::String::toHexString(raw,m.getRawDataSize(),1).toUpperCase());}
     }else append("RX Performance parameter | No synced Performance");
     continue;
    }
    auto f=sy85::decode({m.getRawData(),static_cast<size_t>(m.getRawDataSize())}).at(0);
    if(showPerformance){
     if(f.kind=="PF"&&sy85::pf::validRaw({raw,size_t(m.getRawDataSize())})){
      bool matched=(!slotRead||(slots.pending&&slots.pending->performance&&slots.epoch==processor.midiEpoch()))&&performanceDeadline&&nowMs()<=performanceDeadline&&sy85::pf::capture({raw,size_t(m.getRawDataSize())});
      if(matched){const bool wasSlotRead=slotRead;performanceDeadline=0;slotUnconfirmed=false;
       if(fxMonitor){
        const bool ok=finishFxMonitor({raw,size_t(m.getRawDataSize())});
        if(ok&&!hardwareRead)scheduleExit(sy85::RemoteExitSequence::Trigger::performanceReceived);
        hardwareRead=false;refreshPerformance();performancePanel.finishEffectRead(ok);
        if(!ok)performancePanel.notify("FX readback mismatch | Logical patch retained");
        continue;
       }
       if(!hardwareRead)scheduleExit(sy85::RemoteExitSequence::Trigger::performanceReceived);hardwareRead=false;
       if(slotRead&&!sy85::pf::layout({raw,size_t(m.getRawDataSize())})){cancelPatchLoad();slotUnconfirmed=true;processor.resetPerformanceProof();hardwareBrowser.setMessage("Unsupported layout | Selection unconfirmed");continue;}
       if(slotRead&&sy85::pf::layout({raw,size_t(m.getRawDataSize())})&&slots.confirm(true,processor.midiEpoch())){fxMaskUncertain=false;processor.rememberSlot(*slots.last[1]);browserPreview.verify(*slots.last[1],processor.midiEpoch(),nowMs());cleanPerformance.assign(raw,raw+m.getRawDataSize());slotRead=false;hardwareBrowser.setMessage("Received actual Performance: "+juce::String(f.name).trim()+" | Factory names are reference only");}
       if(performanceProbe){bool verified=processor.confirmPerformanceFormat({raw,size_t(m.getRawDataSize())});
        if(!modeRestore.empty()){
         if(verified&&modeRestoreEpoch==processor.midiEpoch()&&processor.readPerformance().raw==modeRestore){pendingPfLoad=true;append("Project Performance preserved | Applying verified edit buffer after EXIT");}
         else{pendingPfLoad=false;modeRestore.clear();modeRestoreEpoch=0;append("Project Performance retained offline | Mode readback failed or local state changed");}
        }
        if(!verified)pendingPfLoad=false;append(verified?"Hardware Performance format verified; staged patch preserved":"Hardware Performance format differs; staged patch retained");refreshPerformance();performancePanel.notify(verified?"Hardware format verified | Staged patch retained":"Different hardware layout | Use Receive Performance and Save patch SYX for analysis");}
       else{
        const auto previous=processor.readPerformance().raw;
        const auto reply=std::span<const uint8_t>(raw,size_t(m.getRawDataSize()));
        if(sy85::pf::layout(reply)&&sy85::pf::layout(previous)&&!wasSlotRead&&
           std::equal(previous.begin()+105,previous.begin()+113,reply.begin()+105)){
         juce::String report="RX Performance pan readback (local -> hardware): ";
         for(int l=0;l<4;++l){
          const int expected=sy85::pf::value(previous,l,sy85::pf::Field::pan),actual=sy85::pf::value(reply,l,sy85::pf::Field::pan);
          if(l)report+=" | ";
          report+=juce::String("ABCD").substring(l,l+1)+" "+juce::String(expected)+" -> "+juce::String(actual)+(expected==actual?" OK":" differs");
         }
         append(report);
        }
        if(previous!=sy85::pf::Bytes(raw,raw+m.getRawDataSize()))history.clear();processor.rememberPerformance({raw,size_t(m.getRawDataSize())},true);processor.armPerformanceLive(sy85::pf::Bytes(raw,raw+m.getRawDataSize()),hasInput()&&hasOutput());append("RX Performance edit buffer "+juce::String(m.getRawDataSize())+" bytes");
        auto frame=std::span<const uint8_t>(raw,size_t(m.getRawDataSize()));
        if(sy85::pf::layout(frame))for(int l=0;l<4;++l)append(juce::String(sy85::pf::layerReferenceDiagnostic(frame,l)));}}
      else append("Unsolicited Performance dump ignored; use Receive Performance");
      refreshPerformance();if(matched)performancePanel.finishEffectRead(sy85::pf::layout({raw,size_t(m.getRawDataSize())}));
     }
     continue;
    }
    append("RX "+juce::String(f.kind=="VC"?"Voice":f.kind=="PF"?"Performance":f.kind)+" | "+juce::String(f.name).trim()+" | "+juce::String(m.getRawDataSize())+" bytes | "+(f.checksum?"checksum OK":"checksum FAILED")+" | "+(f.count?"length OK":"length FAILED"));
    // Finish the sync transaction BEFORE enabling or repainting the controls.
    // A previously disabled slider otherwise needs a second receive/page change.
    const auto bytes=std::span<const uint8_t>(raw,size_t(m.getRawDataSize()));
    const bool matched=(!slotRead||(slots.pending&&!slots.pending->performance&&slots.epoch==processor.midiEpoch()))&&sy85::matchesVoiceReadback(bytes,voiceDeadline,nowMs());
    if((slotUnconfirmed||voiceDeadline)&&!matched){
     append("Ignoring nonmatching voice readback while patch is unsynchronised");continue;
    }
    if(!matched&&f.kind=="VC"&&(voice.getSize()!=0||perfState.recallGeneration!=0)){append("Unsolicited Voice ignored | Existing patch retained");continue;}
    if(matched&&!modeRestore.empty()){
     auto saved=std::move(modeRestore);modeRestore.clear();auto epoch=modeRestoreEpoch;modeRestoreEpoch=0;
     voiceDeadline=0;slotUnconfirmed=false;
     const bool confirmedSlot=slotRead&&slots.confirm(false,processor.midiEpoch());slotRead=false;
     if(!confirmedSlot||!processor.withPatchAuthority(epoch,false,[&]{
      juce::MemoryBlock existing;processor.readVoice(existing);
      if(existing.getSize()!=saved.size()||!std::equal(saved.begin(),saved.end(),static_cast<const uint8_t*>(existing.getData()))){
       append("Project Voice changed | Retained locally");return;
      }
      processor.rememberSlot(*slots.last[0]);cleanVoice.reset();pullVoice();latest=voice;originalVoice=voice;
      append("Project Voice preserved | Applying saved edit buffer");transmit();loadParameter();
     }))append("Project Voice retained offline | Mode readback failed or local state changed");
     continue;
    }
    if(f.checksum&&f.count&&(f.kind=="VC"||f.kind=="PF")){
     latest.replaceAll(raw,bytes.size());save.setEnabled(true);
     if(f.kind=="VC"&&bytes.size()==239){
      if(historySnapshot()!=sy85::pf::Bytes(bytes.begin(),bytes.end()))history.clear();
      voice=latest;remember();dirty=false;originalVoice=voice;
      if(matched){
       voiceDeadline=0;slotUnconfirmed=false;
       if(slotRead&&slots.confirm(false,processor.midiEpoch())){processor.rememberSlot(*slots.last[0]);browserPreview.verify(*slots.last[0],processor.midiEpoch(),nowMs());cleanVoice=voice;slotRead=false;hardwareBrowser.setMessage("Received actual voice: "+juce::String(f.name).trim()+" | Live editing");}
       processor.markHardwareReady(hasInput()&&hasOutput());
       if(!hardwareRead)scheduleExit(sy85::RemoteExitSequence::Trigger::voiceReceived);hardwareRead=false;
      }
      loadParameter(); // syncPanel reads the final slot state, including all eight CS faders.
      if(matched)voiceEffects.finishRead(true);
      send.setEnabled(hasOutput()&&!libraryBusy()&&!slotUnconfirmed);
     }
    }
   }catch(const std::exception& e){append("RX unsupported: "+juce::String(e.what()));}
   append(juce::String::toHexString(m.getRawData(),m.getRawDataSize(),1).toUpperCase());
  }
  tickExit();tickDeferredBrowse();
  const bool ready=hasInput()&&hasOutput()&&followSynth.getToggleState();
  // First entry must not depend on the browser wing being mounted.
  // Recall is handled by the processor; never select A1 over a restored project.
  const bool initial=sy85::initialModeAllowed(processor.standalone(),perfState.recallGeneration,slots,showPerformance)
   &&!dirty&&!slotUnconfirmed&&(processor.standalone()||(voice.getSize()==0&&latest.getSize()==0&&perfState.raw.empty()));
  if(connectionRead.poll(nowMs(),ready,initial,!libraryBusy()&&!showLibrary&&!showSamples&&!processor.isNative()
      &&!processor.hasOutgoingMidi()&&!processor.bridgeConnection().hasPendingUiCommands()))
   switchMode(showPerformance);
  if(pendingPfLoad&&!performanceDeadline&&!exitSequence.busy()){
   pendingPfLoad=false;
   if(showPerformance&&hasInput()&&hasOutput()&&processor.readPerformance().confirmed){
    if(modeRestore.empty())transmitPerformance();
    else if(!processor.withPatchAuthority(modeRestoreEpoch,true,[&]{
     if(processor.readPerformance().raw==modeRestore)transmitPerformance();
     else append("Project Performance changed | Retained locally");
    }))append("Project Performance recall cancelled | Connection or host state changed");
   }
   modeRestore.clear();modeRestoreEpoch=0;
  }
  if(performanceDeadline&&nowMs()>performanceDeadline){readQuarantineUntil=nowMs()+500;performanceDeadline=0;const bool maskedTimeout=fxMonitor.has_value();cancelPatchLoad();if(maskedTimeout)slotUnconfirmed=false;hardwareBrowser.setMessage("Performance receive timed out | Check SY85 direct PC mode and channel");processor.resetPerformanceProof();append("Performance receive timed out");performancePanel.notify("Performance receive timed out | Check synth Performance mode and device number");}
  if(voiceDeadline && nowMs()>voiceDeadline){readQuarantineUntil=nowMs()+500;voiceDeadline=0;voiceEffects.finishRead(false);hardwareRead=false;if(slotRead){cancelPatchLoad();hardwareBrowser.setMessage("Voice receive timed out | Check SY85 direct PC mode and channel");}append("Voice receive timed out - check MIDI input and SY85 device settings.");}
  if(slotReadDue&&nowMs()>=slotReadDue){
   slotReadDue=0;
   if(showPerformance)requestPerformance(!modeRestore.empty());else requestCurrentVoice();
   if(!voiceDeadline&&!performanceDeadline){cancelPatchLoad();hardwareBrowser.setMessage("Program selection read failed | Check connection and MIDI settings");}
  }
  if(sds){try{sds->tick(nowMs());if(sds->state()==sy85::sds::Session::State::complete && sampleWav.empty()){sampleWav=sy85::sds::wav(sds->result());sampleSave.setEnabled(true);sampleCancel.setEnabled(false);append("SDS complete; PCM WAV ready (loop metadata not exported)");}else if(sds->state()==sy85::sds::Session::State::failed){append("SDS failed or timed out");cancelSds();}}catch(const std::exception& e){cancelSds();append(e.what());}}
  serviceGraphPerformanceDrag();
  if(showPerformance&&!editBusy()&&!slotUnconfirmed&&(!showGraphWorkspace||graphPerformanceInputClear())){
   if(!hasInput()||!hasOutput()||processor.isNative())processor.disarmPerformanceLive();
   else processor.flushPerformanceLive([this](const sy85::pf::Bytes& b){
    if(sy85::suppressMonitorLevel(monitor,false,b))return true; // retain base level; do not unmute
    if(!(monitor.active()?temporary(b):sendMidi(juce::MidiMessage(b.data(),int(b.size())))))return false;
    if(b.size()==11&&b[5]>=1&&b[5]<=4&&b[7]==5)
     append("TX Performance layer "+juce::String("ABCD").substring(int(b[5])-1,int(b[5]))+" Pan "+juce::String(int(b[9])-32)+" | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());
    else append("TX Performance parameter | "+juce::String::toHexString(b.data(),int(b.size()),1).toUpperCase());
    return true;
   });
  }
  serviceGraphPerformanceHistory();flushDirectEdit();serviceGraphSoundDrag();refreshWaveBrowser();refreshLibrary();refreshPerformance();tickBrowserPreview();tickProjectPreview();
  if(showLog&&!logPaused&&logNeedsRebuild)rebuildLog();
 }
 void updateRoutingControls(){
  bool standalone=processor.standalone(),direct=processor.usesDirectPorts();
  routing.setVisible(true);
  inputs.setVisible(standalone&&direct);outputs.setVisible(standalone&&direct);
  bridgeStatus.setVisible(true);bridgeSettings.setVisible(bridgeMode());
  refresh.setVisible(bridgeMode()||direct);
  refresh.setTooltip("Reconnect the MIDI helper or rescan standalone direct MIDI ports. Not needed for normal playback.");
  if(!bridgeMode())bridgeStatus.setText(direct?"Direct MIDI | Select ports in diagnostics":standalone?"Audio/MIDI Settings":"Ableton MIDI  |  Offline editing",juce::dontSendNotification);
  resized();
 }
 void scan(){
  cancelWorkspaceAudition("MIDI ports rescanned");
  abortFxMonitor();voiceEffects.finishRead(false);performancePanel.finishEffectRead(false);
  stopDirectPreview();slots={};hardwareBrowser.clearSelection();
  connectionRead.reset();
  hardwareFollow.reset();readQuarantineUntil=0;{juce::ScopedLock guard(lock);received.clear();pending.clear();}
  performanceDeadline=0;if(!processor.recallBusy()&&!processor.patchLive())processor.resetPerformanceProof();
  dirty=false;envelope.cancelDrag();cancelSds();dirty=false;
  if(processor.usesDirectPorts())processor.disarmAutomation(true);
  if(input)input->stop();input.reset();output.reset();inputs.clear();outputs.clear();ins.clear();outs.clear();
  bool direct=processor.usesDirectPorts(), viaBridge=!processor.standalone() && processor.getRouting()==sy85::MidiRouting::hybrid;
  
  if(direct){
   ins=juce::MidiInput::getAvailableDevices();outs=juce::MidiOutput::getAvailableDevices();
   for(int i=0;i<ins.size();++i)inputs.addItem(ins[i].name,i+1);
   for(int i=0;i<outs.size();++i)outputs.addItem(outs[i].name,i+1);
  }
  inputs.setEnabled(direct);outputs.setEnabled(direct);
  if(viaBridge)openBridge();
  else {processor.bridgeConnection().setListening(false);if(processor.bridgeConnection().requested())processor.bridgeConnection().configure(false);}
  updateRoutingControls();
  if(!viaBridge)append(processor.managedMidi()?"Use JUCE Audio/MIDI Settings for input and output":direct?"MIDI devices refreshed":"VST physical MIDI access disabled; use external bridge for SysEx");
 }

 void updateModeStatus(){
  const bool native=processor.isNative();
  if(showSamples)sampleState.setText(sdsActive()?"Receiving sample...":native?"Dry audition active":!sampleWav.empty()?"Sample ready for audition or WAV export":"Choose a sample number and SDS device ID, then retrieve the sample.",juce::dontSendNotification);
  modeStatus.setText("NATIVE AUDITION",juce::dontSendNotification);
  modeStatus.setVisible(native);
  const bool live=showPerformance?processor.readPerformance().live:processor.hardwareLive();
  const bool draft=graphIsVisible()&&dependencyWindow->draftActive();
  patchStatus.setText(draft?"Project editing | Preview only":native?"Dry sample audition":processor.recallBusy()?"Verifying patch...":slotUnconfirmed?(slotReadDue||voiceDeadline||performanceDeadline?"Awaiting verified readback":"Not synced - Tools"):live?"Live editing":"Local edits | Tools",juce::dontSendNotification);
  patchStatus.setColour(juce::Label::textColourId,live&&!draft?StudioLook::ready():StudioLook::accent());
  modeStatus.setColour(juce::Label::textColourId,native?StudioLook::accent():StudioLook::ready());
  modeStatus.setColour(juce::Label::backgroundColourId,native?StudioLook::selected():StudioLook::greenPanel());
  if(auditionStop.isVisible()!=native){auditionStop.setVisible(native);resized();}
 }
 void resizeForPanels(){
  voiceEffects.setVisible(effectsVisible());if(effectsVisible())refreshEffects();
  resized();
 }
public:
 Editor(Processor& p):AudioProcessorEditor(p),processor(p),librarian(p.library()){setLookAndFeel(&look);
 if(const auto file=automaticPreviewFile();file.existsAsFile())automaticPreview=file.loadFileAsString().trim()!="off";
 // The chassis covers every pixel. Retain the stable instrument surfaces
 // independently of the outer peer, whose backing size changes on toggles.
 setOpaque(true);
 lcd.setBufferedToImage(true);
 scrollBody.setBufferedToImage(true);
 setResizable(true,true);setResizeLimits(540,480,3200,1600);sy85::ui::permanentBrowser(p.workspace);showSlots=true;showLog=p.workspace.diagnostics;
 const auto opening=sy85::ui::contentColumns(p.workspace);
 int usableHeight=1680;
 if(auto* display=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()){
  auto all=p.workspace;all.browser=all.diagnostics=true;
  const int full=sy85::ui::workspaceColumns(all).total();
  p.workspace.width=std::min(p.workspace.width,std::max(540,(display->userArea.getWidth()-48)*1120/full));
  usableHeight=display->userArea.getHeight();
 }
 const int initialHeight=sy85::ui::openingHeight(p.workspace.width,p.workspace.height,usableHeight,p.standalone());
 setResizeLimits(sy85::ui::scaledWidth(opening.total(),540),480,sy85::ui::scaledWidth(opening.total(),1350),1600);
 setSize(sy85::ui::scaledWidth(opening.total(),p.workspace.width),initialHeight);
 title.setText("SY85 STUDIO",juce::dontSendNotification);title.setFont(StudioLook::logoFont(30.0f));title.setColour(juce::Label::textColourId,StudioLook::ink());versionLabel.setText(studioDisplayVersion,juce::dontSendNotification);versionLabel.setTooltip(juce::String("Development build | binary version ")+JucePlugin_VersionString);versionLabel.setFont(StudioLook::numberFont(10.5f));versionLabel.setColour(juce::Label::textColourId,StudioLook::muted());addAndMakeVisible(versionLabel);inputs.setTextWhenNothingSelected("MIDI input");outputs.setTextWhenNothingSelected("MIDI output");log.setMultiLine(true);log.setReadOnly(true);log.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),12.0f,juce::Font::plain));
 log.setColour(juce::TextEditor::backgroundColourId,StudioLook::colour(sy85::ui::theme::bg));log.setColour(juce::TextEditor::textColourId,StudioLook::accent());
 log.setColour(juce::TextEditor::outlineColourId,StudioLook::edge());log.setColour(juce::TextEditor::focusedOutlineColourId,StudioLook::edge());
 log.setIndents(7,6);log.setTextToShowWhenEmpty("No MIDI messages yet",StudioLook::muted());
 rxLog.setToggleState(true,juce::dontSendNotification);txLog.setToggleState(true,juce::dontSendNotification);
 for(auto* b:{&rxLog,&txLog}){b->setClickingTogglesState(true);b->onClick=[this]{if(!logPaused)rebuildLog();};}
 pauseLog.setClickingTogglesState(true);pauseLog.onClick=[this]{logPaused=pauseLog.getToggleState();pauseLog.setButtonText(logPaused?"Resume":"Pause");if(!logPaused)rebuildLog();};
 copyLog.onClick=[this]{juce::SystemClipboard::copyTextToClipboard(log.getText());};for(auto* c:std::initializer_list<juce::Component*>{&title,&inputs,&outputs,&refresh,&import,&save,&clear,&request,&send,&cutoff,&parameter,&compare,&log})addAndMakeVisible(c);
 inputs.onChange=[this]{if(!processor.usesDirectPorts())return;cancelWorkspaceAudition("MIDI input changed");stopMonitor();slots={};hardwareBrowser.clearSelection();if(showMulti)disconnectMulti();songCatalog.clear();hardwareBrowser.setSongNames(songCatalog.entries());connectionRead.reset();processor.resetPerformanceProof();performanceDeadline=0;processor.disarmAutomation(true);dirty=false;cancelSds();if(input)input->stop();input.reset();int i=inputs.getSelectedId()-1;if(i>=0&&i<ins.size()){try{input=juce::MidiInput::openDevice(ins[i].identifier,this);if(input)input->start();append(input?"Input opened":"Input open failed: port busy or unavailable");}catch(...){input.reset();append("Input connection exception");}if(!input)inputs.setSelectedId(0,juce::dontSendNotification);}};
 outputs.onChange=[this]{if(!processor.usesDirectPorts())return;cancelWorkspaceAudition("MIDI output changed");stopMonitor();slots={};hardwareBrowser.clearSelection();if(showMulti)disconnectMulti();songCatalog.clear();hardwareBrowser.setSongNames(songCatalog.entries());connectionRead.reset();processor.resetPerformanceProof();performanceDeadline=0;processor.disarmAutomation(true);cancelSds();dirty=false;output.reset();int i=outputs.getSelectedId()-1;if(i>=0&&i<outs.size()){try{output=juce::MidiOutput::openDevice(outs[i].identifier);append(output?"Output opened (no data sent)":"Output open failed: port busy or unavailable");}catch(...){output.reset();append("Output connection exception");}if(!output)outputs.setSelectedId(0,juce::dontSendNotification);}};
 addAndMakeVisible(followSynth);followSynth.setToggleState(true,juce::dontSendNotification);
 followSynth.setTooltip("Automatically read hardware-selected internal Voices and Performances. Off keeps the local patch and suspends live edits on hardware selection.");
 followSynth.onClick=[this]{processor.setHardwareFollow(followSynth.getToggleState(),hardwareBrowser.receiveChannel());if(!followSynth.getToggleState()&&hardwareRead){if(voiceDeadline||performanceDeadline)readQuarantineUntil=std::max({readQuarantineUntil,voiceDeadline?voiceDeadline+100:0,performanceDeadline?performanceDeadline+100:0});cancelPatchLoad();voiceDeadline=performanceDeadline=0;processor.bridgeConnection().discardCommands();processor.clearOutgoingMidi();slotUnconfirmed=true;append("Follow synth disabled | Readback cancelled");}};
 processor.setHardwareFollow(followSynth.getToggleState(),hardwareBrowser.receiveChannel());
 hardwareBrowser.onChannelChange=[this]{cancelWorkspaceAudition("MIDI channel changed");if(deferredBrowse.active()){cancelPatchLoad();processor.resetPerformanceProof();}voiceEffects.cancelAutoApply();performancePanel.cancelEffectAutoApply();stopMonitor();slots={};hardwareBrowser.clearSelection();hardwareFollow.reset();processor.setHardwareFollow(followSynth.getToggleState(),hardwareBrowser.receiveChannel());if(hardwareRead||slotRead){if(voiceDeadline||performanceDeadline)readQuarantineUntil=std::max({readQuarantineUntil,voiceDeadline?voiceDeadline+100:0,performanceDeadline?performanceDeadline+100:0});cancelPatchLoad();voiceDeadline=performanceDeadline=0;slotUnconfirmed=true;processor.bridgeConnection().discardCommands();processor.clearOutgoingMidi();}};
 addAndMakeVisible(autoExit);addAndMakeVisible(remoteExitButton);addAndMakeVisible(exitDelay);exitDelay.setRange(100,2000,100);exitDelay.setValue(500);exitDelay.setSliderStyle(juce::Slider::LinearHorizontal);exitDelay.setTextBoxStyle(juce::Slider::TextBoxRight,false,75,24);exitDelay.setTextValueSuffix(" ms");exitDelay.setTooltip("EXIT delay after a voice or Performance receive/send (minimum 300 ms after sending a patch)");autoExit.setTooltip("Automatically clear the synth MIDI message after voice or Performance receive/send");remoteExitButton.onClick=[this]{if(!hasOutput()||libraryBusy()){append("Remote EXIT requires MIDI output and no active transfer");return;}exitSequence.manual(nowMs());};autoExit.setToggleState(true,juce::dontSendNotification);save.setEnabled(false); send.setEnabled(false); compare.setEnabled(false); cutoff.setEnabled(false); cutoff.onDragStart=[this]{cutoffGesture=selected;historyGesture(true);processor.beginGesture(cutoffGesture);};cutoff.onDragEnd=[this]{processor.endGesture(cutoffGesture);cutoffGesture=-1;historyGesture(false);};cutoff.onValueChange=[this]{if(syncingUi||slotUnconfirmed)return;commit(cutoffGesture==selected); if(!sy85::isEffectType(sy85::parameters[selected])&&!bridgeMode()&&processor.hardwareLive()&&!sdsActive()&&hasOutput())dirty=true;}; compare.onClick=[this]{if(!voiceControlsReady()||originalVoice.getSize()!=239||selected<0||size_t(selected)>=sy85::automationCount)return;const auto& p=sy85::parameters[selected];int raw=static_cast<const uint8_t*>(originalVoice.getData())[p.offset];if(raw<p.minimum||raw>p.maximum){append("Original raw value outside mapped range; preserved in original dump.");return;}cutoff.setValue(raw,juce::sendNotificationSync);}; for(int i=0;i<(int)std::size(sy85::parameters);++i)parameter.addItem(sy85::parameters[i].name,i+1); parameter.setSelectedId(1,juce::dontSendNotification); parameter.onChange=[this]{if(dirty)timerCallback(); selected=parameter.getSelectedId()-1; if(selected>=0)loadParameter();}; cutoff.setRange(0,127,1); cutoff.setSliderStyle(juce::Slider::LinearHorizontal); cutoffLabel.setText("Filter cutoff",juce::dontSendNotification);
 request.onClick=[this]{if(libraryBusy())return;if(showMulti){requestMulti(multiPanel.selectedSong(),false);return;}if(showPerformance)requestPerformance();else requestCurrentVoice();};
 send.onClick=[this]{if(showMulti){requestMulti(multiPanel.selectedSong(),true);return;}if(libraryBusy()||slotUnconfirmed)return;if(showPerformance){transmitPerformance();return;}if(sdsActive())return;if(!hasOutput()){append("MIDI not connected. Check MIDI diagnostics.");return;}transmit();};
clear.onClick=[this]{logHistory.clear();logChars=0;logNeedsRebuild=false;log.clear();};
 save.onClick=[this]{if(slotUnconfirmed&&!showMulti)return;juce::MemoryBlock snapshot;if(showMulti){auto m=processor.readMulti();if(!sy85::multi::valid(m.raw))return;snapshot.replaceAll(m.raw.data(),m.raw.size());}else if(showPerformance){auto p=processor.readPerformance();if(!sy85::pf::validRaw(p.raw))return;snapshot.replaceAll(p.raw.data(),p.raw.size());}else{if(latest.getSize()==0)return;snapshot=voice.getSize()==239?voice:latest;}chooser=std::make_unique<juce::FileChooser>("Save received patch",juce::File{},"*.syx");chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe=juce::Component::SafePointer<Editor>(this),snapshot](const juce::FileChooser& fc){if(!safe)return;auto f=fc.getResult();if(f==juce::File{})return;f=f.withFileExtension(".syx");safe->append(f.replaceWithData(snapshot.getData(),snapshot.getSize())?"Saved "+f.getFullPathName():"Save failed");});};
 refresh.onClick=[this]{if(processor.recallBusy())return;stopMonitor();if(showMulti)disconnectMulti();cancelSds();processor.bridgeConnection().flushUiCommands();processor.disarmAutomation(true);if(bridgeMode()){if(!showMulti)processor.reconnectPatch();processor.bridgeConnection().configure(true);}scan();};import.onClick=[this]{if(libraryBusy())return;if(showMulti){
   disconnectMulti();const auto recallEpoch=processor.midiEpoch();chooser=std::make_unique<juce::FileChooser>("Import Multi SYX",juce::File{},"*.syx");
   chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<Editor>(this),recallEpoch](const juce::FileChooser& fc){
    if(!safe||!safe->showMulti||safe->libraryBusy()||safe->processor.midiEpoch()!=recallEpoch||fc.getResult()==juce::File{})return;
    juce::MemoryBlock data;auto f=fc.getResult();if(f.getSize()!=sy85::multi::wireSize||!f.loadFileAsData(data)){safe->multiPanel.notify("Not a supported 288-byte MU dump");return;}
    auto p=static_cast<const uint8_t*>(data.getData());sy85::multi::Bytes b(p,p+data.getSize());
    bool replaced=false;safe->processor.withMultiAuthority(recallEpoch,[&]{replaced=safe->processor.replaceMulti(b);});
    if(!replaced){safe->multiPanel.notify("Invalid MU checksum, address, layout or stale project");return;}
    safe->multiPanel.selectSong(b[31]);safe->multiPanel.notify("Multi imported locally | Select matching hardware Song, then Apply saved mixer");
    safe->refreshMulti();
   });return;
  }showLibrarian(true);librarian.importSyx(true);};
 for(auto* c:std::initializer_list<juce::Component*>{&sampleReceive,&sampleCancel,&sampleSave,&sampleNumber,&sampleDevice})addAndMakeVisible(c);
 addAndMakeVisible(auditionStart);auditionStart.setEnabled(!processor.audioEffect());addChildComponent(auditionStop);addAndMakeVisible(sampleTools);addAndMakeVisible(modeStatus);modeStatus.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));modeStatus.setJustificationType(juce::Justification::centred);modeStatus.setColour(juce::Label::backgroundColourId,StudioLook::greenPanel());sampleTools.onClick=[this]{showSamplePage(!showSamples);};auditionStart.onClick=[this]{try{if(!sds||sds->state()!=sy85::sds::Session::State::complete){append("Retrieve a sample first");return;}if(!requestedWave || voice.getSize()!=239 || !sy85::matchesManualAssociation(*requestedWave,{static_cast<const uint8_t*>(voice.getData()),voice.getSize()})){append("Retrieve a sample with the intended voice selected first; waveform association is manual");return;}dirty=false;processor.disarmAutomation(true);processor.startAudition(sds->result(),60);syncPanel();append("Native dry sample audition: root 60; approximate cutoff and level; manual sample association; changing waveform stops audition");}catch(const std::exception& e){append(e.what());}};auditionStop.onClick=[this]{dirty=false;processor.stopAudition();append("Hardware audio passthrough restored; receive or send a voice to resume live editing");};sampleNumber.setRange(0,16383,1);sampleDevice.setRange(0,126,1);sampleNumber.setTextValueSuffix(" sample");sampleDevice.setTextValueSuffix(" SDS ID");sampleCancel.setEnabled(false);sampleSave.setEnabled(false);sampleReceive.onClick=[this]{startSds();};sampleCancel.onClick=[this]{cancelSds();append("SDS cancelled");};sampleSave.onClick=[this]{if(sampleWav.empty())return;auto snapshot=sampleWav;chooser=std::make_unique<juce::FileChooser>("Export sample PCM",juce::File{},"*.wav");chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe=juce::Component::SafePointer<Editor>(this),snapshot](const juce::FileChooser& fc){if(!safe||fc.getResult()==juce::File{})return;safe->append(fc.getResult().withFileExtension(".wav").replaceWithData(snapshot.data(),snapshot.size())?"WAV saved":"WAV save failed");});};
 addChildComponent(envelope);addChildComponent(graphButton);addChildComponent(pitchKnobs);
 addChildComponent(patchesButton);
 addChildComponent(browserSurface);browserSurface.addChildComponent(hardwareBrowser);browserSurface.addChildComponent(contextBrowser);
 browserSurface.reveal.setButtonText("Show browser");
 browserSurface.reveal.onClick=[this]{showHardwareBrowser();};
 hardwareBrowser.onLoad=[this](sy85::ProgramSelect p){return browseHardwareProgram(p);};hardwareBrowser.onLibrary=[this]{if(!libraryBusy())showLibrarian(true);};
 addAndMakeVisible(libraryButton);addChildComponent(librarian);libraryButton.onClick=[this]{if(!libraryBusy())showLibrarian(!showLibrary);};
 addAndMakeVisible(voiceEditorButton);addAndMakeVisible(performanceButton);addAndMakeVisible(multiButton);addChildComponent(performancePanel);addChildComponent(multiPanel);
 performancePanel.setKeyAudition([this](int note){if(authorised()&&!playAudition(hardwareBrowser.receiveChannel(),note,90))append("Keyboard audition unavailable | Check MIDI routing");});
 performancePanel.onFind=[this](int l,juce::Component& c){findVoice(l,c);};
 performancePanel.onMonitor=multiPanel.onMonitor=[this](int p,int a){
  if(fxMonitor)return;
  if(!setMonitor(p,a))append("Monitor unavailable | Wait for live sync");
  if(showMulti)refreshMulti();else refreshPerformance();
 };
 multiPanel.onPlay=[this](int p){
  if(p>=0&&p<16&&showMulti&&authorised()&&!monitor.silent(p)&&sy85::multi::value(processor.readMulti().raw,p,sy85::multi::Field::enabled)){
   if(!playAudition(p+1,60,90))append("Multi preview unavailable | Wait for previous note or check audio/MIDI settings");
  }
 };
 multiPanel.onEnterSong=[this]{enterSongMode();};
 multiPanel.onConfirm=[this]{confirmSongTarget();};
 hardwareBrowser.onScanSongs=[this]{startSongScan();};
 hardwareBrowser.onChooseSong=[this](int song){chooseSongTarget(song);};
 multiPanel.onReceive=[this](int song,bool apply){requestMulti(song,apply);};
 multiPanel.onVerify=[this]{requestMulti(multiPanel.selectedSong(),sy85::multi::ReadIntent::verify);};
 multiPanel.onDependencies=[this]{showMultiDependencies();};multiPanel.onDisconnect=[this]{processor.cancelMultiRecall();stopMonitor();disconnectMulti();refreshMulti();};
 multiPanel.onHistoryGesture=[this](bool begin){historyGesture(begin);};
 performancePanel.onHistoryGesture=[this](bool begin){historyGesture(begin);};
 voiceEffects.onHistoryGesture=[this](bool begin){historyGesture(begin);};
 multiPanel.onEdit=[this](const auto& before,const auto& after){
  if(!showMulti||editBusy()||!processor.editMulti(before,after))return false;
  recordHistory(before,after,true);return true;
 };
 multiButton.onClick=[this]{
  if(!prepareModeSwitch())return;
  if(showMulti&&(multiLive.active()||multiPanel.confirmedSong()))return;
  setMultiView();
  // Preserve the first-use catalogue scan and current-Song acquisition.
  if(!sy85::multi::valid(processor.readMulti().raw)){autoSongScanPending=true;autoMultiSyncPending=true;return;}
  autoSongScanPending=!songCatalog.complete();autoMultiSyncPending=false;
  explicitMultiEpoch=processor.midiEpoch();explicitMultiUntil=nowMs()+5000;explicitMultiPending=true;refreshMulti();
 };multiButton.setTooltip("Select Song mode and verify saved mixer. Differences require explicit Apply.");
 voiceEditorButton.setToggleState(true,juce::dontSendNotification);
 voiceEditorButton.setTooltip("Select the last Voice or A1. Explicit tab selection can restore the project edit buffer; no bank write.");
 performanceButton.setTooltip("Select the last Performance or A1. Explicit tab selection can restore the project edit buffer; no bank write.");
 voiceEditorButton.onClick=[this]{if(!prepareModeSwitch())return;if(showSamples)showSamplePage(false);if(showLibrary)showLibrarian(false);if(showPerformance||showMulti||!slots.last[0]||slotUnconfirmed)switchMode(false,true);};
 performanceButton.onClick=[this]{if(!prepareModeSwitch())return;if(showSamples)showSamplePage(false);if(showLibrary)showLibrarian(false);if(!showPerformance||showMulti||!slots.last[1]||slotUnconfirmed)switchMode(true,true);};
 addChildComponent(voiceEffects);
 voiceEffects.onBeginAuto=[this](const sy85::pf::Bytes& raw){return beginEffectAutoApply(raw,false);};
 voiceEffects.onAutoApply=[this](const sy85::pf::Bytes& raw,uint64_t epoch){applyEffectGesture(raw,epoch,false);};
 performancePanel.onEffectBeginAuto=[this](const sy85::pf::Bytes& raw){return beginEffectAutoApply(raw,true);};
 performancePanel.onEffectAutoApply=[this](const sy85::pf::Bytes& raw,uint64_t epoch){applyEffectGesture(raw,epoch,true);};
 performancePanel.setAudioKeySource(processor.audioEffect());
 voiceEffects.onType=[this](int unit,int algorithm){return chooseEffectType(unit,algorithm,false);};
 voiceEffects.onRouting=[this](int value){return chooseEffectRouting(value,false);};
 voiceEffects.onRead=[this]{if(libraryBusy()||slotUnconfirmed||showPerformance||showMulti||!hasInput()||!hasOutput())return false;requestCurrentVoice();return voiceDeadline!=0;};
 voiceEffects.onStage=[this](const sy85::pf::Bytes& expected,const sy85::pf::Bytes& next){
  if(showPerformance||libraryBusy()||slotUnconfirmed||!processor.stageVoiceEffect(expected,next))return false;
  recordHistory(expected,next,sy85::fx::candidateEdit(expected,next,true));
  dirty=false;pullVoice();latest=voice;append("Experimental FX field staged locally | Send to Edit Buffer to audition");return true;
 };
 performancePanel.onEffectType=[this](int unit,int algorithm){return chooseEffectType(unit,algorithm,true);};
 performancePanel.onEffectRouting=[this](int value){return chooseEffectRouting(value,true);};
 performancePanel.onEffectRead=[this]{if(fxMaskUncertain||libraryBusy()||slotUnconfirmed||!showPerformance||showMulti||!hasInput()||!hasOutput())return false;requestPerformance();return performanceDeadline!=0;};
 performancePanel.onEdit=[this](const sy85::pf::Bytes& expected,const sy85::pf::Bytes& b){if(!showPerformance||editBusy()||slotUnconfirmed)return false;
  const int layer=sy85::pf::singleLayerSwitchEdit(expected,b);
  const bool aliasAssignment=sy85::pf::aliasAssignmentEdit(expected,b);
  const bool monitoredReference=monitor.active()&&sy85::performanceReferenceChanged(expected,b);
  const bool fullTransfer=aliasAssignment||layer>=0||monitoredReference;
  if(monitor.active()&&!fullTransfer&&!sy85::pf::liveDifference(expected,b))stopMonitor();
  const auto before=processor.readPerformance();
  if(!processor.editPerformance(expected,b))return false;
  recordHistory(expected,b,sy85::pf::liveDifference(expected,b)||fullTransfer||sy85::fx::candidateEdit(expected,b,true));
  if(aliasAssignment||monitoredReference){
   if(before.live&&before.confirmed&&hasInput()&&hasOutput()&&!processor.isNative()){append("TX explicit voice assignment | Performance edit buffer; M/S retained");transmitPerformance(monitor.active());}
   else append("Factory-reference layer assignment staged locally | Send to Edit Buffer to audition");
   return true;
  }
  // The documented packed voice-number parameter has not reliably applied the
  // layer switch on hardware. Use the existing verified edit-buffer transfer
  // for this explicit click only, never a stored patch or an offline snapshot.
  if(layer>=0){
   if(before.live&&before.confirmed&&hasInput()&&hasOutput()&&!processor.isNative()){
    append("TX layer "+juce::String("ABCD").substring(layer,layer+1)+(sy85::pf::value(b,layer,sy85::pf::Field::enabled)?" ON":" OFF")+" | Performance edit-buffer transfer");
    transmitPerformance(monitor.active());
   }else append("Layer switch staged locally | Receive current Performance to enable live editing");
  }
  return true;};performancePanel.onCapture=[this]{capturePerformanceToLibrary();};performancePanel.onVerify=[this]{requestPerformance(true);};
 librarian.onStage=[this](std::span<const uint8_t> raw){return stageLibraryVoice(raw);};librarian.onLoad=[this](std::span<const uint8_t> raw){return loadLibraryPatch(raw);};librarian.onCapture=[this]{if(libraryBusy()||slotUnconfirmed)return sy85::library::Bytes{};if(showPerformance){auto pf=processor.readPerformance();return sy85::pf::validRaw(pf.raw)?pf.raw:sy85::library::Bytes{};}juce::MemoryBlock snapshot;processor.readVoice(snapshot);if(snapshot.getSize()!=239)return sy85::library::Bytes{};auto* b=static_cast<const uint8_t*>(snapshot.getData());return sy85::library::Bytes(b,b+snapshot.getSize());};
 addAndMakeVisible(waveButton);addChildComponent(waveBrowser);waveBrowser.onStage=[this](int n){stageWave(n);};
 waveButton.onClick=[this]{if(showLibrary)showLibrarian(false);showWaves=!showWaves;waveButton.setToggleState(showWaves,juce::dontSendNotification);waveBrowser.setVisible(showWaves);refreshWaveBrowser();resizeForPanels();};
 pitchKnobs.onClick=[this]{envelope.cancelDrag();pitchLevelKnobs=!pitchLevelKnobs;loadPage();resized();};
 envelope.onBegin=[this](int i){return beginGraphEdit(i);};
 envelope.onEdit=[this](int i,int value){editGraph(i,value);};
 envelope.onEnd=[this](int i){endGraphEdit(i);};
 graphButton.onClick=[this]{if(showLibrary)showLibrarian(false);envelope.cancelDrag();showEnvelope=!showEnvelope;updateEnvelopeControls();syncPanel();resizeForPanels();};
 addAndMakeVisible(lcd);addAndMakeVisible(diagnostics);lcd.setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);lcd.setColour(juce::Label::textColourId,juce::Colour(0xff273c24));
 const char* shortNames[]={"Filter","Amp EG","Pitch EG","LFO","Modulation","Assignable","Voice / FX","Effects","FX mod","Filter levels","Release lvl"};
 const char* names[]={"Filter","Amplitude envelope","Pitch envelope","LFO","Modulation controllers","Assignable sliders","Voice / effects","Effects","FX modulation / tune","Filter levels","Release levels"};for(int i=0;i<11;++i)page.addItem(names[i],i+1);page.onChange=[this]{if(showLibrary)showLibrarian(false);envelope.cancelDrag();showEnvelope=sy85::eg::initiallyOpen(page.getSelectedId()-1);loadPage();resizeForPanels();};
 for(int j=0;j<8;++j){addAndMakeVisible(sliders[j]);addAndMakeVisible(labels[j]);addAndMakeVisible(functions[j]);functions[j].setButtonText("F"+juce::String(j+1));functions[j].setTooltip("Select this parameter for Restore selected; does not send a hardware function-key message.");functions[j].getProperties().set("sy85PanelKey",true);labels[j].setJustificationType(juce::Justification::centred);labels[j].setFont(StudioLook::panelFont(15.5f,juce::Font::bold));sliders[j].setSliderStyle(juce::Slider::LinearVertical);sliders[j].setTextBoxStyle(juce::Slider::TextBoxBelow,false,62,23);labels[j].setColour(juce::Label::textColourId,StudioLook::muted());functions[j].onClick=[this,j]{if(visibleIds[j]>=0)parameter.setSelectedId(visibleIds[j]+1,juce::sendNotificationSync);};sliders[j].onDragStart=[this,j]{dragGesture[j]=visibleIds[j];historyGesture(true);processor.beginGesture(dragGesture[j]);};sliders[j].onDragEnd=[this,j]{processor.endGesture(dragGesture[j]);dragGesture[j]=-1;historyGesture(false);};sliders[j].onValueChange=[this,j]{if(syncingUi||slotUnconfirmed)return;int i=visibleIds[j];if(i<0||voice.getSize()!=239)return;if(i!=selected){if(dirty)timerCallback();selected=i;parameter.setSelectedId(i+1,juce::dontSendNotification);{juce::ScopedValueSetter<bool> guard(syncingUi,true);cutoff.setRange(sy85::parameters[i].minimum,sy85::parameters[i].maximum,1);}}cutoff.setValue(sliders[j].getValue(),juce::dontSendNotification);commit(dragGesture[j]==i);if(!sy85::isEffectType(sy85::parameters[selected])&&!bridgeMode()&&processor.hardwareLive()&&!sdsActive()&&hasOutput())dirty=true;repaint();};}
 for(int i=0;i<11;++i){addAndMakeVisible(sectionButtons[i]);sectionButtons[i].setButtonText(shortNames[i]);sectionButtons[i].getProperties().set("sy85PanelKey",true);sectionButtons[i].getProperties().set("sy85KeyKind",4);sectionButtons[i].setTooltip(names[i]);sectionButtons[i].onClick=[this,i]{page.setSelectedId(i+1,juce::sendNotificationSync);};}
 for(auto* b:std::initializer_list<juce::TextButton*>{&patchesButton,&libraryButton,&voiceEditorButton,&performanceButton,&multiButton,&sampleTools,&diagnostics}){b->getProperties().set("sy85PanelKey",true);b->getProperties().set("sy85KeyKind",1);}
 for(auto* b:{&voiceEditorButton,&performanceButton,&multiButton})b->getProperties().set("sy85KeyKind",4);
 for(auto* b:std::initializer_list<juce::TextButton*>{&request,&send})b->getProperties().set("sy85KeyKind",2);
 send.getProperties().set("sy85KeyKind",3);
 addAndMakeVisible(routing);addAndMakeVisible(bridgeStatus);
 bridgeStatus.open=[this]{openInfo();};
 bridgeStatus.setTitle("Connection status. Open Device Information");
 bridgeStatus.setTooltip("Device Information | Read setup and inspect SysEx");
 bridgeStatus.setWantsKeyboardFocus(true);bridgeStatus.setInterceptsMouseClicks(true,false);
 bridgeStatus.setMouseCursor(juce::MouseCursor::PointingHandCursor);
 bridgeStatus.setFont(StudioLook::panelFont(15.5f,juce::Font::bold));addAndMakeVisible(bridgeSettings);bridgeSettings.onClick=[this]{launchBridge(false);};bridgeSettings.setTooltip("Recovery only: configure the remembered SysEx MIDI ports once.");routing.addItem(processor.standalone()?"JUCE settings MIDI":"Ableton MIDI / offline",1);if(processor.standalone())routing.addItem("Direct SysEx (host MIDI muted)",2);else routing.addItem("Ableton MIDI + automatic SysEx",3);routing.setSelectedId(static_cast<int>(processor.getRouting())+1,juce::dontSendNotification);routing.onChange=[this]{cancelWorkspaceAudition("MIDI routing changed");stopMonitor();if(showMulti)disconnectMulti();cancelSds();processor.bridgeConnection().flushUiCommands();processor.setRouting(static_cast<sy85::MidiRouting>(routing.getSelectedId()-1));scan();inputs.setEnabled(processor.usesDirectPorts());outputs.setEnabled(processor.usesDirectPorts());append(processor.getRouting()==sy85::MidiRouting::hybrid?"External bridge: host notes retained; automatic helper startup":processor.usesDirectPorts()?"Direct SysEx mode: select ports; host MIDI output muted":(processor.standalone()?"JUCE settings MIDI: select input and output in Audio/MIDI Settings":"Host MIDI mode: direct physical ports disabled; SysEx unavailable"));};parameter.setVisible(false);cutoff.setVisible(false);page.setSelectedId(1,juce::dontSendNotification);loadPage();diagnostics.setTooltip("Show or hide the MIDI diagnostics panel");diagnostics.onClick=[this]{startPanelTrace();showLog=!showLog;processor.workspace.diagnostics=showLog;diagnostics.setToggleState(showLog,juce::dontSendNotification);fitWings(sy85::ui::contentColumns(processor.workspace).left());if(showLog&&!logPaused&&logNeedsRebuild)rebuildLog();};scan();restoreSession();seenPerformanceRecall=processor.readPerformance().recallGeneration;seenMidiEpoch=processor.midiEpoch();if(processor.readMulti().active)setMultiView(false);else if(processor.readPerformance().active)setPerformanceView(true,false);updateModeStatus();
 editorViewport.setViewedComponent(&scrollBody,false);
 editorViewport.setScrollBarsShown(true,false);
 addAndMakeVisible(editorViewport);
 for(auto* c:std::initializer_list<juce::Component*>{&performancePanel,&multiPanel,&compare,&waveButton,&graphButton,&pitchKnobs,&voiceEffects,&waveBrowser,&envelope}) { c->setTransform(juce::AffineTransform{});scrollBody.addChildComponent(c); }
 for(auto& c:sectionButtons){c.setTransform(juce::AffineTransform{});scrollBody.addChildComponent(&c);}
 for(auto& c:labels){c.setTransform(juce::AffineTransform{});scrollBody.addChildComponent(&c);}
 for(auto& c:functions){c.setTransform(juce::AffineTransform{});scrollBody.addChildComponent(&c);}
 for(auto& c:sliders){c.setTransform(juce::AffineTransform{});scrollBody.addChildComponent(&c);}
 addChildComponent(samplePage);
 for(auto* c:std::initializer_list<juce::Component*>{&sampleReceive,&sampleNumber,&sampleDevice,&sampleCancel,&sampleSave,&auditionStart,&sampleHeading,&sampleState}){
  c->setTransform(juce::AffineTransform{});samplePage.addAndMakeVisible(c);
 }
 sampleHeading.setText("Sample dump | SDS",juce::dontSendNotification);
 sampleHeading.setFont(StudioLook::panelFont(22.0f,juce::Font::bold));
 sampleState.setColour(juce::Label::textColourId,StudioLook::accent());
 for(auto* field:{&sampleNumber,&sampleDevice}){field->setSliderStyle(juce::Slider::LinearHorizontal);field->setTextBoxStyle(juce::Slider::TextBoxRight,false,115,28);}
 scrollBody.draw=[this](juce::Graphics& g){if(traceUntil)++bodyDraws;paintVoiceStrips(g);};
 diagnosticBody.setOpaque(true);diagnosticBody.setBufferedToImage(true);
 diagnosticBody.draw=[this](juce::Graphics& g){
  g.fillAll(StudioLook::colour(sy85::ui::theme::chassisBottom));
  StudioLook::paintRecess(g,diagnosticBody.getLocalBounds().toFloat());
  const auto header=diagnosticTitle.getBounds();
  g.setColour(StudioLook::edge().withAlpha(.65f));
  if(diagnosticTitle.isVisible())g.drawHorizontalLine(header.getBottom(),float(header.getX()),float(header.getRight()));
  const auto controls=rxLog.getBounds();
  g.drawHorizontalLine(controls.getY()-3,7.0f,float(diagnosticBody.getWidth()-7));
 };
 diagnosticViewport.setViewedComponent(&diagnosticBody,false);diagnosticViewport.setScrollBarsShown(true,false);addChildComponent(midiSurface);midiSurface.addChildComponent(diagnosticViewport);
 midiSurface.reveal.setButtonText("Show MIDI diagnostics");
 midiSurface.reveal.onClick=[this]{if(!showLog&&diagnostics.onClick)diagnostics.onClick();};
 for(auto* c:std::initializer_list<juce::Component*>{&routing,&inputs,&outputs,&bridgeSettings,&refresh,&followSynth,&autoExit,&remoteExitButton,&exitDelay,&clear,&parameter,&cutoff,&log,&copyLog,&pauseLog,&rxLog,&txLog,&diagnosticTitle}){c->setTransform(juce::AffineTransform{});diagnosticBody.addAndMakeVisible(c);}
 diagnosticTitle.setText("MIDI DIAGNOSTICS",juce::dontSendNotification);diagnosticTitle.setFont(StudioLook::panelFont(17.0f,juce::Font::bold));diagnosticTitle.setColour(juce::Label::textColourId,StudioLook::ink());
 modeLabel.setText("WORKSPACE",juce::dontSendNotification);modeLabel.setFont(StudioLook::panelFont(11.5f,juce::Font::bold));modeLabel.setColour(juce::Label::textColourId,StudioLook::muted());addAndMakeVisible(modeLabel);
 patchStatus.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));addAndMakeVisible(patchStatus);
 graphWorkspaceButton.onClick=[this]{openDependencyTree();};
 graphWorkspaceButton.setTooltip("Navigate the graph without changing the SY85 hardware mode.");
 hardwareEditorButton.onClick=[this]{showHardwareEditors();};
 hardwareEditorButton.setTooltip("Open existing hardware-specific editing tools, separately from the local graph.");
 for(auto* b:{&graphWorkspaceButton,&hardwareEditorButton}){
  b->getProperties().set("sy85PanelKey",true);b->getProperties().set("sy85KeyKind",1);
  addAndMakeVisible(*b);
 }
 voiceEditorButton.setVisible(false);performanceButton.setVisible(false);multiButton.setVisible(false);
 dependencyWindow=std::make_unique<DependencyWorkspace>();
 dependencyWindow->setBrowserChanged([this]{syncContextBrowser();});
 dependencyWindow->setProjectPreview([this](const auto& candidate){return queueProjectPreview(candidate);});
 dependencyWindow->setPreviewNavigation([this](auto next){leaveGraphPreview(std::move(next));},
  [this](const juce::Component* c){return c&&(c==&contextBrowser||contextBrowser.isParentOf(c));});
 contextBrowser.onChoose=[this](const auto& ctx,const auto& choice){if(dependencyWindow&&showGraphWorkspace&&!showLibrary&&!showSamples&&
    (!graphSession.active()||graphSession.previewOnly())){
   if(!graphSession.active()&&chooseGraphSong(ctx,choice))return;
   auto message=dependencyWindow->chooseBrowser(ctx,choice);syncContextBrowser();contextBrowser.setNotice(message);
   if(graphSession.active()&&graphSession.previewOnly()&&!dependencyWindow->projectPreviewCandidate())
    leaveGraphPreview();
 }};
 contextBrowser.onImport=[this]{if(dependencyWindow)dependencyWindow->browserImport();};
 contextBrowser.onSave=[this]{if(dependencyWindow)dependencyWindow->browserSave();};
 contextBrowser.onDiscard=[this]{if(dependencyWindow)dependencyWindow->browserDiscard();};
 dependencyWindow->setLibrary(processor.library());
 dependencyWindow->setRefresh([this]{if(dependencyWindow){dependencyWindow->setLibrary(processor.library());refreshGraphSnapshot(true);}});
 dependencyWindow->setEditRoot([this]{openCurrentGraphEditor();});
 dependencyWindow->setBackupAction([this](juce::Component& anchor){showGraphBackup(anchor);});
 dependencyWindow->setStoredReadAction([this](auto slot){return graphStoredReadStatus(slot);},
  [this](auto slot,bool instrument){startStoredRead(slot,instrument);});
 dependencyWindow->setReadAction([this](juce::Component& anchor,auto action){showGraphRead(anchor,action);});
 dependencyWindow->setWaveStage([this](auto ticket,const auto& raw,int n){return stageGraphWave(ticket,raw,n);});
 dependencyWindow->setSoundEditor(
  [this](const auto& raw){return graphSoundBinding(raw);},
  [this](auto ticket,const auto& raw,int index,int value){return graphSoundEdit(ticket,raw,index,value);},
  [this](auto ticket,const auto& raw,bool redo){return graphSoundHistory(ticket,raw,redo);},
  [this](bool redo){return canHistory(redo);});
 dependencyWindow->setSoundDrag(
  [this](auto ticket,const auto& raw,int index){return beginGraphSoundDrag(ticket,raw,index);},
  [this](int index,int value,bool final){updateGraphSoundDrag(index,value,final);});
 dependencyWindow->setPerformanceEditor(
  [this](const auto& raw){return graphPerformanceBinding(raw,false);},
  [this]{return !pendingGraphPerformanceHistory&&graphPerformanceReady();},
  [this](bool redo){return graphPerformanceHistoryAvailable(redo);},
  [this]{return pendingGraphPerformanceHistory.has_value();},
  [this](auto ticket,const auto& raw,auto key,int value){return graphPerformanceEdit(ticket,raw,key,value);},
  [this](auto ticket,const auto& raw,auto key){return beginGraphPerformanceDrag(ticket,raw,key);},
  [this](auto key,int value,bool final){updateGraphPerformanceDrag(key,value,final);},
  [this](auto ticket,const auto& raw,bool redo){return graphPerformanceHistory(ticket,raw,redo);});
 dependencyWindow->setTrackEditor(
  [this](const auto& raw){return graphTrackBinding(raw,false);},
  [this]{return !pendingGraphTrackHistory&&graphTrackReady();},
  [this](bool redo){return graphTrackHistoryAvailable(redo);},
  [this]{return pendingGraphTrackHistory.has_value();},
  [this](auto ticket,const auto& raw,auto key,int value){return graphTrackEdit(ticket,raw,key,value);},
  [this](auto ticket,const auto& raw,auto key){return beginGraphTrackDrag(ticket,raw,key);},
  [this](auto key,int value,bool final){updateGraphTrackDrag(key,value,final);},
  [this](auto ticket,const auto& raw,bool redo){return graphTrackHistory(ticket,raw,redo);});
 dependencyWindow->setAutomaticPreview([this]{browserPreview.cancel();return automaticPreview;});
 dependencyWindow->setGraphPreview(
  [this](auto ticket,const auto& raw){
   collectGraphSoundInput();
   return sy85::studio::soundEditTicketMatches(graphSoundBinding(raw),ticket)&&playAudition(hardwareBrowser.receiveChannel(),60,90);
  },
  [this](auto ticket,const auto& raw,int note,int velocity){
   collectGraphSoundInput();
   return sy85::studio::performanceTicketMatches(graphPerformanceBinding(raw),ticket)&&playAudition(hardwareBrowser.receiveChannel(),note,velocity);
  },
  [this](auto ticket,const auto& raw,int track){
   collectGraphSoundInput();
   return queueNativeTrackPreview(ticket,raw,track);
  },
  [this](auto ticket,const auto& raw,int layer,int low,int high){return graphPerformanceKeyRange(ticket,raw,layer,low,high);});
 dependencyWindow->setModeProbe([this](bool instrument){startGraphModeProbe(instrument);},[this]{return graphModeProbeReady();});
 {
  auto& editor=dependencyWindow->sessionEditor();
  editor.onBegin=[this](const auto& b){return graphSessionAuthority()&&graphSession.beginGesture(b);};
  editor.onEnd=[this]{graphSession.endGesture();graphSessionRefreshUI();};
  editor.onVoice=[this](int i,int v){if(graphSessionAuthority())graphSession.voice(i,v);};
  editor.onPerf=[this](auto k,int v){if(graphSessionAuthority())graphSession.perf(k,v);};
  editor.onKeyRange=[this](int layer,int low,int high)->std::optional<sy85::studio::Bytes>{
   if(!graphSessionAuthority()||!graphSession.keyRange(layer,low,high))return {};
   return graphSession.desired();
  };
  editor.onPreview=[this](int note,int velocity){
   if(!graphSession.editing()||!graphSessionAuthority())return false;
   return playAudition(graphSessionChannel,note,velocity);
  };
  editor.onHistory=[this](bool redo){if(graphSessionAuthority()&&graphSession.history(redo))graphSessionRefreshUI();};
  editor.onClose=[this]{graphSessionReturn();};
 }

 dependencyWindow->setAudition([this](auto raw){startWorkspaceAudition(std::move(raw));},
  [this]{return processor.standalone()&&!showMulti&&!showPerformance;});
 addAndMakeVisible(patchActions);patchActions.setButtonText("Tools");patchActions.onClick=[this]{showPatchActions();};patchActions.setTooltip("Patch files and optional advanced tools. Select graph objects to edit.");
 for(auto* c:{&request,&send,&import,&save})c->setVisible(false);
 addChildComponent(leftDivider);addChildComponent(rightDivider);
 leftDivider.begin=[this]{leftDragStart=browserSurface.getWidth();};
 leftDivider.drag=[this](int delta){const int previous=sy85::ui::contentColumns(processor.workspace).left();processor.workspace.browserWidth=std::clamp(leftDragStart+int(delta/panelScale),sy85::ui::browserMin,sy85::ui::browserMax);fitWings(previous);};
 rightDivider.begin=[this]{rightDragStart=diagnosticViewport.getWidth();};
 rightDivider.drag=[this](int delta){processor.workspace.diagnosticsWidth=std::clamp(rightDragStart-int(delta/panelScale),sy85::ui::diagnosticsMin,sy85::ui::diagnosticsMax);fitWings(sy85::ui::contentColumns(processor.workspace).left());};
 showHardwareBrowser();diagnostics.setToggleState(showLog,juce::dontSendNotification);
 if(showLog)rebuildLog();
 // All instrument controls share one local, opaque, cached surface. Moving
 // the left wing moves the surface once; neither wing resizes its children.
 centreSurface.setOpaque(true);centreSurface.setBufferedToImage(true);
 centreSurface.draw=[this](juce::Graphics& g){paintCentre(g);};
 addAndMakeVisible(centreSurface);
 for(auto* c:std::initializer_list<juce::Component*>{&title,&versionLabel,&modeLabel,&graphWorkspaceButton,&hardwareEditorButton,&voiceEditorButton,&performanceButton,&multiButton,&patchesButton,&libraryButton,&diagnostics,&patchActions,&sampleTools,&bridgeStatus,&patchStatus,&modeStatus,&auditionStop,&lcd,&editorViewport,&librarian,&samplePage}){
  c->setTransform(juce::AffineTransform{});centreSurface.addChildComponent(c);
 }
 centreSurface.addAndMakeVisible(*dependencyWindow);
 #if JUCE_WINDOWS
 browserWing.configure("PATCH BROWSER",look,[this]{showHardwareBrowser();});
 diagnosticWing.configure("MIDI DIAGNOSTICS",look,[this]{if(showLog&&diagnostics.onClick)diagnostics.onClick();});
 #endif
 // Editor-scoped only: no global hook, no focus acquisition on opening.
 // Hosts may reserve Alt+arrows; Previous/Next remain available in that case.
 setWantsKeyboardFocus(true);addKeyListener(this);
 centreSurface.setWantsKeyboardFocus(true);centreSurface.setMouseClickGrabsKeyboardFocus(true);
 scrollBody.setWantsKeyboardFocus(true);scrollBody.setMouseClickGrabsKeyboardFocus(true);
 hardwareBrowser.setShortcutHints(processor.standalone());hardwareBrowser.addNavigationListener(this);contextBrowser.addNavigationListener(this);
 #if JUCE_WINDOWS
 if(processor.standalone()){
  browserWing.setWantsKeyboardFocus(true);diagnosticWing.setWantsKeyboardFocus(true);
  browserWing.addKeyListener(this);diagnosticWing.addKeyListener(this);
 }
 #endif
 viewportReady=true;updateRoutingControls();refreshGraphSnapshot(true);resizeForPanels();startTimerHz(10);}
 ~Editor() override{
  hardwareBrowser.removeNavigationListener(this);contextBrowser.removeNavigationListener(this);removeKeyListener(this);
  #if JUCE_WINDOWS
  browserWing.removeKeyListener(this);diagnosticWing.removeKeyListener(this);
  restoreEmbeddedWings();standalonePaint.detach();
  #endif
  if(auto* frame=titleWindow.getComponent())if(&frame->getLookAndFeel()==&centreTitleLook)frame->setLookAndFeel(previousWindowLook);
  if(graphSession.active()&&graphSessionRoute()){stopDirectPreview();processor.releaseTestNote();processor.clearOutgoingMidi();graphSessionReleaseKey();}
  processor.setGraphSessionRouting(false);
  finishGraphPerformanceDrag(nullptr,false);finishGraphSoundDrag(nullptr,false);cancelWorkspaceAudition("Editor closed");dependencyWindow.reset();deviceWindow.reset();editorViewport.setViewedComponent(nullptr,false);diagnosticViewport.setViewedComponent(nullptr,false);stopTimer();stopMonitor();if(showMulti)disconnectMulti();if(!processor.recallBusy()&&!processor.patchLive())processor.resetPerformanceProof();dirty=false;envelope.cancelDrag();cancelSds();processor.bridgeConnection().flushUiCommands();processor.stopAudition();
  processor.bridgeConnection().setListening(false);
  if(!processor.keepBridge()&&processor.bridgeConnection().requested())processor.bridgeConnection().configure(false);
  for(auto i:dragGesture)if(i>=0)processor.endGesture(i);
  if(cutoffGesture>=0)processor.endGesture(cutoffGesture);
  chooser.reset();if(input)input->stop();input.reset();setLookAndFeel(nullptr);
 }
 void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(sy85::ui::theme::chassisBottom));}
 void paintCentre(juce::Graphics& g) {
  using namespace sy85::ui::theme;
  g.fillAll(juce::Colour(chassisBottom));
  auto colour=[](uint32_t v){return juce::Colour(v);};
  const int logicalWidth=centreSurface.getWidth(),logicalHeight=centreSurface.getHeight();
  if(traceUntil)++centrePaints;
  auto bounds=centreSurface.getLocalBounds().toFloat();
  juce::ColourGradient chassis(colour(chassisTop),0.0f,0.0f,colour(chassisBottom),0.0f,float(logicalHeight),false);
  g.setGradientFill(chassis);g.fillRect(bounds);
  // Fine satin finish, not a photograph: subtle deterministic panel grain.
  for(int y=4;y<logicalHeight-4;y+=3){
   g.setColour((y%9==0?colour(silverMid):colour(keyWell)).withAlpha(.023f));
   g.drawHorizontalLine(y,4.0f,float(logicalWidth-4));
  }
  g.setColour(colour(keyWell));g.drawRect(bounds.reduced(1),1);
  g.setColour(colour(edge).withAlpha(.60f));g.drawRect(bounds.reduced(3),1);
  g.setColour(colour(silverMid).withAlpha(.23f));g.drawHorizontalLine(3,4.0f,float(logicalWidth-4));
  g.setColour(colour(keyWell).withAlpha(.65f));g.drawHorizontalLine(logicalHeight-4,4.0f,float(logicalWidth-4));
  // Top edge and the silkscreen rule separate instrument identity from controls.
  g.setColour(colour(ink).withAlpha(.10f));g.drawHorizontalLine(5,6.0f,float(logicalWidth-6));
  const float rail=float(sy85::ui::margin+sy85::ui::headerHeight+2);
  g.setColour(colour(silverMid).withAlpha(.30f));g.fillRect(float(sy85::ui::margin),rail,float(logicalWidth-2*sy85::ui::margin),1.0f);
  g.setColour(colour(keyWell));g.fillRect(float(sy85::ui::margin),rail+1.0f,float(logicalWidth-2*sy85::ui::margin),1.0f);
 }
 void paintVoiceStrips(juce::Graphics& g){
  using namespace sy85::ui::theme;
  auto colour=[](uint32_t v){return juce::Colour(v);};
  if(!showPerformance&&!showMulti&&labels[0].isVisible()&&!labels[0].getBounds().isEmpty()){
   auto bank=labels[0].getBounds().getUnion(sliders[7].getBounds()).expanded(5).withBottom(sliders[0].getBottom()+sy85::ui::cardLegend+5).toFloat();
   StudioLook::paintRecess(g,bank);
   g.setFont(StudioLook::panelFont(12.0f,juce::Font::bold));
   for(int i=0;i<8;++i){
    auto col=labels[i].getBounds().getUnion(sliders[i].getBounds());
    const bool assigned=visibleIds[i]>=0;
    const bool focus=assigned&&visibleIds[i]==selected;
    auto strip=col.toFloat().expanded(3.0f,1.0f).withBottom(bank.getBottom()-3.0f);
    juce::ColourGradient stripFill(colour(focus?channelSelected:surface).brighter(.025f),strip.getX(),strip.getY(),
      colour(focus?channelSelected:bg).darker(.07f),strip.getX(),strip.getBottom(),false);
    g.setGradientFill(stripFill);g.fillRoundedRectangle(strip,4.0f);
    g.setColour(colour(focus?selectionEdge:edge).withAlpha(focus?.85f:.32f));g.drawRoundedRectangle(strip,4.0f,.8f);
    if(focus){
     g.setColour(colour(lampOn));g.fillRoundedRectangle(juce::Rectangle<float>(strip.getX()+8.0f,strip.getY(),strip.getWidth()-16.0f,2.0f),1.0f);
    }
    g.setColour(!assigned?StudioLook::edge():visibleIds[i]==selected?StudioLook::accent():StudioLook::muted());
    g.drawText("CS "+juce::String(i+1),col.getX(),sliders[i].getBottom(),col.getWidth(),sy85::ui::cardLegend,juce::Justification::centred);
   }
  }
 }
 void layoutDiagnostics(){
  diagnosticLayoutDirty=false;
  const bool direct=processor.usesDirectPorts(),bridge=bridgeMode();
  routing.setVisible(true);inputs.setVisible(direct);outputs.setVisible(direct);bridgeSettings.setVisible(bridge);refresh.setVisible(direct||bridge);
  parameter.setVisible(!showPerformance&&!showMulti);cutoff.setVisible(!showPerformance&&!showMulti);
  const int titleHeight=processor.workspace.detachedSides?0:28;
  diagnosticTitle.setVisible(titleHeight>0);
  int required=titleHeight+32+8+(direct?64:0)+((direct||bridge)?32:0)+32+32+32+((!showPerformance&&!showMulti)?64:0)+32+220+18;
  const int bar=required>diagnosticViewport.getHeight()?diagnosticViewport.getScrollBarThickness():0;
  diagnosticBody.setSize(std::max(1,diagnosticViewport.getWidth()-bar),std::max(required,diagnosticViewport.getHeight()));
  auto r=diagnosticBody.getLocalBounds().reduced(7);diagnosticTitle.setBounds(r.removeFromTop(titleHeight));
  routing.setBounds(r.removeFromTop(32).reduced(1));
  if(direct){inputs.setBounds(r.removeFromTop(32).reduced(1));outputs.setBounds(r.removeFromTop(32).reduced(1));}
  if(bridge||direct){auto row=r.removeFromTop(32);if(bridge)bridgeSettings.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(1));refresh.setBounds(row.reduced(1));}
  r.removeFromTop(4);
  auto toggles=r.removeFromTop(32);followSynth.setBounds(toggles.removeFromLeft(toggles.getWidth()/2).reduced(1));autoExit.setBounds(toggles.reduced(1));
  remoteExitButton.setBounds(r.removeFromTop(32).reduced(1));exitDelay.setBounds(r.removeFromTop(32).reduced(1));
  if(!showPerformance&&!showMulti){parameter.setBounds(r.removeFromTop(32).reduced(1));cutoff.setBounds(r.removeFromTop(32).reduced(1));}
  r.removeFromTop(4);
  auto row=r.removeFromTop(32);
  for(auto* b:{&rxLog,&txLog})b->setBounds(row.removeFromLeft(38).reduced(1));
  for(auto* b:{&pauseLog,&copyLog,&clear}){const int n=b==&pauseLog?3:b==&copyLog?2:1;b->setBounds(row.removeFromLeft(row.getWidth()/n).reduced(1));}
  log.setBounds(r.reduced(1,3));
 }
 void resized() override{
  if(traceUntil)++resizeEvents;
  if(!batchingWings)layoutWorkspace(false);
 }
 void layoutBrowser(){
  const bool context=showGraphWorkspace&&!showLibrary&&!showSamples&&contextBrowser.contextual();
  hardwareBrowser.setBounds(browserSurface.getLocalBounds());contextBrowser.setBounds(browserSurface.getLocalBounds());
  hardwareBrowser.setVisible(showSlots&&!context);contextBrowser.setVisible(showSlots&&context);
 }
 void syncContextBrowser(){
  if(dependencyWindow)dependencyWindow->setSongSnapshots(songCatalog.snapshots());
  if(dependencyWindow&&showGraphWorkspace&&!showLibrary&&!showSamples)
   contextBrowser.setContext(dependencyWindow->browserContext());
  else contextBrowser.setContext({});
  layoutBrowser();
 }
 void setSideVisibility(){
  const bool placeholders=processor.workspace.reserveSides;
  browserSurface.showPlaceholder(placeholders&&!showSlots);
  midiSurface.showPlaceholder(placeholders&&!showLog);
  syncContextBrowser();leftDivider.setVisible(showSlots);
  diagnosticViewport.setVisible(showLog);rightDivider.setVisible(showLog);
 }
 void layoutWorkspace(bool wingsOnly){
  using namespace sy85::ui;
  if(getWidth()<=0||getHeight()<=0)return;
  const auto columns=contentColumns(processor.workspace);
  logicalWidth=columns.total();
  const int centre=layoutCentre(getWidth(),logicalWidth,processor.workspace.width,wingsOnly);
  const auto previousScale=panelScale;
  panelScale=double(centre)/workspaceMinWidth;
  logicalHeight=std::max(1,getHeight()*workspaceMinWidth/centre);
  if(viewportReady&&!wingsOnly){processor.workspace.width=centre;processor.workspace.height=getHeight();}
  if(!wingsOnly||previousScale!=panelScale)for(auto* child:getChildren()){
   if(dynamic_cast<juce::ResizableCornerComponent*>(child))continue;
   child->setTransform(juce::AffineTransform::scale(float(panelScale)));
  }
  const auto centreRect=juce::Rectangle<int>(columns.left(),0,columns.editorWidth,logicalHeight);
  const bool reuseCentre=viewportReady&&wingsOnly&&previousScale==panelScale
      &&centreSurface.getWidth()==centreRect.getWidth()&&centreSurface.getHeight()==centreRect.getHeight();
  centreSurface.setBounds(centreRect);
  auto r=juce::Rectangle<int>(0,0,logicalWidth,logicalHeight).reduced(margin);
  if(viewportReady){
  #if JUCE_WINDOWS
  if(processor.workspace.detachedSides){
   if(browserSurface.getParentComponent()==this){browserSurface.setVisible(false);leftDivider.setVisible(false);}
   if(midiSurface.getParentComponent()==this){midiSurface.setVisible(false);rightDivider.setVisible(false);}
   if(!wingsOnly)diagnosticLayoutDirty=true;
   syncDetachedWings(!wingsOnly);
  }else
  #endif
  {
  auto browserArea=r.removeFromLeft(columns.browserWidth);auto leftEdge=r.removeFromLeft(columns.leftDivider);
  auto diagnosticsArea=r.removeFromRight(columns.diagnosticsWidth);auto rightEdge=r.removeFromRight(columns.rightDivider);
  browserSurface.setVisible(columns.browserWidth>0);
  midiSurface.setVisible(columns.diagnosticsWidth>0);
  if(columns.browserWidth>0){
   browserSurface.setBounds(browserArea);
   layoutBrowser();
   leftDivider.setBounds(leftEdge);
  }
  if(columns.diagnosticsWidth>0){
   midiSurface.setBounds(diagnosticsArea);
   const auto diagnosticBounds=midiSurface.getLocalBounds();
   const bool reuseDiagnostics=wingsOnly&&!diagnosticLayoutDirty&&diagnosticViewport.getLocalBounds()==diagnosticBounds;
   diagnosticViewport.setBounds(diagnosticBounds);
   rightDivider.setBounds(rightEdge);
   if(!reuseDiagnostics)layoutDiagnostics();
  }else if(!wingsOnly)diagnosticLayoutDirty=true;
  setSideVisibility();
  }
  }
  if(reuseCentre)return;
  r=juce::Rectangle<int>(0,0,columns.editorWidth,logicalHeight).reduced(margin);
  auto heading=r.removeFromTop(headerHeight);
  auto identity=heading.removeFromLeft(headerIdentityWidth).reduced(2,0);title.setBounds(identity.removeFromTop(33));versionLabel.setBounds(identity.removeFromTop(12).withTrimmedLeft(2));
  const int slotWidth=std::min(120,std::max(75,heading.getWidth()/5));
  const bool graphVisible=showGraphWorkspace&&!showLibrary&&!showSamples;
  // Keep just the utility menu in the graph header; Browser is permanently docked. A back
  // button appears only when using a secondary/advanced tool.
  modeLabel.setVisible(!graphVisible);
  modeLabel.setText(showLibrary?"LIBRARIAN":showSamples?"SAMPLE TOOLS":
                    showMulti?"ADVANCED | SONG":showPerformance?"ADVANCED | PERFORMANCE":"ADVANCED | VOICE",juce::dontSendNotification);
  if(!graphVisible){
   auto back=heading.removeFromLeft(slotWidth);
   graphWorkspaceButton.setVisible(true);graphWorkspaceButton.setBounds(back.withTrimmedTop(headerModeLabelHeight).reduced(2,1));
   modeLabel.setBounds(heading.removeFromLeft(std::min(200,heading.getWidth()/2)).reduced(4,0));
  }else graphWorkspaceButton.setVisible(false);
  graphWorkspaceButton.setToggleState(false,juce::dontSendNotification);
  hardwareEditorButton.setVisible(false);diagnostics.setVisible(false);libraryButton.setVisible(false);sampleTools.setVisible(false);
  const auto actionRow=[](juce::Rectangle<int> slot){return slot.withTrimmedTop(headerModeLabelHeight).reduced(2,1);};
  patchActions.setBounds(actionRow(heading.removeFromRight(slotWidth)));
  patchesButton.setVisible(false);patchesButton.setBounds(0,0,0,0);
  r.removeFromTop(spacing);
  auto row=r.removeFromTop(transportHeight);
  bridgeStatus.setBounds(row.removeFromLeft(std::min(400,row.getWidth()/2)).reduced(2));
  if(processor.isNative()){auditionStop.setBounds(row.removeFromRight(144).reduced(2));modeStatus.setBounds(row.removeFromRight(145).reduced(2,4));}
  patchStatus.setBounds(row.reduced(2));r.removeFromTop(spacing);
  if(!viewportReady){lcd.setBounds(r.removeFromTop(voiceHeight));return;}
  const bool editing=!graphVisible&&!showLibrary&&!showSamples;
  editorViewport.setVisible(editing);lcd.setVisible(editing);
  librarian.setVisible(showLibrary);samplePage.setVisible(showSamples);
  if(dependencyWindow){
   dependencyWindow->setVisible(graphVisible);
   if(graphVisible){dependencyWindow->setBounds(r);return;}
  }
  if(showLibrary){librarian.setBounds(r);return;}
  if(showSamples){
   samplePage.setBounds(r);
   auto panel=samplePage.getLocalBounds().reduced(24,10);
   sampleHeading.setBounds(panel.removeFromTop(38));
   auto fields=panel.removeFromTop(44);
   sampleNumber.setBounds(fields.removeFromLeft(fields.getWidth()/2).reduced(5));
   sampleDevice.setBounds(fields.reduced(5));
   auto buttons=panel.removeFromTop(46);
   sampleReceive.setBounds(buttons.removeFromLeft(260).reduced(4));
   sampleCancel.setBounds(buttons.removeFromLeft(180).reduced(4));
   auditionStart.setBounds(buttons.removeFromLeft(250).reduced(4));
   sampleSave.setBounds(buttons.reduced(4));
   sampleState.setBounds(panel.removeFromTop(42));return;
  }
  lcd.setBounds(r.removeFromTop(voiceHeight).reduced(1));r.removeFromTop(spacing);
  const bool reuseBody=wingsOnly&&previousScale==panelScale
      &&editorViewport.getWidth()==r.getWidth()&&editorViewport.getHeight()==r.getHeight();
  editorViewport.setBounds(r);
  if(reuseBody)return;
  const int bodyHeight=showMulti?sy85::ui::MultiPanel::bodyHeight:workspaceBodyHeight(showPerformance,effectsVisible(),showWaves,showEnvelope);
  const int bar=bodyHeight>r.getHeight()?editorViewport.getScrollBarThickness():0;
  const int bodyWidth=workspaceContentWidth(r.getWidth(),bar+4);
  scrollBody.setSize(bodyWidth,std::max(r.getHeight(),bodyHeight));
  r=juce::Rectangle<int>(0,0,bodyWidth,bodyHeight).reduced(4,0);
  r.removeFromTop(spacing);
  if(showMulti){multiPanel.setBounds(r.reduced(3,2));scrollBody.repaint();return;}
  if(showPerformance){

   performancePanel.setBounds(r.reduced(3,2));
   scrollBody.repaint();return;
  }
  // Original panel hierarchy: page keys, full-width display, then eight
  // aligned function keys and continuous sliders. Auxiliary software panels
  // live below the instrument rather than separating the keys from the LCD.
  auto tabs=r.removeFromTop(tabsHeight);
  for(int i=0;i<11;++i)sectionButtons[i].setBounds(tabs.removeFromLeft(tabs.getWidth()/(11-i)).reduced(2));
  r.removeFromTop(spacing);

  const int w=r.getWidth()/channelCount;
  auto bankArea=r.removeFromTop(cardHeight);
  auto panel=juce::Rectangle<int>(w*channelCount,bankArea.getHeight()).withCentre(bankArea.getCentre());
  for(int j=0;j<channelCount;++j){
   auto col=panel.removeFromLeft(w).reduced(cardInset);
   labels[j].setBounds(col.removeFromTop(cardLabel));
   functions[j].setBounds(col.removeFromTop(cardSelect).reduced(13,1));
   col.removeFromBottom(cardLegend);
   sliders[j].setBounds(col);
  }
  r.removeFromTop(spacing);
  auto tools=r.removeFromTop(toolsHeight);
  compare.setBounds(tools.removeFromLeft(158).reduced(2,1));
  waveButton.setBounds(tools.removeFromRight(126).reduced(2,1));
  if(graphButton.isVisible())graphButton.setBounds(tools.removeFromRight(138).reduced(2,1));
  if(pitchKnobs.isVisible())pitchKnobs.setBounds(tools.removeFromRight(126).reduced(2,1));
  r.removeFromTop(spacing);
  if(effectsVisible())voiceEffects.setBounds(r.removeFromTop(effectsHeight).reduced(3,2));
  if(showWaves){waveBrowser.setBounds(r.removeFromTop(waveBrowserHeight).reduced(3,2));}
  if(showEnvelope){envelope.setBounds(r.removeFromTop(envelopeHeight).reduced(3,2));}
  scrollBody.repaint();
 }

};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
