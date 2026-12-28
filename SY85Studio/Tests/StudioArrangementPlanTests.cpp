#include "StudioCore/ArrangementPlan.h"
#include "StudioCore/ProjectCodec.h"
#include "StudioCore/GraphDraft.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;
namespace m=sy85::multi;
namespace pf=sy85::pf;
static Bytes frame(std::string kind,int size,int bank,int slot){
 Bytes b(size);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(size-8)/128;b[5]=(size-8)%128;
 std::string header="LM  0065"+kind;std::copy(header.begin(),header.end(),b.begin()+6);
 b[30]=uint8_t(bank);b[31]=uint8_t(slot);b.back()=0xf7;m::checksum(b);return b;
}
static Bytes performance(){
 auto b=frame("PF",pf::wireSize,0,1);
 for(int l=0;l<4;++l){
  auto o=pf::layerOffset(l);b[o+2]=1;b[o+3]=0;b[o+6]=64;b[o+7]=32;
  b[o+12]=0;b[o+13]=127;b[o+14]=1;b[o+15]=127;
 }
 m::checksum(b);assert(pf::layout(b));return b;
}
static Bytes multi(int count){
 auto b=frame("MU",m::wireSize,0,2);
 for(int p=0;p<m::parts;++p){
  m::put(b,p,0,0x10);m::put(b,p,1,p<count?0xc0:0x40);m::put(b,p,2,100);
  m::put(b,p,3,64);m::put(b,p,4,64);m::put(b,p,5,32);
 }
 m::checksum(b);assert(m::valid(b));return b;
}
static void add(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
static Project import(const Bytes& mu,const Bytes& archive){
 auto p=preserveLegacyProject(sy85::encodeProjectState(true,{}, {},false,mu,true,archive));
 assert(p&&p->active);return std::move(*p);
}
static void setTrack(Project& p,size_t row,Track track){
 auto n=*p.graph.find(p.active);auto a=std::get<Arrangement>(n.asset);a.tracks[row]=track;
 assert(p.graph.replace(n.id,n.revision,n.name,a,n.origin));
}
static ArrangementPlan plan(const Project& p,TargetDevice target=TargetDevice::sy85){
 auto before=p;auto result=planArrangement(p,p.active,target);assert(result&&p==before);return *result;
}
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);Bytes voice((std::istreambuf_iterator<char>(f)),{});
 assert(sy85::validSessionVoice(voice));voice[30]=0;voice[31]=0;voice[151]=0;voice[152]=0;voice[153]=1;m::checksum(voice);
 auto pf=performance();Bytes archive;add(archive,voice);add(archive,pf);
 for(int count:{1,4,16}){
  auto mu=multi(count);
  // One native Performance on the last enabled channel, four layers.
  m::put(mu,count-1,1,0x81);m::checksum(mu);
  auto p=import(mu,archive);auto a=plan(p);
  assert(a.rows.size()==16&&a.allArchived()&&a.enabledTracks==unsigned(count)&&a.allocatedParts==unsigned(count));
  assert(a.rows[count-1].native==dep::Slot({dep::Kind::performance,0,1}));
  assert(a.rows[count-1].enabledLayers==4&&a.rows[count-1].part==unsigned(count));
  for(int i=0;i<count-1;++i)assert(a.rows[i].enabledLayers==1&&a.rows[i].native==dep::Slot({dep::Kind::voice,0,0}));
  for(int i=count;i<16;++i)assert(a.rows[i].status==AllocationStatus::disabled&&!a.rows[i].part);
  auto txt=arrangementPlanText(a);assert(txt.find("30-note nominal polyphony")!=std::string::npos&&txt.find("shared DSP units")!=std::string::npos&&txt.find("readback")!=std::string::npos);
  auto encoded=project::encode(p);assert(encoded);auto round=project::decode(*encoded);assert(round);
  assert(arrangementPlanText(plan(*round))==txt);
 }
 // Editing a real imported native graph removes candidate qualification.
 // Undo restores it without recycling detached IDs or changing source bytes.
 {
  auto imported=import(multi(4),archive);GraphDraft d(imported);
  assert(plan(d.project()).allArchived());
  assert(d.detachInstrument(0,d.generation()));
  auto detached=d.project().graph.get<Arrangement>(imported.active)->tracks[0].instrument;
  auto changed=plan(d.project());
  assert(changed.rows[0].status==AllocationStatus::needsMapping&&changed.rows[1].status==AllocationStatus::archivedNative);
  assert(d.detachSound(detached,0,d.generation()));
  assert(plan(d.project()).rows[0].status==AllocationStatus::needsMapping);
  assert(d.undo(d.generation())&&d.undo(d.generation()));
  assert(plan(d.project()).allArchived());
  assert(d.project().originalV1==imported.originalV1&&d.project().graph.nextId()>detached);
  assert(d.redo(d.generation())&&plan(d.project()).rows[0].status==AllocationStatus::needsMapping);
 }
 // Sparse channels, rearrangement by channel, duplicate channel conflict.
 auto p=import(multi(1),archive);
 auto t=p.graph.get<Arrangement>(p.active)->tracks[0];t.channel=9;t.volume=44;setTrack(p,0,t);
 auto a=plan(p);assert(a.rows[0].part==9&&a.rows[0].volume==44&&a.allArchived());
 auto other=t;setTrack(p,14,other);a=plan(p);
 assert(a.enabledTracks==2&&a.allocatedParts==0&&!a.allArchived());
 assert(a.rows[0].status==AllocationStatus::channelConflict&&!a.rows[0].part&&!a.rows[14].part);
 other.channel=16;setTrack(p,14,other);a=plan(p);assert(a.allArchived()&&a.rows[14].part==16);
 // A graph change below the instrument invalidates the reuse proof.
 auto sound=p.graph.get<Instrument>(t.instrument)->layers[0].sound;auto n=*p.graph.find(sound);
 assert(p.graph.replace(sound,n.revision,"edited",n.asset,n.origin));
 a=plan(p);assert(!a.allArchived()&&a.rows[0].status==AllocationStatus::needsMapping&&a.rows[14].status==AllocationStatus::needsMapping);
 // A missing/ambiguous backup yields only an address, never a candidate.
 auto absent=plan(import(multi(1),{}));assert(absent.rows[0].status==AllocationStatus::referenceOnly&&absent.rows[0].native);
 auto dup=voice;dup[210]^=1;m::checksum(dup);Bytes ambiguous=archive;add(ambiguous,dup);
 assert(plan(import(multi(1),ambiguous)).rows[0].status==AllocationStatus::referenceOnly);
 auto mu=multi(4);m::put(mu,0,1,0x81);m::put(mu,1,1,0xff);m::put(mu,2,0,4);m::checksum(mu);
 auto dr=frame("DR",250,0,63);Bytes mixed=archive;add(mixed,dr);
 a=plan(import(mu,mixed));
 assert(a.rows[0].status==AllocationStatus::archivedNative&&a.rows[0].enabledLayers==4);
 assert(a.rows[1].status==AllocationStatus::referenceOnly&&a.rows[1].native->kind==dep::Kind::drum&&!a.rows[1].enabledLayers);
 assert(a.rows[2].status==AllocationStatus::unsupportedAssignment&&!a.rows[2].native);
 assert(a.rows[3].status==AllocationStatus::archivedNative&&!a.allArchived());
 // PF dependency failures (including unknown bank) and dormant layer do not
 // silently flatten the performance or change the native address.
 auto external=pf;external[pf::layerOffset(1)+1]=4;m::checksum(external);
 Bytes extArchive;add(extArchive,voice);add(extArchive,external);
 a=plan(import(mu,extArchive));assert(a.rows[0].status==AllocationStatus::referenceOnly&&a.rows[0].enabledLayers==4);
 external[pf::layerOffset(1)+2]=0;m::checksum(external);
 extArchive=voice;add(extArchive,external);
 a=plan(import(mu,extArchive));assert(a.rows[0].status==AllocationStatus::archivedNative&&a.rows[0].enabledLayers==3);
 Bytes perfOnly=pf;a=plan(import(mu,perfOnly));assert(a.rows[0].status==AllocationStatus::referenceOnly&&a.rows[0].enabledLayers==4);
 // Native references with no supported Voice format or preset-wave identity
 // must not be claimed as complete archived candidates.
 auto alternate=voice;alternate.insert(alternate.end()-2,0);alternate[5]=uint8_t((alternate.size()-8)%128);m::checksum(alternate);
 a=plan(import(multi(1),alternate));assert(a.rows[0].status==AllocationStatus::referenceOnly);
 auto nonPreset=voice;nonPreset[151]=1;m::checksum(nonPreset);
 a=plan(import(multi(1),nonPreset));assert(a.rows[0].status==AllocationStatus::referenceOnly);
 auto allOff=pf;for(int l=0;l<4;++l)allOff[pf::layerOffset(l)+2]=0;m::checksum(allOff);
 Bytes allOffArchive=voice;add(allOffArchive,allOff);
 a=plan(import(mu,allOffArchive));assert(a.rows[0].status==AllocationStatus::referenceOnly&&a.rows[0].enabledLayers==0);
 auto duplicated=archive;add(duplicated,voice);assert(plan(import(multi(1),duplicated)).allArchived());
 // New layered graph gets proposed part but no made-up native slot or flatten.
 Project draft;auto w=draft.graph.add("wave",Waveform{});assert(w);
 auto s=draft.graph.add("sound",Sound{*w});assert(s);Instrument inst;for(auto& l:inst.layers)l={*s,true};
 auto i=draft.graph.add("new instrument",inst);assert(i);Arrangement ar;ar.tracks[6]={*i,true,11,90};
 auto id=draft.graph.add("new arrangement",ar);assert(id);draft.active=*id;
 a=plan(draft);assert(a.rows[6].part==11&&a.rows[6].enabledLayers==4&&a.rows[6].status==AllocationStatus::needsMapping&&!a.rows[6].native);
 assert(arrangementPlanText(a).find("not flattened")!=std::string::npos);
 a=plan(draft,TargetDevice::tg500);assert(a.allocatedParts==0&&a.rows[6].status==AllocationStatus::unsupportedDevice&&!a.rows[6].part);
 assert(!planArrangement(draft,*i));
 auto badSource=import(multi(1),archive);badSource.originalV1=Bytes{1,2,3};
 assert(plan(badSource).rows[0].status==AllocationStatus::needsMapping);
 // 16 four-layer Performances still map to 16 parts; NOT 64 independent
 // parts or a promise that 64 notes can sound simultaneously.
 auto allPf=multi(16);for(int part=0;part<16;++part)m::put(allPf,part,1,0x81);m::checksum(allPf);
 a=plan(import(allPf,archive));assert(a.allocatedParts==16&&a.allArchived());
 for(auto& row:a.rows)assert(row.enabledLayers==4);
 // Empty arrangement should not imply a hardware-qualified plan.
 auto empty=import(multi(0),archive);assert(!plan(empty).allArchived());
}
