// Golden v1.0 project states. Fixtures are artificial offline data, never MIDI TX.
#include "BridgeState.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
using namespace sy85;
using Bytes=std::vector<uint8_t>;
static unsigned nibble(char c) {
 if(c>='0'&&c<='9') return unsigned(c-'0');
 assert(c>='a'&&c<='f'); return unsigned(c-'a'+10);
}
static std::map<std::string,Bytes> readFixtures(const char* file) {
 std::ifstream in(file); assert(in);
 std::map<std::string,Bytes> out;
 std::string name,hex; size_t size=0;
 while(in>>name) {
  assert(in>>size>>hex);
  assert(size<=maxProjectState&&hex.size()==2*size);
  Bytes data; data.reserve(size);
  for(size_t i=0;i<hex.size();i+=2)
   data.push_back(uint8_t((nibble(hex[i])<<4)|nibble(hex[i+1])));
  assert(out.emplace(name,std::move(data)).second);
 }
 assert(in.eof()&&out.size()==5); return out;
}
static void expectSlots(const ProjectState& s) {
 assert(s.slots[0]&&s.slots[1]);
 auto v=*s.slots[0],p=*s.slots[1];
 assert(!v.performance&&v.bank==2&&v.slot==17&&v.channel==3);
 assert(p.performance&&p.bank==0&&p.slot==1&&p.channel==2);
}
int main(int argc,char** argv) {
 assert(argc==2);
 auto fixtures=readFixtures(argv[1]);
 const auto& voice=fixtures.at("voice");
 assert(voice.size()==239&&validSessionVoice(voice)&&voice[211]==62);
 const auto& perf=fixtures.at("performance");
 const auto& multi=fixtures.at("multi");
 const auto& complete=fixtures.at("multiArchiveSlots");
 auto p=decodeProjectState(perf); auto m=decodeProjectState(multi);
 assert(p&&m&&p->performance.size()==290&&m->multi.size()==288);
 // Independently pin the offsets in the released wire layout.
 assert(p->performance==Bytes(perf.begin()+16+13+239,perf.end()));
 assert(m->multi==Bytes(multi.end()-288,multi.end()));
 assert(m->performance==p->performance&&multi::wire(m->multi,1,1)==0x81);
 for(const auto& [name,raw]:fixtures) {
  auto s=decodeProjectState(raw); assert(s&&s->voice==voice);
  assert(s->bridge==(name!="voice"));
  assert(s->performanceActive==(name=="performance"));
  assert(s->multiActive==(name=="multi"||name=="multiArchiveSlots"));
  assert(s->performance==(name=="voice"||name=="voiceBridge"?Bytes{}:p->performance));
  assert(s->multi==(s->multiActive?m->multi:Bytes{}));
  if(name=="performance"||name=="multiArchiveSlots")expectSlots(*s);
  else assert(!s->slots[0]&&!s->slots[1]);
  if(name=="multiArchiveSlots") {
   assert(s->multiBackup.size()==529&&s->multiBackup[30]==0);
   assert(Bytes(s->multiBackup.begin()+239,s->multiBackup.end())==p->performance);
  } else assert(s->multiBackup.empty());
  auto encoded=encodeProjectState(s->bridge,s->voice,s->performance,
    s->performanceActive,s->multi,s->multiActive,s->multiBackup);
  assert(encodeStateWithSlots(std::move(encoded),s->slots)==raw);
  auto truncated=raw;truncated.pop_back(); assert(!decodeProjectState(truncated));
  auto corrupt=raw;corrupt.back()=0;assert(!decodeProjectState(corrupt));
 }
 auto badSlot=complete;badSlot[11]=0;assert(!decodeProjectState(badSlot));
 auto nested=complete;nested.insert(nested.begin(),complete.begin(),complete.begin()+16);
 assert(!decodeProjectState(nested));
 assert(!decodeProjectState(Bytes(maxProjectState+1,0)));
 assert(decodeProjectState({})&&decodeProjectState({})->voice.empty());
 std::cout<<"Five frozen v1.0 project states: exact decode, slots, backup, byte round-trip and invalid-state rejection passed.\n";
}
