#include "BridgeState.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
using namespace sy85::multi;
namespace dep=sy85::multi::dependencies;
static Bytes frame(std::string kind,int size,int bank,int slot){
 Bytes b(size);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(size-8)/128;b[5]=(size-8)%128;
 std::string header="LM  0065"+kind;std::copy(header.begin(),header.end(),b.begin()+6);
 b[30]=bank;b[31]=slot;b.back()=0xf7;checksum(b);return b;
}
static Bytes song(){
 auto b=frame("MU",wireSize,0,3);
 for(int p=0;p<parts;++p){put(b,p,0,0x10);put(b,p,1,0xc0);put(b,p,2,100);put(b,p,3,64);put(b,p,4,64);put(b,p,5,32);}
 put(b,1,1,0x80|1); // Performance INT1 A2
 put(b,2,1,0xc0|63); // Drum INT1 H8
 put(b,3,0,4); // card/external
 put(b,4,1,0x40); // disabled voice still tracked
 checksum(b);return b;
}
static Bytes performance(){
 auto b=frame("PF",pf::wireSize,0,1);
 for(int l=0;l<4;++l){auto i=pf::layerOffset(l);b[i+1]=1;b[i+2]=1;b[i+3]=l;b[i+6]=64;b[i+7]=32;b[i+13]=127;b[i+14]=1;b[i+15]=127;}
 b[pf::layerOffset(3)+1]=4; // unknown/external layer; not inferred
 checksum(b);assert(pf::layout(b));return b;
}
static void add(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
int main(int argc,char** argv){
 assert(argc>=2);std::ifstream input(argv[1],std::ios::binary);Bytes v((std::istreambuf_iterator<char>(input)),{});assert(validSessionVoice(v));
 v[30]=0;v[31]=0;checksum(v);assert(dep::address(v)==(dep::Slot{dep::Kind::voice,0,0}));
 auto layered=v;layered[30]=3;layered[31]=0;layered[waves::bankOffset]|=1;checksum(layered);
 auto pf=performance();auto dr=frame("DR",250,0,63),mu=song();assert(valid(mu));
 Bytes archive;add(archive,v);add(archive,v);add(archive,pf);add(archive,layered);add(archive,dr);
 auto idx=dep::index(archive);assert(idx&&idx->count==5&&idx->records.size()==4&&idx->records.at({dep::Kind::voice,0,0}).size()==1);
 auto report=dep::report(mu,archive);
 assert(report.references==18&&report.covered==16&&report.missing==2&&report.ambiguous==0);
 assert(report.text.find("CH 16")!=std::string::npos&&report.text.find("Layer D")!=std::string::npos&&report.text.find("Wave dependency unresolved")!=std::string::npos);
 assert(report.text.find("[OFF]")!=std::string::npos&&report.text.find("NOT verified")!=std::string::npos);
 auto v2=v;v2[210]^=1;checksum(v2);auto conflict=archive;add(conflict,v2);
 auto ambiguous=dep::report(mu,conflict);assert(ambiguous.ambiguous==13);
 auto synthAll=archive;auto sys=frame("SY",258,0,0);add(synthAll,sys);
 auto imported=dep::importBackup(synthAll);assert(imported&&imported->archive==archive&&imported->records==5&&imported->systemSkipped==1);
 assert(!dep::validArchive(synthAll)&&!dep::importBackup(sys)&&!dep::importBackup(mu));
 auto longVoice=v;longVoice.insert(longVoice.end()-2,0);longVoice[5]=uint8_t((longVoice.size()-8)%128);checksum(longVoice);
 assert(dep::importBackup(longVoice)&&dep::address(longVoice)==dep::address(v));
 assert(dep::report(mu,longVoice).text.find("Alternate 240-byte")!=std::string::npos);
 auto invalid=archive;invalid.back()=0;assert(!dep::validArchive(invalid));
 assert(!dep::validArchive(mu)&&!dep::validArchive(request(3))&&!dep::validArchive(Bytes(dep::maxArchiveBytes+1,0)));
 auto store=encodeProjectState(true,v,pf,false,mu,true,archive);
 auto recalled=decodeProjectState(store);
 assert(recalled&&recalled->multi==mu&&recalled->multiActive&&recalled->multiBackup==archive&&recalled->voice==v&&recalled->performance==pf);
 assert(encodeProjectState(true,recalled->voice,recalled->performance,recalled->performanceActive,recalled->multi,recalled->multiActive,recalled->multiBackup)==store);
 assert(!decodeProjectState(std::span<const uint8_t>(store).first(store.size()-1)));
 auto legacy=encodeProjectState(true,v,pf,false,mu,true);
 assert(decodeProjectState(legacy)->multiBackup.empty());assert(encodeProjectState(true,v,pf,false,mu,true,{})==legacy);
 auto corrupt=store;corrupt.back()=0;assert(!decodeProjectState(corrupt));
 assert(encodeProjectState(true,v,pf,true,mu,true,archive).empty());
 // Backup files are never authorized hardware writes, even though decoded.
 assert(!allowedBridgeTx(v)&&!allowedBridgeTx(pf)&&!allowedBridgeTx(dr)&&!allowedBridgeTx(mu)&&!allowedBridgeTx(archive));
 auto edit=v;edit[30]=127;checksum(edit);assert(!dep::validArchive(edit));
 auto wrong=v;wrong[30]=1;checksum(wrong);assert(!dep::validArchive(wrong));
 for(int i=2;i<argc;++i){
  std::ifstream actual(argv[i],std::ios::binary);Bytes bytes((std::istreambuf_iterator<char>(actual)),{});
  auto x=dep::importBackup(bytes);assert(x&&x->records==384&&x->systemSkipped==1&&dep::validArchive(x->archive));
  std::cout<<"Validated addressed SYNTH ALL backup: "<<x->records<<" patch frames, "<<x->systemSkipped<<" excluded System frame\n";
 }
 std::cout<<"Multi dependency archive, exact project recall, ambiguity, layer refs, external/PCM warnings, write rejection passed\n";
}
