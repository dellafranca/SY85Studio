#include "StudioCore/LegacyProject.h"
#include "StudioCore/ProjectCodec.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
using namespace sy85::studio;
int main(int argc,char** argv){
 assert(argc==3);
 std::ifstream f(argv[1],std::ios::binary);
 Bytes legacy((std::istreambuf_iterator<char>(f)),{});assert(!legacy.empty());
 auto p=preserveLegacyProject(legacy);assert(p&&p->originalV1==legacy);
 assert(!preserveLegacyProject(Bytes{1,2,3}));
 Sy85LegacyAdapter adapter;
 const DeviceAdapter& device=adapter;
 assert(device.profile()=="SY85");
 std::ifstream golden(argv[2]);assert(golden);
 std::string name,hex;size_t size=0,count=0;
 while(golden>>name>>size>>hex){
  assert(hex.size()==size*2);Bytes raw;
  for(size_t j=0;j<hex.size();j+=2)raw.push_back(uint8_t(std::stoul(hex.substr(j,2),nullptr,16)));
  auto imported=device.importLegacyState(raw);assert(imported&&imported->originalV1==raw);
  assert(imported->graph.get<Instrument>(imported->active)||imported->graph.get<Arrangement>(imported->active));
  assert(imported->graph.nodes().size()>=3);
  auto saved=project::encode(*imported);assert(saved&&project::decode(*saved)==imported);
  if(name=="performance"||name=="multi"||name=="multiArchiveSlots")assert(imported->graph.find(imported->active)->origin.unresolved);
  else {
   auto i=imported->graph.get<Instrument>(imported->active);assert(i&&i->layers[0].enabled);
   auto s=imported->graph.get<Sound>(i->layers[0].sound);assert(s&&imported->graph.find(s->waveform)->origin.unresolved);
  }
  ++count;
 }
 assert(count==5);

 auto empty=preserveLegacyProject({});assert(empty&&empty->originalV1&&empty->originalV1->empty());
 auto sample=p->graph.add("Sample",Sample{"file.wav",48000,500,Loop{10,500}});
 assert(sample);
 auto wave=p->graph.add("Wave",Waveform{{Zone{*sample,12,99,60}}});assert(wave);
 auto sound=p->graph.add("Sound",Sound{*wave},Origin{"SY85","unknown",{255,0,128},true});assert(sound);
 Instrument i;i.layers[3]={*sound,true,12,100,1,95};
 auto instrument=p->graph.add("Instrument",i);assert(instrument);
 Arrangement a;a.tracks[0]={*instrument,true,1,93};a.tracks[1]={*instrument,true,2,96};
 auto song=p->graph.add("Arrangement",a);assert(song);p->active=*song;
 auto duplicate=p->graph.clone(*sound,"Clone");assert(duplicate&&p->graph.erase(*duplicate,1));
 auto bytes=project::encode(*p);assert(bytes);
 auto restored=project::decode(*bytes);assert(restored&&*restored==*p);
 assert(project::encode(*restored)==bytes);
 assert(restored->graph.usedBy(*instrument).size()==2);
 assert(restored->graph.nextId()==p->graph.nextId());
 assert(restored->originalV1==legacy);
 for(size_t n=0;n<bytes->size();++n)assert(!project::decode(std::span(*bytes).first(n)));
 auto bad=*bytes;bad[6]=2;assert(!project::decode(bad));
 bad=*bytes;bad.push_back(0);assert(!project::decode(bad));
 bad=*bytes;bad[8]=255;assert(!project::decode(bad)); // unknown active node
 bad=*bytes;bad[24]=2;assert(!project::decode(bad)); // noncanonical bool
 bad=*bytes;bad[25]=255;bad[26]=255;bad[27]=255;bad[28]=255;
 assert(!project::decode(bad)); // excessive legacy length
 p->active=*sample;assert(!project::encode(*p));
 auto emptyBytes=project::encode(*empty);assert(emptyBytes&&project::decode(*emptyBytes)==empty);
 Project fresh;auto freshBytes=project::encode(fresh);assert(freshBytes&&project::decode(*freshBytes)==fresh);
 assert(freshBytes!=emptyBytes);
}
