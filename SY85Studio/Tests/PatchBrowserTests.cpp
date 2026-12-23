#include "BrowserScope.h"
#include "PatchLibrary.h"
#include "BridgeSafety.h"
#include <iostream>
#include <fstream>
#include <iterator>
#include <set>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 using namespace sy85;
 using namespace sy85::patches;
 std::set<int> seen;int voices=0,perf=0,drums=0;
 for(const auto& s:factory){
  CHECK(s.program<64&&s.bank<(s.performance?2:4));CHECK(seen.insert((s.performance?256:0)+64*s.bank+s.program).second);
  CHECK(category(s.name)!="Uncategorized");
  if(s.performance){++perf;CHECK(s.layers>=1&&s.layers<=4);}else if(s.drum){++drums;CHECK(s.program==63);}else{++voices;CHECK(s.wave>=1&&s.wave<=244);}
  CHECK(!description(s).empty());
  for(uint8_t ch:{uint8_t(1),uint8_t(16)}){
   ProgramSelect p{s.performance,s.bank,s.program,ch};auto packet=programPacket(p);auto q=parseProgramPacket(packet);CHECK(q&&q->valid()&&q->channel==ch&&q->bank==s.bank&&q->slot==s.program&&q->performance==s.performance);
   CHECK(!allowedBridgeTx(packet)); // packet only accepted by explicit selector path, never generic SysEx
   auto msgs=programMessages(*q);CHECK(msgs.size()==3&&msgs[0].size()==3&&msgs[1].size()==3&&msgs[2].size()==2);
   CHECK(msgs[0][0]==0xb0+ch-1&&msgs[0][1]==0&&msgs[0][2]==0);
   CHECK(msgs[1][0]==0xb0+ch-1&&msgs[1][1]==32&&msgs[1][2]==3*s.bank+(s.performance?64:0));
   CHECK(msgs[2][0]==0xc0+ch-1&&msgs[2][1]==s.program);
  }
 }
 for(bool performance:{false,true}){
  for(int filter=0;filter<=6;++filter){int count=0;for(const auto& s:factory)if(inBrowserScope(s,performance,filter)){CHECK(s.performance==performance);if(filter>1)CHECK(s.bank==filter-2);++count;}
   CHECK(count==(filter==1?(performance?128:256):filter>=2&&filter<=(performance?3:5)?64:0));}
 }
 CHECK(voices==252&&perf==128&&drums==4);
 CHECK(std::string(factory[0].name)=="SP Makro"&&description(factory[0])=="Synth pad | P128 Pad 2");
 CHECK(slot(0)=="A1"&&slot(8)=="B1"&&slot(63)=="H8"&&slot(64)=="?");
 for(auto p:{ProgramSelect{false,4,0,1},ProgramSelect{true,2,0,1},ProgramSelect{false,0,64,1},ProgramSelect{false,0,0,0},ProgramSelect{false,0,0,17}}){CHECK(programPacket(p).empty()&&programMessages(p).empty());}
 auto b=programPacket({false,0,0,1});for(size_t i=0;i<5;++i){auto bad=b;bad[i]^=1;CHECK(!parseProgramPacket(bad));}b[5]=2;CHECK(!parseProgramPacket(b));b.pop_back();CHECK(!parseProgramPacket(b));
 CHECK(argc>=2);std::ifstream f(argv[1],std::ios::binary);library::Bytes raw{std::istreambuf_iterator<char>(f),{}};library::Collection c;auto bank=c.create("Mine");c.add(bank,raw);CHECK(c.search("synth pad test1").size()==1);CHECK(c.search("brass").empty());CHECK(c.at({bank,0}).raw==raw);
 std::cout<<"384 unique factory slots, category/description search, exact restricted MIDI program messages, rejection and raw library preservation verified\n";
}
