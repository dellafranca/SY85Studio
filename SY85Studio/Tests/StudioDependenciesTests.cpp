#include "StudioCore/LegacyProject.h"
#include "StudioCore/ProjectCodec.h"
#include "StudioCore/DependencyTree.h"
#include "BridgeSafety.h"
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
static Bytes perf(int address=1){
 auto b=frame("PF",pf::wireSize,0,address);
 for(int l=0;l<4;++l){
  auto o=pf::layerOffset(l);
  b[o+2]=uint8_t(l!=1);b[o+3]=uint8_t(l<2?0:l-1);
  b[o+6]=64;b[o+7]=32;b[o+12]=uint8_t(12+l);b[o+13]=uint8_t(101+l);
  b[o+14]=uint8_t(1+l);b[o+15]=uint8_t(99+l);
 }
 b[pf::layerOffset(3)+1]=4; // external layer; do NOT mask into internal slot
 m::checksum(b);assert(pf::layout(b));return b;
}
static Bytes multi(){
 auto b=frame("MU",m::wireSize,0,2);
 for(int p=0;p<m::parts;++p){
  m::put(b,p,0,0x10);m::put(b,p,1,0xc0);m::put(b,p,2,90+p);
  m::put(b,p,3,64);m::put(b,p,4,64);m::put(b,p,5,32);
 }
 m::put(b,1,1,0x81); // PF slot 1
 m::put(b,2,1,0x81); // same PF
 m::put(b,3,1,0xff); // drum slot 63
 m::put(b,4,0,4);    // external bank
 m::put(b,5,1,0x40); // disabled voice slot 0
 m::put(b,6,1,0xc1); // voice slot 1; alternate layout
 m::put(b,7,1,0xc2); // voice slot 2; missing
 m::put(b,8,1,0xc3); // different slot, same preset waveform
 m::checksum(b);assert(m::valid(b));return b;
}
static void add(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
static const Node& node(const Project& p,Id id){auto n=p.graph.find(id);assert(n);return *n;}
static Id sound(const Project& p,Id i){auto n=p.graph.get<Instrument>(i);assert(n);return n->layers[0].sound;}
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream f(argv[1],std::ios::binary);Bytes v((std::istreambuf_iterator<char>(f)),{});
 assert(sy85::validSessionVoice(v));v[30]=0;v[31]=0;v[151]=0;v[152]=0;v[153]=1;m::checksum(v);
 auto alternate=v;alternate[31]=1;alternate.insert(alternate.end()-2,0);alternate[5]=uint8_t((alternate.size()-8)%128);m::checksum(alternate);
 auto second=v;second[31]=3;second[210]^=1;m::checksum(second);
 auto dr=frame("DR",250,0,63),p=perf(),mu=multi();
 Bytes archive;add(archive,v);add(archive,v);add(archive,alternate);add(archive,second);add(archive,dr);add(archive,p);
 auto snap=v;snap[30]=127;snap[210]^=4;m::checksum(snap);
 auto localPerf=perf(0);localPerf[30]=127;m::checksum(localPerf);
 auto legacy=sy85::encodeProjectState(true,snap,localPerf,false,mu,true,archive);
 auto project=preserveLegacyProject(legacy);assert(project&&project->originalV1==legacy);
 const auto& g=project->graph;
 auto a=g.get<Arrangement>(project->active);assert(a);
 assert(node(*project,project->active).origin.native==mu);
 assert(a->tracks[0].instrument==a->tracks[5].instrument&&!a->tracks[5].enabled);
 assert(a->tracks[0].volume==90&&a->tracks[15].volume==105&&a->tracks[15].channel==16);
 assert(a->tracks[1].instrument==a->tracks[2].instrument);
 const auto i=g.get<Instrument>(a->tracks[1].instrument);assert(i);
 Id s=sound(*project,a->tracks[0].instrument);
 assert(i->layers[0].sound==s&&i->layers[1].sound==s&&!i->layers[1].enabled);
 assert(i->layers[0].low==12&&i->layers[0].high==101&&i->layers[0].velocityLow==1&&i->layers[0].velocityHigh==99);
 assert(node(*project,s).origin.native==v&&!node(*project,s).origin.unresolved);
 auto w=g.get<Sound>(s)->waveform;assert(w&&node(*project,w).origin.native==Bytes({0,0,1}));
 assert(node(*project,w).name=="P001 Piano"&&node(*project,w).origin.unresolved);
 auto s2=sound(*project,a->tracks[8].instrument);assert(s2!=s&&g.get<Sound>(s2)->waveform==w);
 assert(node(*project,s2).origin.native==second);
 auto alt=sound(*project,a->tracks[6].instrument);
 assert(i->layers[2].sound==alt&&node(*project,alt).origin.native==alternate&&node(*project,alt).origin.unresolved);
 assert(g.get<Sound>(alt)->waveform==none);
 auto drum=sound(*project,a->tracks[3].instrument);
 assert(node(*project,drum).origin.native==dr&&node(*project,drum).origin.unresolved);
 assert(node(*project,a->tracks[4].instrument).origin.unresolved);
 assert(node(*project,i->layers[3].sound).origin.unresolved);
 assert(node(*project,sound(*project,a->tracks[7].instrument)).origin.locator.find("Missing backup")!=std::string::npos);
 // Saved Voice and Performance are snapshots, not authority for any slot.
 size_t savedVoice=0,savedPerformance=0;
 for(auto& [id,n]:g.nodes()){
  if(n.origin.native==snap){++savedVoice;assert(id!=s&&g.get<Sound>(id)->waveform==w);}
  if(n.origin.native==localPerf){++savedPerformance;assert(id!=a->tracks[1].instrument);}
 }
 assert(savedVoice==1&&savedPerformance==1);
 auto tree=dependencyTree(*project);assert(tree&&tree->children.size()==16);
 assert(tree->children[1].id==tree->children[2].id);
 assert(tree->children[1].children.size()==4&&tree->children[1].children[0].id==s);
 auto report=dependencyTreeText(*tree);
 assert(report.find("Part 6 [OFF]")!=std::string::npos);
 assert(report.find("Layer B [OFF]")!=std::string::npos);
 assert(report.find("NOT verified")!=std::string::npos&&report.find("shared x")!=std::string::npos);
 auto encoded=project::encode(*project);assert(encoded&&project::decode(*encoded)==project);
 assert(!sy85::allowedBridgeTx(archive)&&!sy85::allowedBridgeTx(v)&&!sy85::allowedBridgeTx(mu));
 // Conflicting backups must never select a candidate, even when one matches a slot hint.
 auto conflict=v;conflict[210]^=2;m::checksum(conflict);add(archive,conflict);
 auto ambiguous=preserveLegacyProject(sy85::encodeProjectState(true,snap,localPerf,false,mu,true,archive));
 assert(ambiguous);
 auto aa=ambiguous->graph.get<Arrangement>(ambiguous->active);
 auto as=sound(*ambiguous,aa->tracks[0].instrument);
 assert(node(*ambiguous,as).origin.native.empty()&&node(*ambiguous,as).origin.unresolved);
 assert(node(*ambiguous,as).origin.locator.find("Ambiguous backup (2 distinct records)")!=std::string::npos);
 auto ap=ambiguous->graph.get<Instrument>(aa->tracks[1].instrument);assert(ap->layers[0].sound==as);
 // Bad foreign PF layout is kept exactly but not decoded.
 auto bad=p;bad[33]=3;m::checksum(bad);assert(pf::validRaw(bad)&&!pf::layout(bad));
 auto unsupported=preserveLegacyProject(sy85::encodeProjectState(true,{},bad,true));
 assert(unsupported&&node(*unsupported,unsupported->active).origin.native==bad&&node(*unsupported,unsupported->active).origin.unresolved);
 assert(edges(node(*unsupported,unsupported->active).asset).empty());
 auto empty=preserveLegacyProject({});assert(empty&&!dependencyTree(*empty));
}
