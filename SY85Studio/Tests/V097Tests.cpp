#include "MultiProjectRecall.h"
#include "BridgeSafety.h"
#include "BridgeFrame.h"
#include <cassert>
#include <algorithm>
#include <iostream>
using namespace sy85;
using namespace sy85::multi;
using R=ProjectRestore::Result;
using P=ProjectRestore::Phase;
static Bytes frame(int size,const char* id){
 Bytes b(size);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(size-8)/128;b[5]=(size-8)%128;
 std::copy_n(id,10,b.begin()+6);b.back()=0xf7;return b;
}
static Bytes ss(int song){auto b=frame(68,"LM  0065SS");b[37]=song;checksum(b);return b;}
static Bytes mu(int song){
 auto b=frame(wireSize,"LM  0065MU");b[31]=song;b[99]=42;
 std::copy_n("TestSong",8,b.begin()+nameOffset);
 for(int p=0;p<parts;++p){put(b,p,0,16|(p%2));put(b,p,1,192|p);put(b,p,2,100);put(b,p,3,64);put(b,p,4,64);put(b,p,5,32);put(b,p,6,15);put(b,p,7,30);}
 checksum(b);assert(valid(b));return b;
}
enum Fault {normal,badName,badChecksum,badSong,lostBeforeWrite,lostAfterWrite,startTransport,externalEdit,rejectWrite,badFinal,wrongFinalSong,ignoreSS,externalAssignment,staleAfterProof};
static void scenario(int initial,int song,Fault fault=normal,bool noop=false){
 auto hardware=mu(song),saved=hardware;
 if(!noop){
  for(int i=0;i<parts;++i){saved=change(saved,i,Field::volume,30+i);saved=change(saved,i,Field::pan,i-8);saved=change(saved,i,Field::dry1,1);}
  saved=change(saved,0,Field::bank,1);saved=change(saved,0,Field::program,5);
  // Local non-mixer data and output bits must not overwrite destination.
  saved[99]=99;put(saved,0,0,wire(saved,0,0)|32);checksum(saved);
 }
 if(fault==externalAssignment){put(saved,0,0,wire(saved,0,0)|4);checksum(saved);}
 const auto original=saved;
 ProjectRestore r;assert(r.start(saved,100));
 int current=initial,held=0,stopped=0,mode=0,writes=0,reads=0,batches=0,batchWrites=0,muReads=0;
 bool active=false,proof=false,requestedMu=false;
 Bytes reply;
 auto send=[&](const Bytes& b){
  assert(allowedBridgeTx(b));
  if(b==songsetup::request()){
   assert(!held&&stopped&&mode);++reads;
   if(fault!=ignoreSS){reply=ss((fault==wrongFinalSong&&r.currentPhase()==P::checkAfter)?(song+1)%10:current);}
   proof=r.currentPhase()==P::checkBeforeBatch;batchWrites=0;if(proof)++batches;
  }else if(b==request(song)){
   assert(!held&&current==song&&mode);++muReads;requestedMu=true;reply=hardware;
   if(fault==badName){reply[nameOffset]='X';checksum(reply);}
   if(fault==badChecksum)reply[99]^=1;
   if(fault==badSong){reply[31]=(song+1)%10;checksum(reply);}
   if(fault==badFinal&&muReads>1)reply=change(reply,0,Field::volume,2);
  }else if(auto m=parse(b)){
   assert(stopped&&mode&&current==song&&requestedMu&&proof);
   assert(++batchWrites<=5); // budget 3 plus programme level resend(s)
   if(fault==rejectWrite)return false;
   ++writes;put(hardware,m->part,m->param,m->value);checksum(hardware);
   // Model a patch assignment that resets volume as well.
   if(m->param==1){put(hardware,m->part,2,127);checksum(hardware);}
  }else{
   assert(b.size()==11&&b[4]==6);
   const int key=b[7];bool down=b[9]==127;
   assert(key==4||key==13||key==32||key==33);
   if(down){assert(!held);held=key;}
   else{assert(held==key);held=0;if(key==4)++stopped;else if(key==13)++mode;else if(key==32)--current;else if(key==33)++current;}
  }
  return true;
 };
 r.tick(200,false,false,true,send);assert(!held&&!stopped);
 r.tick(400,true,false,true,send);assert(!held&&!stopped);
 r.tick(500,true,true,false,send);assert(!held&&!stopped);
 for(uint64_t t=3000;t<135000&&r.active();t+=100){
  bool link= !(fault==lostBeforeWrite&&r.currentPhase()==P::writeBatch)&&!(fault==lostAfterWrite&&writes);
  if(r.currentPhase()==P::writeBatch&&fault==startTransport)r.receive(Bytes{0xfa},t);
  if(r.currentPhase()==P::writeBatch&&fault==externalEdit)r.receive(packet(0,2,97),t);
  r.tick(t,link,true,true,send);
  if(!reply.empty()){auto in=reply;reply.clear();r.receive(in,t+10);}
 }
 if(fault==staleAfterProof){assert(r.result()==R::verified);r.observeVerified(Bytes{0xc0,7});}
 assert(!r.active()&&r.saved()==original);
 if(fault==normal){assert(r.result()==R::verified&&current==song&&held==0&&stopped==1&&mode==1);
  assert(r.actual()==hardware&&differences(saved,hardware)->empty());
  assert(hardware[99]==42&&(wire(hardware,0,0)&240)==16&&(wire(hardware,0,6)&15)==15);
  assert(noop?(writes==0&&muReads==1):(writes>0&&batches>1&&muReads==2));
  r.observeVerified(packet(0,2,wire(hardware,0,2)));assert(r.result()==R::verified);
 }else{
  assert(r.result()==R::failed);
  if(fault!=lostAfterWrite&&fault!=badFinal&&fault!=wrongFinalSong&&fault!=staleAfterProof)assert(writes==0);
  if(fault==lostAfterWrite)assert(r.wrote()&&writes>0);
 }
 const auto count=writes;r.tick(150000,true,true,true,send);assert(count==writes);
}
int main(){
 assert(remoteStop(true)==Bytes({0xf0,0x43,0x10,0x29,6,0,0,4,0,127,0xf7}));
 assert(allowedBridgeTx(remoteStop(true))&&allowedBridgeTx(remoteStop(false)));
 auto invalid=remoteStop(true);invalid[9]=1;assert(!allowedBridgeTx(invalid));
 assert(monitorFrame(Bytes{0xfa})&&monitorFrame(Bytes{0xfb})&&!allowedBridgeTx(Bytes{0xfa})&&!monitorFrame(Bytes{0xf8}));
 for(int i=0;i<songs;++i)for(int j=0;j<songs;++j)scenario(i,j);
 scenario(0,0,normal,true);
 for(auto f:{badName,badChecksum,badSong,lostBeforeWrite,lostAfterWrite,startTransport,externalEdit,rejectWrite,badFinal,wrongFinalSong,ignoreSS,externalAssignment,staleAfterProof})scenario(0,2,f);
 ProjectRestore r;assert(!r.start({},10));assert(r.start(mu(0),100));
 int tx=0;auto send=[&](const Bytes&){++tx;return true;};r.tick(45101,false,false,true,send);assert(r.result()==R::failed&&!tx);
 assert(r.start(mu(0),100));r.tick(200,true,true,true,send);assert(tx==1);r.cancel("user cancelled");r.release(false,send);assert(tx==1);
 assert(r.start(mu(0),100));r.tick(200,true,true,true,send);r.cancel("user cancelled");r.release(true,send);assert(tx==3);
 std::cout<<"100 automatic Multi paths; verification, preservation, zero-write match and fail-closed conditions passed\n";
}
