#include "ProjectRecall.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
#include <cstring>
using namespace sy85;
using B=pf::Bytes;
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);
 B voice((std::istreambuf_iterator<char>(f)),{});
 assert(validSessionVoice(voice));
 using R=ProjectRecall::Result;
 using P=ProjectRecall::Phase;
 const ProgramSelect slot{false,0,1,1};
 ProjectRecall r;RecallStartup gate;
 int selections=0;std::vector<B> tx;
 auto send=[&](const B& b){assert(allowedBridgeTx(b));tx.push_back(b);return true;};
 auto select=[&](ProgramSelect p){assert(p.slot==1&&p.bank==0&&p.channel==1);++selections;return true;};
 auto begin=[&](uint64_t now){assert(r.start(voice,false,slot,true,now));gate.arm(now);tx.clear();selections=0;};
 auto tick=[&](uint64_t now,bool host,bool connected){
  r.tick(now,r.waiting()&&r.restoring()?gate.ready(now,host,connected):connected,send,select);
 };
 // State may arrive before audio is prepared, and the bridge may be slower
 // than the previous 15 second total deadline. A prepare/release while waiting
 // restarts quiet time without resetting the hard deadline.
 begin(100);tick(100,false,false);tick(200,true,false);
 gate.hostTransition(300);tick(300,false,false);assert(r.waiting());
 gate.hostTransition(17000);tick(17000,true,false);
 tick(19000,true,true);tick(19500,true,false);tick(19600,true,true);
 tick(20349,true,true);assert(r.waiting()&&selections==0&&tx.empty());
 tick(20350,true,true);assert(r.currentPhase()==P::settle&&selections==1);
 tick(20950,true,true);assert(tx==std::vector<B>{requestVoice()});
 auto saved=r.expected();auto other=saved;other[105]^=1;pf::checksum(other);
 r.receive(other,21000);tick(21400,true,true);tick(21500,true,true);
 tick(21750,true,true);assert(tx.back()==saved);
 tick(22400,true,true);r.receive(saved,22420);tick(22820,true,true);tick(22920,true,true);
 assert(r.result()==R::verified&&selections==1&&tx.size()==7);
 // Waiting never transmits on a late connection beyond the hard deadline.
 begin(30000);tick(50000,false,true);gate.hostTransition(70000);
 tick(75001,true,true);assert(r.result()==R::failed&&tx.empty()&&selections==0);
 assert(std::strcmp(r.failureReason(),"startup readiness timeout")==0);
 // Loss after selection is terminal. Reconnect cannot replay this write.
 begin(80000);tick(81000,true,true);tick(82800,true,true);assert(selections==1);
 tick(82801,true,false);assert(r.result()==R::failed&&tx.empty());
 tick(84000,true,true);assert(selections==1&&tx.empty());
 assert(std::strcmp(r.failureReason(),"MIDI connection lost")==0);
 // Reconnect remains a read-only transaction, irrespective of the startup gate.
 assert(r.start(voice,false,slot,false,90000));tick(90750,false,true);
 assert(tx==std::vector<B>{requestVoice()});r.receive(other,90800);
 assert(r.result()==R::mismatch&&selections==1);
 assert(std::strcmp(r.failureReason(),"edit-buffer readback differs from saved snapshot")==0);
 // A local edit during pending startup safely aborts without any MIDI.
 begin(100000);r.changed("local snapshot changed during recall");tick(105000,true,true);
 assert(r.result()==R::mismatch&&selections==0&&tx.empty());
 std::cout<<"v0.95 delayed host/bridge readiness, quiet interval, finite deadline, readback and no-replay guards passed\n";
}
