#include "RemoteExitSequence.h"
#include "BridgeSafety.h"
#include <iostream>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
int main(){
 using Sequence=sy85::RemoteExitSequence;
 using Trigger=Sequence::Trigger;
 Sequence seq;std::vector<std::vector<uint8_t>> tx;
 bool accept=true;
 auto emit=[&](bool press){auto frame=sy85::remoteExit(press);if(!sy85::allowedBridgeTx(frame))return false;if(!accept)return false;tx.push_back(frame);return true;};
 auto tick=[&](uint64_t t,bool conn=true,bool blocked=false,bool enabled=true){seq.tick(t,conn,blocked,enabled,emit);};
 auto pair=[&]{return tx.size()==2&&tx[0]==sy85::remoteExit(true)&&tx[1]==sy85::remoteExit(false);};
 // Voice behavior retained; Performance receive (including verify-only) same timing.
 for(auto trigger:{Trigger::voiceReceived,Trigger::voiceSent,Trigger::performanceReceived,Trigger::performanceSent}){
  tx.clear();CHECK(seq.schedule(trigger,1000,500,true,true));CHECK(seq.busy());
  CHECK(!seq.schedule(trigger,1100,500,true,true));CHECK(!seq.manual(1100));
  tick(1499);CHECK(tx.empty());tick(1500);CHECK(tx.size()==1&&tx[0]==sy85::remoteExit(true));
  tick(1599);CHECK(tx.size()==1&&seq.busy());tick(1600);CHECK(pair()&&!seq.busy());tick(3000);CHECK(pair());
 }
 // Minimum post-send delay allows long DIN dump to complete.
 tx.clear();CHECK(seq.schedule(Trigger::performanceSent,100,100,true,true));
 tick(399);CHECK(tx.empty());tick(400);tick(500);CHECK(pair());
 // Send failure, disabled preference, no output, active SDS, timeout/malformed
 // replies (not accepted by the caller), and disconnect never produce a press.
 tx.clear();CHECK(!seq.schedule(Trigger::performanceSent,100,500,false,true));
 CHECK(!seq.schedule(Trigger::performanceReceived,100,500,false,true));
 CHECK(!seq.schedule(Trigger::performanceReceived,100,500,true,false));tick(900);CHECK(tx.empty());
 CHECK(seq.schedule(Trigger::performanceReceived,100,500,true,true));tick(600,true,true);CHECK(!seq.busy()&&tx.empty());
 CHECK(seq.schedule(Trigger::performanceReceived,100,500,true,true));tick(600,true,false,false);CHECK(!seq.busy()&&tx.empty());
 CHECK(seq.schedule(Trigger::performanceSent,100,500,true,true));tick(300,false);tick(800);CHECK(!seq.busy()&&tx.empty());
 // Recall/port change/editor closure: cancellation before press must not TX;
 // cancellation after press must only release, and never repeat.
 CHECK(seq.schedule(Trigger::performanceSent,100,500,true,true));seq.cancel(true,emit);tick(800);CHECK(!seq.busy()&&tx.empty());
 CHECK(seq.schedule(Trigger::performanceReceived,100,500,true,true));tick(600);seq.cancel(true,emit);tick(800);CHECK(pair()&&!seq.busy());
 tx.clear();CHECK(seq.schedule(Trigger::performanceReceived,100,500,true,true));tick(600);seq.disconnected();tick(800);CHECK(tx.size()==1&&!seq.busy());
 // Rejected EXIT press never queues a release or retries.
 tx.clear();accept=false;CHECK(seq.schedule(Trigger::performanceReceived,100,500,true,true));tick(600);accept=true;tick(800);CHECK(tx.empty()&&!seq.busy());
 // Diagnostic manual EXIT works regardless of the automatic preference.
 CHECK(seq.manual(0));tick(0,true,false,false);tick(100,true,false,false);CHECK(pair());
 std::cout<<"Remote EXIT timing, single press/release, transport failure, preference, SDS, disconnect and cancellation verified\n";
}
