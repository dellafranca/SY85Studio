#include "StudioCore/VoiceAudition.h"
#include "StudioCore/Sy85Dependencies.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;
using A=VoiceAudition;
using P=A::Phase;
using R=A::Result;
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream file(argv[1],std::ios::binary);Bytes raw((std::istreambuf_iterator<char>(file)),{});
 assert(sy85::validSessionVoice(raw));
 raw[sy85::waves::bankOffset]=0;raw[sy85::waves::msOffset]=0;raw[sy85::waves::lsOffset]=1;
 auto fix=[](Bytes b){unsigned sum=0;for(size_t i=6;i<b.size()-2;++i)sum+=b[i];b[b.size()-2]=uint8_t((128-sum%128)%128);return b;};
 auto a=sy85::editVoice(fix(raw),30);
 auto b=sy85::editVoice(a,70);
 Project p;dep::Index idx;Sy85Dependencies resolver(p.graph,idx);p.active=resolver.importVoice(b);
 HierarchyView view(p);
 assert(voiceAuditionCandidate(view).empty());assert(view.selectLayer(0));assert(voiceAuditionCandidate(view).empty());view.focus(Focus::sound);
 assert(voiceAuditionCandidate(view)==b&&view.project()==p);
 // Mismatched or missing sample/waveform metadata must not produce MIDI.
 auto broken=p;auto n=*broken.graph.find(view.branch().waveform);
 n.origin.native[2]=2;assert(broken.graph.replace(n.id,n.revision,n.name,n.asset,n.origin));
 HierarchyView wrong(broken);wrong.selectLayer(0);wrong.focus(Focus::sound);assert(voiceAuditionCandidate(wrong).empty());
 auto other=p;auto sn=*other.graph.find(view.branch().sound);sn.origin.unresolved=true;
 assert(other.graph.replace(sn.id,sn.revision,sn.name,sn.asset,sn.origin));HierarchyView missing(other);missing.selectLayer(0);missing.focus(Focus::sound);
 assert(voiceAuditionCandidate(missing).empty());
 // Simulate device requests, backup, note and all timed handshakes.
 for(int scenario=0;scenario<10;++scenario){
  A op;assert(op.start(a,scenario==8?a:b,100));
  Bytes device=a;std::vector<Bytes> bulk;int reads=0,notes=0,backups=0;
  bool request=false,failedSend=false;
  for(uint64_t now=100;op.active()&&now<20000;now+=100){
   op.tick(now,true,[&](const Bytes& data){
    assert(sy85::allowedBridgeTx(data));
    if(data==sy85::requestVoice()){request=true;++reads;return true;}
    if(data.size()==239){
     assert(data[2]==0&&data[30]==127&&data[31]==0);
     if(scenario==9){failedSend=true;return false;}
     assert(backups==1);bulk.push_back(data);device=data;
    }else assert(data==sy85::remoteExit(true)||data==sy85::remoteExit(false));
    return true;
   },[&](const Bytes& backup){assert(backup==a&&device==a);++backups;return scenario!=2;},
   [&]{++notes;assert(device==(scenario==8?a:b));return scenario!=7;});
   if(request){
    request=false;
    if(scenario==1&&reads==1)op.receive(b,now); // wrong initial snapshot
    else if(scenario==3&&reads==2)op.receive(a,now); // candidate not verified
    else if(scenario==4&&reads==3)op.receive(a,now); // hardware changed before restore
    else if(scenario==5&&reads==4)op.receive(b,now); // failed restoration verification
    else if(scenario==6&&reads==2){} // timeout
    else op.receive(device,now);
   }
  }
  assert(!op.active());
  if(scenario==0||scenario==7){assert(bulk==std::vector<Bytes>({b,a})&&notes==1&&reads==4&&device==a);assert(op.result()==(scenario==0?R::restored:R::restoredNoNote));}
  else if(scenario==8){assert(bulk.empty()&&notes==1&&backups==0&&op.result()==R::restored);}
  else {
   assert(op.result()==R::failed);
   if(scenario==1||scenario==2||scenario==9)assert(bulk.empty()&&notes==0&&!op.candidateSent());
   if(scenario==3||scenario==4||scenario==6)assert(bulk==std::vector<Bytes>({b}));
   if(scenario==5)assert(bulk==std::vector<Bytes>({b,a}));
   if(scenario==9)assert(failedSend);
  }
 }
 // Delayed and wrong-device replies cannot grant write authority.
 A lost;assert(lost.start(a,b,100));
 int messages=0;auto send=[&](const Bytes& frame){assert(frame==sy85::requestVoice());++messages;return true;};
 auto backup=[](const Bytes&){assert(false);return false;};auto note=[](){assert(false);return false;};
 lost.tick(100,true,send,backup,note);
 auto foreign=a;foreign[2]=1;lost.receive(foreign,200);assert(lost.phase()==P::backup);
 lost.receive(a,2700);lost.tick(2700,true,send,backup,note);assert(lost.result()==R::failed&&messages==1);
 A cancelled;assert(cancelled.start(a,b,100));cancelled.cancel("connection changed");
 cancelled.tick(999,true,send,backup,note);assert(messages==1&&cancelled.result()==R::failed);
}
