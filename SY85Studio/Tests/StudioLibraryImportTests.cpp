#include "StudioCore/GraphDraft.h"
#include "StudioCore/GraphEditSession.h"
#include "StudioCore/ArrangementPlan.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;
namespace lib=sy85::library;
namespace pf=sy85::pf;
namespace m=sy85::multi;
static Bytes voice(Bytes v,int bank,int slot,std::string name){
 v[30]=uint8_t(bank*3);v[31]=uint8_t(slot);
 std::fill(v.begin()+105,v.begin()+113,' ');
 std::copy(name.begin(),name.end(),v.begin()+105);
 m::checksum(v);assert(sy85::validSessionVoice(v));return v;
}
static Bytes performance(int bank,int slot,int voiceBank,int voiceSlot){
 Bytes b(pf::wireSize);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
 std::string header="LM  0065PF";std::copy(header.begin(),header.end(),b.begin()+6);
 b[30]=uint8_t(bank*3);b[31]=uint8_t(slot);b.back()=0xf7;
 std::string name="TestPerf";std::copy(name.begin(),name.end(),b.begin()+105);
 for(int l=0;l<4;++l){auto o=pf::layerOffset(l);b[o+1]=uint8_t(voiceBank);b[o+2]=l==0;b[o+3]=uint8_t(voiceSlot);
  b[o+6]=64;b[o+7]=32;b[o+13]=127;b[o+14]=1;b[o+15]=127;}
 m::checksum(b);assert(pf::layout(b));return b;
}
static void add(lib::Bank& bank,const Bytes& raw){bank.entries.push_back(lib::inspect(raw));}
static Id sound(const Graph& g,Id instrument){return g.get<Instrument>(instrument)->layers[0].sound;}
int main(int argc,char**argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);Bytes raw((std::istreambuf_iterator<char>(f)),{});
 assert(sy85::validSessionVoice(raw));
 auto v=voice(raw,0,0,"TestOne");
 auto conflict=voice(raw,0,0,"TestTwo");
 auto p=performance(0,0,0,0);
 lib::Bank bank{"Alpha",{}};
 // Order independence: PF can occur before the Voice.
 add(bank,p);add(bank,v);add(bank,v);
 auto damaged=v;damaged[damaged.size()-2]^=1;add(bank,damaged);
 Graph g;auto result=importLibraryBank(g,bank);
 assert(result&&result->patches==2&&result->duplicates==1&&result->skipped==1&&result->ambiguousSlots==0);
 auto perf=result->instruments[0],vi=result->instruments[1];
 assert(sound(g,perf)==sound(g,vi));
 assert(g.find(sound(g,vi))->origin.native==v);
 assert(g.find(sound(g,vi))->origin.locator.find("Library bank: Alpha")!=std::string::npos);
 assert(searchLibraryAssets(g,Kind::instrument,"alpha testone")==std::vector<Id>{vi});
 assert(searchLibraryAssets(g,Kind::sound,"ALPHA TESTONE")==std::vector<Id>{sound(g,vi)});
 assert(searchLibraryAssets(g,Kind::sound,"not present").empty());
 // Same address in a different bank must not alias Alpha's asset. Distinct
 // frames at a single address are individually assignable but cannot
 // implicitly resolve the Performance dependency.
 lib::Bank beta{"Beta",{}};add(beta,p);add(beta,v);add(beta,conflict);
 auto b=importLibraryBank(g,beta);assert(b&&b->patches==3&&b->ambiguousSlots==1);
 auto unresolved=sound(g,b->instruments[0]);assert(g.find(unresolved)->origin.unresolved);
 assert(g.find(unresolved)->origin.native.empty());
 assert(g.find(sound(g,b->instruments[1]))->origin.native==v);
 assert(g.find(sound(g,b->instruments[2]))->origin.native==conflict);
 assert(sound(g,b->instruments[1])!=sound(g,vi));
 // A Performance without its Voice does not resolve across library banks.
 lib::Bank absent{"Gamma",{}};add(absent,p);
 auto c=importLibraryBank(g,absent);assert(c&&g.find(sound(g,c->instruments[0]))->origin.unresolved);
 // Undo import is atomic. Original native host bytes and assignment unchanged.
 Project project;project.graph=g;Arrangement arrangement;arrangement.tracks[0]={vi,true,1,104};
 project.active=*project.graph.add("Arrangement",arrangement);project.originalV1=Bytes{1,2,3};
 GraphDraft draft(project);auto gen=[&]{return draft.generation();};
 assert(!draft.importBank(bank,gen()+1)&&draft.project()==project);
 assert(draft.importBank(bank,gen()));auto after=draft.project();assert(after.graph.nodes().size()>project.graph.nodes().size());
 auto candidates=searchLibraryAssets(after.graph,Kind::instrument,"alpha testone");
 assert(candidates.size()==2&&candidates.back()>vi);
 assert(after.graph.get<Arrangement>(project.active)->tracks[0].instrument==vi);
 assert(draft.assignTrack(0,candidates.back(),gen()));
 assert(planArrangement(draft.project(),project.active)->rows[0].status==AllocationStatus::needsMapping);
 assert(draft.undo(gen())&&draft.undo(gen()));
 assert(draft.project().graph.nodes()==project.graph.nodes()&&draft.project().originalV1==project.originalV1);
 assert(draft.redo(gen())&&draft.project()==after);
 auto encoded=project::encode(draft.project());assert(encoded&&project::decode(*encoded)==draft.project());
 // Full bank (252 Voices, 128 Performances) stays within graph capacity.
 lib::Bank full{"Full synthetic bank",{}};
 for(int bank=0;bank<4;++bank)for(int slot=0;slot<63;++slot)add(full,voice(raw,bank,slot,"FullVoic"));
 for(int bank=0;bank<2;++bank)for(int slot=0;slot<64;++slot)add(full,performance(bank,slot,slot%4,slot%63));
 Graph large;auto all=importLibraryBank(large,full);
 assert(all&&all->patches==380&&all->instruments.size()==380&&large.nodes().size()<maxNodes);
 // Capacity failure leaves all original nodes and IDs untouched.
 Graph nearLimit;for(size_t i=0;i<maxNodes-1;++i)assert(nearLimit.add("Existing",Sound{}));
 auto before=nearLimit;assert(!importLibraryBank(nearLimit,bank)&&nearLimit==before);
 lib::Bank invalid{"Invalid",{{Bytes{0xf0},"","","","","",false}}};
 auto original=g;assert(!importLibraryBank(g,invalid)&&g==original);
 // Contextual assignment: exact browser labels, immutable native backup, one
 // undo for imported record + assignment, and no aliasing across shared tracks.
 {
  Project project;Graph& graph=project.graph;
  dep::Index empty;Sy85Dependencies resolver(graph,empty);
  auto originalInst=resolver.importVoice(v);
  Arrangement arrangement;arrangement.tracks[0]={originalInst,true,1,99};
  arrangement.tracks[1]={originalInst,true,2,77};
  project.active=*graph.add("Song",arrangement);
  GraphDraft d(project);
  HierarchySelection pick{0,0,-1,Focus::track};
  auto choicesBank=bank;
  // Use a separate address for a distinct sound to preserve PF dependency identity.
  auto alternate=voice(raw,0,1,"TestTwo");add(choicesBank,alternate);
  std::vector<lib::Bank> banks{choicesBank};
  const auto context=contextBrowser(HierarchyView(project,pick),false,false,banks);
  assert(context.kind==BrowserKind::instruments&&context.target==originalInst);
  auto pfRow=std::find_if(context.choices.begin(),context.choices.end(),[](const auto& row){return row.bank==0&&row.entry==0;});
  assert(pfRow!=context.choices.end());
  assert(!d.chooseBrowser(pick,*pfRow,&choicesBank,d.generation()+1));
  assert(d.project()==project);
  assert(d.chooseBrowser(pick,*pfRow,&choicesBank,d.generation()));
  const auto instrument=d.project().graph.get<Arrangement>(project.active)->tracks[0].instrument;
  assert(instrument!=originalInst&&performanceMixSource(d.project().graph,instrument));
  auto perfPreview=graphPreviewCandidate(HierarchyView(d.project(),pick));
  assert(perfPreview&&pf::capture(perfPreview->buffer)&&perfPreview->dependencies==std::vector<Bytes>{v});
  assert(d.project().graph.get<Arrangement>(project.active)->tracks[1].instrument==originalInst);
  assert(d.undo(d.generation()));
  assert(d.project().graph.nodes()==project.graph.nodes());
  pick.focus=Focus::layer;
  const auto voices=contextBrowser(HierarchyView(d.project(),pick),true,false,banks);
  assert(voices.kind==BrowserKind::voices);
  auto voiceRow=std::find_if(voices.choices.begin(),voices.choices.end(),[](const auto& row){return row.bank==0&&row.name=="TestTwo";});
  assert(voiceRow!=voices.choices.end());
  assert(std::count_if(voices.choices.begin(),voices.choices.end(),[](const auto& c){return c.name=="TestOne";})==1);
  assert(std::count_if(voices.choices.begin(),voices.choices.end(),[](const auto& c){return c.current;})==1);
  assert(std::none_of(voices.choices.begin(),voices.choices.end(),[](const auto& row){return row.bank==0&&row.entry==0;}));
  assert(d.chooseBrowser(pick,*voiceRow,&choicesBank,d.generation()));
  auto branch=HierarchyView(d.project(),pick).branch();
  assert(branch.instrument!=originalInst&&!soundShared(d.project().graph,branch.sound));
  assert(d.project().graph.get<Arrangement>(project.active)->tracks[1].instrument==originalInst);
  auto list=contextBrowser(HierarchyView(d.project(),pick),true,false,banks);
  assert(list.choices.size()==2&&std::count_if(list.choices.begin(),list.choices.end(),[](const auto& c){return c.current&&c.name=="TestTwo";})==1);
  auto originalRow=std::find_if(list.choices.begin(),list.choices.end(),[](const auto& c){return c.name=="TestOne";});
  assert(originalRow!=list.choices.end());
  assert(d.chooseBrowser(pick,*originalRow,nullptr,d.generation()));
  list=contextBrowser(HierarchyView(d.project(),pick),true,false,banks);
  assert(list.choices.size()==2&&std::count_if(list.choices.begin(),list.choices.end(),[](const auto& c){return c.current&&c.name=="TestOne";})==1);
  branch=HierarchyView(d.project(),pick).branch();
  pick.focus=Focus::sound;
  auto waves=contextBrowser(HierarchyView(d.project(),pick),true,false,banks);
  assert(waves.kind==BrowserKind::waves&&waves.choices.size()==244);
  auto wavePick=pick;wavePick.focus=Focus::waveform;
  assert(contextBrowser(HierarchyView(d.project(),wavePick),true,false,banks).choices==waves.choices);
  assert(graphPreviewCandidate(HierarchyView(d.project(),wavePick))==graphPreviewCandidate(HierarchyView(d.project(),pick)));
  auto wave=std::find_if(waves.choices.begin(),waves.choices.end(),[](const auto& row){return !row.current;});
  assert(wave!=waves.choices.end());auto beforeWave=d.project();
  assert(d.chooseBrowser(pick,*wave,nullptr,d.generation()));
  auto selected=HierarchyView(d.project(),pick).branch();
  assert(selected.sound!=branch.sound);
  auto staged=soundParameterSource(d.project().graph,selected.sound);assert(staged&&sy85::waves::reference(*staged).number==wave->wave);
  auto audition=graphPreviewCandidate(HierarchyView(d.project(),pick));
  assert(audition&&audition->dependencies.empty()&&audition->buffer==sy85::editVoice(*staged,(*staged)[211]));
  assert(sy85::waves::reference(audition->buffer).number==wave->wave);
  assert(d.undo(d.generation())&&d.project().graph.nodes()==beforeWave.graph.nodes());
  assert(d.redo(d.generation()));
  auto saved=project::encode(d.project());assert(saved&&project::decode(*saved)==d.project());
 }


 // Draft keeps the entire read-only Song catalogue visible and does not
 // modify the original mixer, project root, or underlying backup.
 {
  m::SongSnapshots songs;
  for(int j=0;j<m::songs;++j){
   Bytes b(m::wireSize,0);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
   std::string header="LM  0065MU";std::copy(header.begin(),header.end(),b.begin()+6);b[31]=j;b.back()=0xf7;
   std::string name="Arrange"+std::to_string(j);std::copy(name.begin(),name.end(),b.begin()+105);
   for(int t=0;t<16;++t){m::put(b,t,0,0x10);m::put(b,t,1,t);m::put(b,t,2,100);m::put(b,t,3,64);m::put(b,t,4,64);m::put(b,t,5,32);}
   m::checksum(b);assert(m::valid(b));songs[j]=b;
  }
  Project p;dep::Index empty;Sy85Dependencies resolver(p.graph,empty);p.active=resolver.importMulti(songs[1]);GraphDraft d(p);
  auto browsed=contextBrowser(HierarchyView(d.project()),true,false,{},songs);
  assert(browsed.choices.size()==10&&browsed.choices[1].current&&browsed.choices[0].song==0);
  assert(d.chooseCatalogSong(songs[0],d.generation()));
  assert(d.project().active!=p.active&&d.project().graph.find(p.active)->origin.native==songs[1]);
  assert(d.project().graph.find(d.project().active)->origin.native==songs[0]&&!nativeMultiRoot(HierarchyView(d.project())));
  browsed=contextBrowser(HierarchyView(d.project()),true,false,{},songs);
  assert(browsed.choices.size()==10&&browsed.choices[0].current&&browsed.choices[1].asset==p.active);
  assert(d.chooseRoot(p.active,d.generation()));
  assert(d.project().graph.find(p.active)->origin.native==songs[1]);
 }
 // A missing native internal reference may be read from actual hardware
 // (with exact slot validation), whereas an ambiguous or edited reference
 // is not silently auditioned as a different patch.
 {
  auto raw=performance(0,0,0,0);const auto off=pf::layerOffset(1);
  raw[off+2]=1;raw[off+3]=1;m::checksum(raw);
  Project p;dep::Index index;index.records[{dep::Kind::voice,0,0}].push_back(v);
  Sy85Dependencies resolver(p.graph,index);p.active=resolver.importPerformance(raw);
  auto audition=graphPreviewCandidate(HierarchyView(p));
  assert(audition&&audition->referenceLayers==2&&audition->dependencies==std::vector<Bytes>{v});
  auto reads=performancePreviewReads(*audition);assert(reads&&reads->size()==2&&reads->at(1).expected.empty()&&reads->at(1).slot.program==1);
  auto changed=raw;changed[off+1]=0x10;m::checksum(changed);
  Project q;Sy85Dependencies alias(q.graph,index);q.active=alias.importPerformance(changed);
  audition=graphPreviewCandidate(HierarchyView(q));assert(audition&&audition->referenceLayers==2);
  reads=performancePreviewReads(*audition);assert(reads&&reads->size()==1);
  auto altered=*q.graph.get<Instrument>(q.active);altered.layers[1].sound=altered.layers[0].sound;
  auto node=*q.graph.find(q.active);assert(q.graph.replace(q.active,node.revision,node.name,altered,node.origin));
  assert(!graphPreviewCandidate(HierarchyView(q)));
 }
}
