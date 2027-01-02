#include "SongNavigation.h"
#include "BridgeSafety.h"
#include <cassert>
#include <cstdlib>
#include <utility>
#include <iostream>
#include <sstream>
using namespace sy85;
using namespace sy85::songsetup;
using B=std::vector<uint8_t>;
static B hex(const char* line){std::istringstream in(line);unsigned n;B b;while(in>>std::hex>>n)b.push_back(uint8_t(n));return b;}
// Actual user hardware captures on v0.79, Song 1 and Song 2 respectively.
static const B one=hex("F0 43 00 7A 00 3C 4C 4D 20 20 30 30 36 35 53 53 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 11 00 01 00 00 01 00 00 00 00 00 00 00 00 00 01 00 02 38 58 78 01 00 00 00 00 00 00 00 00 00 00 16 F7");
static const B two=hex("F0 43 00 7A 00 3C 4C 4D 20 20 30 30 36 35 53 53 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 11 00 01 01 00 01 00 00 00 00 00 00 00 00 00 01 00 02 38 58 78 01 00 00 00 00 00 00 00 00 00 00 15 F7");
static B frame(int n){auto b=one;b[37]=uint8_t(n);multi::checksum(b);return b;}
int main(){
 assert(one.size()==68&&two.size()==68);
 assert(selected(one)==0&&selected(two)==1&&frame(1)==two);
 for(size_t i=0;i<one.size();++i)assert((one[i]!=two[i])==(i==37||i==66));
 assert(!selected(frame(10))&&!allowedBridgeTx(one)&&!allowedBridgeTx(two));
 auto wrong=two;wrong[37]^=1;assert(!selected(wrong));wrong=two;wrong[2]=1;assert(!selected(wrong));wrong=two;wrong[31]=1;multi::checksum(wrong);assert(!selected(wrong));
 assert(remoteSongStep(true,true)==B({0xf0,0x43,0x10,0x29,6,0,0,33,0,127,0xf7}));
 assert(remoteSongStep(false,false)==B({0xf0,0x43,0x10,0x29,6,0,0,32,0,0,0xf7}));
 using R=Navigation::Result;
 // Simulated transport: exhaust all start/target pairs, including both boundaries.
 for(int start=0;start<10;++start)for(int target=0;target<10;++target){
  Navigation nav;int current=start,reads=0,press=0,release=0,mode=0,held=0;bool respond=false;
  auto send=[&](uint8_t key,bool down){
   if(!key){assert(!held);++reads;respond=true;assert(allowedBridgeTx(request()));}
   else{
    auto b=key==13?remoteSong(down):remoteSongStep(key==33,down);assert(allowedBridgeTx(b));
    if(down){assert(!held);held=key;++press;if(key==13)++mode;}
    else{assert(held==key);held=0;++release;if(key==32)--current;if(key==33)++current;assert(current>=0&&current<10);}
   }
   return true;
  };
  assert(nav.begin(target,100)&&!nav.begin(target,100));
  for(uint64_t t=100;t<45000&&nav.active();t+=100){nav.tick(t,true,true,send);if(respond){respond=false;assert(nav.receive(frame(current),t+10));}}
  assert(nav.result()==R::selected&&current==target&&mode==1&&held==0);
  assert(nav.moves()==std::abs(start-target)&&reads==nav.moves()+1&&press==reads&&release==press);
  nav.cancel(true,send);assert(nav.result()==R::none);
 }
 for(int start=0;start<10;++start){
  Navigation n;int keys=0;auto send=[&](uint8_t key,bool){assert(key==0||key==13);++keys;return true;};
  assert(n.begin(-1,100));n.tick(100,true,true,send);n.tick(200,true,true,send);n.tick(600,true,true,send);
  assert(n.receive(frame(start),610)&&n.result()==R::selected&&n.destination()==start&&n.moves()==0&&keys==3);
 }
 // Verified Song shortcut: no extra SONG key; stale current number fails
 // before navigation. The target still requires exact readback after each step.
 for(bool stale:{false,true}){
  Navigation n;std::vector<std::pair<int,bool>> messages;
  auto send=[&](uint8_t key,bool down){messages.emplace_back(key,down);return true;};
  assert(n.begin(1,100,0));n.tick(100,true,true,send);
  assert(n.waiting()&&messages.size()==1&&messages[0].first==0);
  assert(n.receive(stale?two:one,110));
  if(stale){assert(n.result()==R::failed);continue;}
  n.tick(410,true,true,send);n.tick(510,true,true,send);n.tick(910,true,true,send);
  assert(n.receive(two,920)&&n.result()==R::selected&&n.moves()==1);
  assert(std::none_of(messages.begin(),messages.end(),[](auto e){return e.first==13;}));
 }
 Navigation nav;std::vector<std::pair<int,bool>> sent;
 auto send=[&](uint8_t key,bool down){sent.emplace_back(key,down);return true;};
 auto boot=[&]{
  nav.cancel(true,send);sent.clear();assert(nav.begin(2,100));
  nav.tick(100,true,true,send);nav.tick(200,true,true,send);nav.tick(600,true,true,send);assert(nav.waiting());
 };
 boot();assert(nav.receive(one,610));nav.tick(1000,true,true,send);nav.tick(1100,true,true,send);nav.tick(1500,true,true,send);
 assert(nav.waiting()&&nav.receive(one,1510)&&nav.result()==R::failed); // no progress
 auto count=sent.size();nav.tick(4000,true,true,send);assert(sent.size()==count);
 boot();assert(nav.receive(one,610));nav.tick(1000,true,true,send);nav.tick(1100,true,true,send);nav.tick(1500,true,true,send);
 assert(nav.receive(frame(2),1510)&&nav.result()==R::failed); // overshoot, even if at target
 boot();nav.tick(3601,true,true,send);assert(nav.result()==R::failed);
 boot();wrong=one;wrong.back()=0;assert(nav.receive(wrong,610)&&nav.result()==R::failed);
 boot();nav.tick(700,false,true,send);assert(nav.result()==R::failed);
 nav.cancel(false,send);sent.clear();assert(nav.begin(1,100));nav.tick(100,true,false,send);assert(sent.empty());nav.tick(45101,true,false,send);assert(nav.result()==R::failed);
 nav.cancel(false,send);sent.clear();assert(nav.begin(1,100));nav.tick(100,true,true,send);assert(sent.size()==1);nav.cancel(false,send);assert(sent.size()==1);
 assert(nav.begin(1,200));nav.tick(200,true,true,send);nav.cancel(true,send);assert(sent.back()==std::make_pair(13,false));
 nav.begin(1,500);nav.tick(500,true,true,[](uint8_t,bool){return false;});assert(nav.result()==R::failed);
 std::cout<<"Two captured SS frames; 100 simulated paths; bounded exact keys, no-progress, overshoot, checksum, timeout, epoch, cancellation safeguards passed\n";
}
