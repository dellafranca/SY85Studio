#include "StudioCore/GraphToolsPolicy.h"
#include "StudioCore/LegacyProject.h"
#include "StudioCore/HierarchyPresentation.h"
#include "StudioCore/PatchBackup.h"
#include "StudioCore/GraphInspectorNavigation.h"
#include "StudioCore/GraphStoredPatch.h"
#include "StudioCore/GraphModeProbe.h"
#include "StudioCore/GraphEditSession.h"
#include "StudioCore/PerformanceParameters.h"
#include "StudioCore/TrackParameters.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;
using namespace sy85::studio::presentation;
namespace m=sy85::multi;
namespace pf=sy85::pf;
static Bytes frame(std::string kind,int size,int bank,int slot){
 Bytes b(size);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(size-8)/128;b[5]=(size-8)%128;
 std::string h="LM  0065"+kind;std::copy(h.begin(),h.end(),b.begin()+6);b[30]=uint8_t(bank);b[31]=uint8_t(slot);b.back()=0xf7;
 m::checksum(b);return b;
}
static void name(Bytes& raw,std::string text){std::fill(raw.begin()+105,raw.begin()+113,' ');std::copy(text.begin(),text.end(),raw.begin()+105);m::checksum(raw);}
static Bytes performance(int bank,int slot){
 auto b=frame("PF",pf::wireSize,bank,slot);name(b,"My Combo");
 for(int l=0;l<4;++l){auto i=pf::layerOffset(l);b[i+2]=uint8_t(l<2);b[i+4]=90;b[i+6]=64;b[i+7]=32;b[i+12]=0;b[i+13]=127;b[i+14]=1;b[i+15]=127;}
 b[pf::layerOffset(1)+1]=0x10; // factory-reference alias: never resolve as internal
 m::checksum(b);assert(pf::layout(b));return b;
}
static Bytes multi(){
 auto b=frame("MU",m::wireSize,0,1);name(b,"My Song");
 for(int i=0;i<16;++i){m::put(b,i,1,i==1?0x80:i==0?0xc0:0x40);m::put(b,i,2,100);m::put(b,i,3,64);m::put(b,i,4,64);m::put(b,i,5,32);}
 m::checksum(b);assert(m::valid(b));return b;
}
static void add(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
int main(int argc,char** argv){
 // Tools are contextual; graph drafts and pinned roots cannot expose native
 // read/send/file actions. A saved root can return to hardware without MIDI.
 {
  using A=GraphReadAction;
  constexpr ToolsContext live{true,true,false,true,true};
  static_assert(nativeTools(live)&&!returnToGraph(live));
  static_assert(graphReadAction(live,true,true,false)==A::read);
  static_assert(graphReadAction(live,true,false,true)==A::confirmSong);
  static_assert(graphReadAction(live,false,true,true)==A::none);
  constexpr ToolsContext draft{true,true,true,true,true};
  static_assert(!nativeTools(draft)&&graphReadAction(draft,true,true,true)==A::none);
  constexpr ToolsContext pinned{true,true,false,false,true};
  static_assert(!nativeTools(pinned)&&graphReadAction(pinned,true,true,true)==A::followHardware);
  constexpr ToolsContext stale{true,true,false,true,false};
  static_assert(!nativeTools(stale)&&graphReadAction(stale,true,true,true)==A::none);
  constexpr ToolsContext report{true,false,false,true,true};
  static_assert(returnToGraph(report)&&graphReadAction(report,true,true,true)==A::none);
  constexpr ToolsContext advanced{false,false,false,false,false};
  static_assert(returnToGraph(advanced)&&nativeTools(advanced)&&graphReadAction(advanced,true,true,true)==A::none);
 }

 // Selecting a missing patch causes at most one read attempt, after a
 // stable visit and only while the existing read authority is available.
 {
  const StoredReadTarget a{{dep::Kind::voice,0,8},false,1,7};
  const StoredReadTarget b{{dep::Kind::voice,0,9},false,2,7};
  AutoStoredRead autoRead;
  autoRead.observe(a,100);assert(autoRead.waiting(100)&&!autoRead.take(299,true));
  autoRead.observe(b,299);assert(!autoRead.take(300,true)); // rapid selection
  assert(!autoRead.take(499,false));
  autoRead.observe(b,650);assert(autoRead.take(650,true)==b);
  assert(!autoRead.take(700,true)&&!autoRead.waiting(700));
  autoRead.observe(b,5000);assert(!autoRead.take(5000,true)); // no loop on failure
  autoRead.observe(std::nullopt,5100);assert(!autoRead.take(5500,true));
  autoRead.observe(a,5500);autoRead.markAttempt(a,5550); // manual read
  assert(!autoRead.take(5800,true));
  auto revisit=a;revisit.visit++;autoRead.observe(revisit,6000);
  assert(autoRead.take(6200,true)==revisit);
  auto reconnect=revisit;reconnect.epoch++;autoRead.observe(reconnect,7000);
  assert(!autoRead.take(17000,true)&&!autoRead.waiting(17000)); // bounded busy wait
  autoRead.observe(std::nullopt,18000);
  autoRead.observe(reconnect,19000);assert(autoRead.take(19200,true)==reconnect);
 }
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);Bytes voice((std::istreambuf_iterator<char>(f)),{});
 assert(sy85::validSessionVoice(voice));voice[30]=0;voice[31]=0;name(voice,"My Voice");
 auto live=voice;live[30]=127;name(live,"LiveEdit");
 auto pfStored=performance(0,0),pfLive=performance(127,0),mu=multi();
 // Read-only physical mode excursion. Every outbound frame is checked
 // byte-for-byte against the two remote keys and four read requests.
 {
  using P=GraphModeProbe::Phase;
  auto ss=frame("SS",68,0,0);ss[37]=mu[31];m::checksum(ss);
  auto wrongSS=ss;wrongSS[37]=0;m::checksum(wrongSS);
  auto changedMU=mu;m::put(changedMU,0,2,101);m::checksum(changedMU);
  for(bool perf:{false,true}){
   for(int failure=0;failure<5;++failure){
    GraphModeProbe probe;std::vector<Bytes> sent;
    auto send=[&](const Bytes& b){assert(sy85::allowedBridgeTx(b));sent.push_back(b);return true;};
    assert(probe.begin(perf,mu,100));
    for(uint64_t now=100;now<20000&&probe.active();now+=100){
     probe.tick(now,true,true,send);
     switch(probe.phase()){
      case P::preSetupReply:assert(probe.receive(failure==1?wrongSS:ss,now));break;
      case P::preMixerReply:assert(probe.receive(failure==2?changedMU:mu,now));break;
      case P::patchReply:
       if(failure!=3)assert(probe.receive(perf?pfLive:live,now));break;
      case P::postSetupReply:assert(probe.receive(ss,now));break;
      case P::postMixerReply:assert(probe.receive(failure==4?changedMU:mu,now));break;
      default:break;
     }
    }
    assert(!probe.active()&&probe.verified()==(failure==0));
    const std::vector<Bytes> expected{sy85::songsetup::request(),m::request(mu[31]),
      sy85::remotePatchMode(perf,true),sy85::remotePatchMode(perf,false),
      perf?pf::request():sy85::requestVoice(),sy85::remoteSong(true),sy85::remoteSong(false),
      sy85::songsetup::request(),m::request(mu[31])};
    assert(sent.size()==size_t(failure==1?1:failure==2?2:failure==3?5:9));
    assert(std::equal(sent.begin(),sent.end(),expected.begin()));
    assert(probe.switched()==(failure!=1&&failure!=2));
    if(failure==0)assert(probe.buffer()==(perf?pfLive:live)&&!probe.held());
   }
  }
  GraphModeProbe probe;assert(probe.begin(false,mu,100));
  probe.tick(100,false,true,[](const Bytes&){assert(false);return true;});
  assert(probe.phase()==P::failed&&!probe.switched());
 }
 // Temporary graph session: freshly address-check graph data, backup exact
 // prior buffer before writing, send only live allowlisted deltas, verify
 // edited data before restore, then verify original buffer/Song/mixer.
 {
  using P=GraphEditSession::Phase;using F=sy85::pf::Field;
  auto ss=frame("SS",68,0,0);ss[37]=mu[31];m::checksum(ss);
  auto changed=mu;m::put(changed,0,2,101);m::checksum(changed);
  for(bool perf:{false,true})for(int failure=0;failure<(perf?10:9);++failure){
   GraphEditSession session;
   auto stored=perf?pfStored:voice;
   auto original=perf?pfLive:live;
   auto candidate=perf?pf::editBuffer(stored):sy85::editVoice(stored,stored[211]);
   // Force a distinct, valid original for both modes.
   if(perf)original=pf::changeCommon(original,0,72);
   const auto slot=*dep::address(stored);
   assert(session.begin({slot,stored,perf?Bytes{}:pfStored},mu,100));
   int writes=0,backups=0,kept=0,closeReads=0,splitStep=0;bool exercised=false;
   Bytes physical=original;
   auto send=[&](const Bytes& b){
    assert(sy85::allowedBridgeTx(b));
    if(b.size()==239||b.size()==pf::wireSize){assert(b[30]==127&&b[31]==0&&backups==1);physical=b;++writes;}
    else if(b.size()==11&&b[4]==2){
     bool found=false;for(auto& p:sy85::parameters)if(p.number==128*b[6]+b[7]){sy85::updateParameter(physical,p,b[9]);found=true;break;}assert(found);++writes;
    }else if(b.size()==11&&b[4]==1){auto f=pf::parseLive(b);assert(f);pf::putWire(physical,pf::liveFields[f->field],f->value);pf::checksum(physical);assert(pf::layout(physical));++writes;}
    return true;
   };
   auto backup=[&](const Bytes& b){assert(b==original);++backups;return failure!=2;};
   auto keep=[&](const Bytes& b){assert(b==physical&&b==session.desired());++kept;return failure!=5;};
   for(uint64_t now=100;now<45000&&session.active();now+=100){
    session.tick(now,true,true,send,backup,keep);
    switch(session.phase()){
     case P::preSetupReply:assert(session.receive(ss,now));break;
     case P::preMixerReply:assert(session.receive(mu,now));break;
     case P::parentReply:{auto bad=pf::changeCommon(pfStored,0,62);assert(session.receive(failure==1?bad:pfStored,now));break;}
     case P::targetReply:{auto bad=stored;name(bad,"Mismatch");assert(session.receive(failure==1?bad:stored,now));break;}
     case P::captureReply:assert(session.receive(original,now));break;
     case P::stageReply:assert(physical==candidate);assert(session.receive(failure==3?original:physical,now));break;
     case P::live:
      if(failure==9&&session.editing()){
       assert(perf);
       if(physical!=session.desired())break;
       if(splitStep==0){
        assert(session.keyRange(0,12,24));assert(!session.keyRange(2,12,24));++splitStep;
       }else if(splitStep==1){
        auto before=session.desired();assert(session.beginGesture(before));
        assert(session.keyRange(0,65,80)&&session.keyRange(0,70,85));session.endGesture();++splitStep;
       }else if(splitStep==2){
        assert(pf::value(physical,0,F::noteLow)==70&&pf::value(physical,0,F::noteHigh)==85);
        assert(session.history(false));++splitStep;
       }else if(splitStep==3){
        assert(pf::value(physical,0,F::noteLow)==12&&pf::value(physical,0,F::noteHigh)==24);
        assert(session.history(true));++splitStep;
       }else{
        assert(pf::value(physical,0,F::noteLow)==70&&pf::value(physical,0,F::noteHigh)==85);
        assert(session.close(now));++splitStep;
       }
       break;
      }
      if(!exercised&&session.editing()){
       exercised=true;assert(session.desired()==candidate&&session.beginGesture(candidate));
       if(perf){assert(session.perf({-1,0},64)&&session.perf({-1,0},57));}
       else{assert(session.voice(soundParameterIndex(139),65)&&session.voice(soundParameterIndex(139),73));}
       session.endGesture();assert(session.canHistory(false)&&session.history(false)&&session.desired()==candidate);
       assert(session.history(true)&&session.desired()!=candidate);
       assert(session.close(now)&&!session.editing());
      }
      break;
     case P::closeReply:{
      assert(physical==session.desired());++closeReads;
      auto stale=candidate;
      const auto& response=failure==4?original:
       (failure==7&&closeReads==1)||failure==8?stale:physical;
      assert(session.receive(response,now));
      if(session.phase()==P::closeRead){
       // A duplicate is not a response to the as-yet-unsent retry.
       assert(session.receive(response,now+1)&&session.phase()==P::closeRead);
      }
      break;
     }
     case P::restoreReply:assert(physical==original);assert(session.receive(physical,now));break;
     case P::postSetupReply:assert(session.receive(ss,now));break;
     case P::postMixerReply:assert(session.receive(failure==6?changed:mu,now));break;
     default:break;
    }
   }
   assert(!session.active()&&session.verified()==(failure==0||failure==7||failure==9));
   if(failure==0||failure==7||failure==9){assert(physical==original&&backups==1&&kept==1&&writes>=3&&session.restored());}
   if(failure==9)assert(splitStep==5&&closeReads==1&&writes>=10);
   if(failure==7){assert(closeReads==2&&session.readbackReport().find("Close read-only retries: 1")!=std::string::npos);}
   if(failure==4||failure==8){
    assert(closeReads==3&&writes==2&&!kept&&!session.restored());
    auto report=session.readbackReport();
    assert(report.find("Close read-only retries: 2")!=std::string::npos&&report.find("Expected: ")!=std::string::npos&&report.find("Received: ")!=std::string::npos);
    if(!perf)assert(report.find("Filter cutoff")!=std::string::npos);
   }
   if(failure==1)assert(!session.switched()&&!writes&&!backups);
   if(failure==2)assert(!writes&&backups==1);
   if(failure==3||failure==4)assert(!kept&&!session.restored());
   if(failure==5)assert(kept==1&&!session.restored());
   if(failure==6)assert(session.restored());
  }
 }
 // Project preview auditions the modified exact edit buffer, not its
 // stored address. Full PF preview checks every enabled Voice first.
 {
  using P=GraphEditSession::Phase;
  auto ss=frame("SS",68,0,0);ss[37]=mu[31];m::checksum(ss);
  auto changed=sy85::waves::stage(voice,12);
  auto candidate=sy85::editVoice(changed,changed[211]);
  auto pf=pfLive;pf[pf::layerOffset(1)+2]=0;m::checksum(pf);
  auto invalidPerf=GraphPreviewCandidate{pfLive,{voice,voice}};
  assert(!validGraphPreview(invalidPerf));
  // Missing internal Voice reference: read the exact slot, but never
  // accept an unexpected address or a non-preset/unsupported Voice.
  GraphPreviewCandidate reference{pf,{}};reference.referenceLayers=1;
  assert(validGraphPreview(reference));
  for(bool wrongSlot:{false,true}){
   GraphEditSession session;assert(session.beginPreview(reference,mu,100)&&session.hardwareReferences());
   auto wrong=voice;wrong[31]=1;m::checksum(wrong);
   unsigned requests=0;
   for(uint64_t now=100;now<10000&&session.active()&&!session.switched();now+=100){
    session.tick(now,true,true,[&](const Bytes& b){assert(sy85::allowedBridgeTx(b));if(b==dep::storedRequest({dep::Kind::voice,0,0}))++requests;return true;},
     [](const Bytes&){assert(false);return false;},[](const Bytes&){assert(false);return false;});
    if(session.phase()==P::preSetupReply)assert(session.receive(ss,now));
    else if(session.phase()==P::preMixerReply)assert(session.receive(mu,now));
    else if(session.phase()==P::dependencyReply)assert(session.receive(wrongSlot?wrong:voice,now));
   }
   assert(requests==1&&session.switched()!=wrongSlot&&session.dependencyMismatch()==wrongSlot&&!session.written());
  }
  // Same-mode browsing retains ONE original backup and mode switch.
  // A stale edit buffer prevents any new write. Return restores the original,
  // not the preceding preview; a repeated identical Voice needs no write.
  for(bool perf:{false,true})for(bool mismatch:{false,true}){
   auto first=GraphPreviewCandidate{perf?pf:candidate,perf?std::vector<Bytes>{voice}:std::vector<Bytes>{}};
   auto second=first;
   if(perf){second.buffer[115]=second.buffer[115]==80?81:80;pf::checksum(second.buffer);}
   else {auto secondWave=sy85::waves::stage(voice,14);second.buffer=sy85::editVoice(secondWave,secondWave[211]);}
   assert(validGraphPreview(first)&&validGraphPreview(second)&&first.buffer!=second.buffer);
   GraphEditSession session;assert(session.beginPreview(first,mu,100));
   Bytes original=perf?pfLive:live,physical=original;
   int backups=0,writes=0,modePresses=0,songPresses=0,plays=0;
   auto send=[&](const Bytes& b){
    assert(sy85::allowedBridgeTx(b));
    if(b==sy85::remotePatchMode(perf,true))++modePresses;
    if(b==sy85::remoteSong(true))++songPresses;
    if(b.size()==239||b.size()==pf::wireSize){assert(b[30]==127&&b[31]==0);physical=b;++writes;}
    return true;
   };
   for(uint64_t now=100;now<30000&&session.active();now+=100){
    session.tick(now,true,true,send,[&](const Bytes& b){assert(b==original);++backups;return true;},
     [](const Bytes&){assert(false);return false;});
    switch(session.phase()){
     case P::preSetupReply:case P::postSetupReply:assert(session.receive(ss,now));break;
     case P::preMixerReply:case P::postMixerReply:assert(session.receive(mu,now));break;
     case P::dependencyReply:assert(session.receive(voice,now));break;
     case P::captureReply:assert(session.receive(original,now));break;
     case P::stageReply:assert(session.receive(physical,now));break;
     case P::repeatReply:assert(session.receive(mismatch?original:physical,now));break;
     case P::live:if(session.editing()){
      if(plays==0){
       assert(session.desired()==first.buffer);++plays;
       if(!perf){assert(session.repeatPreview(first,now)&&session.editing());}
       assert(!session.repeatPreview(GraphPreviewCandidate{perf?candidate:pf,perf?std::vector<Bytes>{}:std::vector<Bytes>{voice}},now));
       assert(session.repeatPreview(second,now));
      }else{assert(session.desired()==second.buffer);++plays;assert(session.close(now));}
     }break;
     case P::closeReply:case P::restoreReply:assert(session.receive(physical,now));break;
     default:break;
    }
   }
   assert(!session.active()&&backups==1&&modePresses==1);
   if(mismatch)assert(!session.verified()&&writes==1&&songPresses==0&&plays==1);
   else assert(session.verified()&&session.restored()&&physical==original&&writes==3&&songPresses==1&&plays==2);
  }
  for(bool perf:{false,true})for(int failure=0;failure<4;++failure){
   if(!perf&&failure==1)continue;
   GraphPreviewCandidate selected{perf?pf:candidate,perf?std::vector<Bytes>{voice}:std::vector<Bytes>{}};
   assert(validGraphPreview(selected));
   GraphEditSession session;assert(session.beginPreview(selected,mu,100)&&session.previewOnly());
   auto original=perf?pfLive:live;
   Bytes physical=original;
   int backups=0,writes=0,notes=0;bool played=false;int reads=0;
   auto send=[&](const Bytes& b){
    assert(sy85::allowedBridgeTx(b));
    if(b.size()==239||b.size()==pf::wireSize){assert(b[30]==127&&b[31]==0&&backups==1);physical=b;++writes;}
    if(b==dep::storedRequest({dep::Kind::voice,0,0}))++reads;
    return true;
   };
   for(uint64_t now=100;now<30000&&session.active();now+=100){
    session.tick(now,true,true,send,[&](const Bytes& raw){assert(raw==original);++backups;return failure!=2;},
     [](const Bytes&){assert(false);return false;});
    switch(session.phase()){
     case P::preSetupReply:assert(session.receive(ss,now));break;
     case P::preMixerReply:assert(session.receive(mu,now));break;
     case P::dependencyReply:assert(session.receive(failure==1?changed:voice,now));break;
     case P::captureReply:assert(session.receive(original,now));break;
     case P::stageReply:assert(physical==selected.buffer);assert(session.receive(failure==3?original:physical,now));break;
     case P::live:if(session.editing()&&!played){
      assert(session.desired()==selected.buffer&&physical==selected.buffer);
      assert(!session.beginGesture(physical)&&!session.voice(soundParameterIndex(139),47)&&!session.perf({-1,0},70)&&!session.canHistory(false));
      if(!perf)assert(sy85::waves::reference(physical).number==12);
      ++notes;played=true;assert(session.close(now));
     }break;
     case P::closeReply:assert(session.receive(physical,now));break;
     case P::restoreReply:assert(physical==original&&session.receive(physical,now));break;
     case P::postSetupReply:assert(session.receive(ss,now));break;
     case P::postMixerReply:assert(session.receive(mu,now));break;
     default:break;
    }
   }
   assert(!session.active()&&session.verified()==(failure==0));
   if(failure==0)assert(backups==1&&writes==2&&notes==1&&session.restored()&&physical==original);
   if(failure==1)assert(reads==1&&session.dependencyMismatch()&&!session.switched()&&!writes&&!backups);
   if(failure==2)assert(!writes&&!notes);
   if(failure==3)assert(writes==1&&!notes&&!session.restored());
   if(!perf)assert(reads==0);
  }
 }
 const dep::Slot voiceSlot{dep::Kind::voice,0,0},pfSlot{dep::Kind::performance,0,0};
 assert(dep::matchesStoredReply(voice,voiceSlot)&&dep::matchesStoredReply(pfStored,pfSlot));
 assert(!dep::matchesStoredReply(live,voiceSlot)&&!dep::addressedPatchFrame(live));
 assert(!dep::matchesStoredReply(voice,pfSlot)&&!dep::matchesStoredReply(voice,voiceSlot,1));
 auto invalid=voice;invalid[211]^=1;assert(!dep::matchesStoredReply(invalid,voiceSlot));
 auto other=voice;other[31]=1;m::checksum(other);assert(!dep::matchesStoredReply(other,voiceSlot));
 assert(dep::addressedPatchFrame(other)&&!sy85::allowedBridgeTx(other));
 assert(dep::patchDumpFrame(live)&&!dep::addressedPatchFrame(live));
 auto fresh=dep::appendStoredReply({},voice,voiceSlot);assert(fresh&&*fresh==voice);
 assert(!dep::appendStoredReply(*fresh,voice,voiceSlot)&&!dep::appendStoredReply(*fresh,other,voiceSlot));
 auto combined=dep::appendStoredReply(*fresh,pfStored,pfSlot);assert(combined&&dep::validArchive(*combined));
 assert(dep::missingStoredSlot({},voiceSlot)&&!dep::missingStoredSlot(*fresh,voiceSlot));

 Bytes backup;add(backup,voice);add(backup,pfStored);add(backup,voice);
 auto summary=patchBackupSummary(backup);assert(summary&&summary->records==3&&summary->slots==2&&summary->ambiguous==0);
 assert(!sy85::allowedBridgeTx(backup));assert(!dep::importBackup(live));
 for(int mode=0;mode<3;++mode){
  auto before=sy85::encodeProjectState(true,live,pfLive,mode==1,mu,mode==2);
  assert(mayReplacePatchBackup(before,before,backup,true,false));
  assert(!mayReplacePatchBackup(before,before,backup,false,false));
  assert(!mayReplacePatchBackup(before,before,backup,true,true));
  assert(!mayReplacePatchBackup(before,before,live,true,false));
  auto after=sy85::encodeProjectState(true,live,pfLive,mode==1,mu,mode==2,backup);
  assert(!mayReplacePatchBackup(before,after,backup,true,false));
  auto state=sy85::decodeProjectState(after);assert(state&&state->voice==live&&state->performance==pfLive&&state->multi==mu&&state->multiBackup==backup);
  assert(state->performanceActive==(mode==1)&&state->multiActive==(mode==2));
  auto prior=preserveLegacyProject(before),p=preserveLegacyProject(after);assert(prior&&p);
  if(mode==1){
   HierarchyView unresolved(*prior);assert(unresolved.selectLayer(0));
   assert(selectedStoredPatch(unresolved,false)==voiceSlot);
   auto b=unresolved.branch();auto* missing=unresolved.node(b.sound);assert(missing&&missing->origin.unresolved&&missing->origin.native.empty());
   assert(shortName(unresolved,b.sound).find("(factory)")!=std::string::npos);
   assert(assetStatus(unresolved,b.sound)=="Factory name only - unverified");
   HierarchyView v(*p);assert(nativePerformanceRoot(v)&&v.selectLayer(0));
   assert(inspectorPages(v)==std::vector<InspectorPage>({InspectorPage::layer,InspectorPage::ranges,InspectorPage::sound,InspectorPage::details}));
   auto layer=v.branch();assert(v.name(layer.sound)=="My Voice");
   assert(v.node(layer.sound)->origin.native==voice&&!v.node(layer.sound)->origin.unresolved);
   assert(assetStatus(v,layer.sound)=="Archived candidate - unverified");
   assert(selectedStoredPatch(v,false)==voiceSlot);
   assert(v.selectLayer(1));assert(!selectedStoredPatch(v,false));auto alias=v.branch().sound;
   assert(v.node(alias)->origin.unresolved&&v.node(alias)->origin.native.size()==pf::layerStride);
   assert(shortName(v,alias).find("(factory)")!=std::string::npos&&v.node(alias)->origin.native!=voice);
  }
  if(mode==2){
   HierarchyView unresolved(*prior);assert(unresolved.selectTrack(0));
   assert(shortName(unresolved,unresolved.branch().instrument).find("(factory)")!=std::string::npos);
   // Selecting the Sound in a Song never falls back to the cached Voice.
   const auto missing=unresolved.branch().sound;
   unresolved.focus(Focus::sound);
   assert(inspectorPages(unresolved).front()==InspectorPage::sound);
   assert(unresolved.focusedId()==missing&&!soundParameterSource(unresolved.project().graph,missing));
   assert(!nativeSoundRoot(unresolved));
   assert(selectedStoredPatch(unresolved,false)==voiceSlot);
   assert(!selectedStoredPatch(unresolved,true)&&!graphEditTarget(unresolved,false));
   assert(unresolved.project()==*prior);
   assert(unresolved.selectTrack(1));
   assert(selectedStoredPatch(unresolved,true)==pfSlot&&!selectedStoredPatch(unresolved,false));
   HierarchyView v(*p);assert(nativeMultiRoot(v)&&inspectorPages(v).front()==InspectorPage::track);
   assert(v.selectTrack(0)&&v.name(v.branch().instrument)=="My Voice");
   v.focus(Focus::sound);
   assert(inspectorPages(v).front()==InspectorPage::sound);
   const auto* stored=soundParameterSource(v.project().graph,v.focusedId());
   assert(stored&&*stored==voice&&*stored!=live&&!nativeSoundRoot(v));
   auto direct=graphEditTarget(v,false);assert(direct&&direct->slot==voiceSlot&&direct->stored==voice&&direct->parent.empty()&&!graphEditTarget(v,true));
   assert(v.project()==*p);
   assert(v.selectTrack(0));
   assert(inspectorPages(v)==std::vector<InspectorPage>({InspectorPage::track,InspectorPage::sound,InspectorPage::details}));
   assert(v.selectTrack(1)&&v.name(v.branch().instrument)=="My Combo");
   assert(inspectorPages(v)==std::vector<InspectorPage>({InspectorPage::track,InspectorPage::instrument,InspectorPage::details}));
   assert(v.selectLayer(0)&&v.name(v.branch().sound)=="My Voice");
   assert(selectedStoredPatch(v,false)==voiceSlot&&selectedStoredPatch(v,true)==pfSlot);
   auto nested=graphEditTarget(v,false);auto instrument=graphEditTarget(v,true);
   assert(nested&&nested->slot==voiceSlot&&nested->stored==voice&&nested->parent==pfStored);
   assert(instrument&&instrument->slot==pfSlot&&instrument->stored==pfStored&&instrument->parent.empty());
   assert(v.selectLayer(1)&&!graphEditTarget(v,false));
  }
  if(mode==0){HierarchyView v(*p);assert(v.name(v.branch().sound)=="LiveEdit");
   assert(inspectorPages(v).front()==InspectorPage::sound&&nativeSoundRoot(v));
   assert(!selectedStoredPatch(v,false)&&!selectedStoredPatch(v,true));
   v.focus(Focus::waveform);assert(inspectorPages(v).front()==InspectorPage::waveform&&!nativeSoundRoot(v));
  }
  assert(mayReplacePatchBackup(after,after,{},true,false)); // remove metadata only
 }
 auto conflict=voice;name(conflict,"Other");add(backup,conflict);
 summary=patchBackupSummary(backup);assert(summary&&summary->records==4&&summary->slots==2&&summary->ambiguous==1);
 auto p=preserveLegacyProject(sy85::encodeProjectState(true,live,pfLive,true,{},false,backup));assert(p);
 HierarchyView v(*p);assert(v.selectLayer(0));auto s=v.branch().sound;
 assert(v.node(s)->origin.native.empty()&&assetStatus(v,s)=="Ambiguous source");
 assert(shortName(v,s).find("(factory)")==std::string::npos);
 // Navigation offers capabilities, never hardware authority. A native Voice
 // can show waveform controls, while the same archived/nested Sound cannot
 // acquire the live Voice ticket solely by selecting its page.
 {
  Project context;auto sound=*context.graph.add("Voice",Sound{});
  Instrument i;i.layers[0]={sound,true};
  auto inst=*context.graph.add("Performance",i,{"SY85","Performance | Missing backup",{},true});
  Arrangement a;a.tracks[0]={inst,true,1,100};context.active=*context.graph.add("Arrangement",a);
  HierarchyView nav(context);
  assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::details}));
  assert(nav.selectTrack(0));
  assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::instrument,InspectorPage::details}));
  assert(nav.selectLayer(0));
  assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::layer,InspectorPage::sound,InspectorPage::details}));
  nav.focus(Focus::sound);assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::sound,InspectorPage::details}));
  nav.focus(Focus::instrument);assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::instrument,InspectorPage::details}));
  nav.focus(Focus::waveform);assert(inspectorPages(nav)==std::vector<InspectorPage>({InspectorPage::details}));
  assert(!nativeSoundRoot(nav)&&!nativeSoundAssetRoot(nav)&&!nativePerformanceRoot(nav));
  assert(nav.project()==context);
 }
}
