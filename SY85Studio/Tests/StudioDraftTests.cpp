#include "StudioCore/GraphDraft.h"
#include "StudioCore/ArrangementPlan.h"
#include <cassert>
using namespace sy85::studio;
int main(){
 Project p;
 auto& g=p.graph;
 const auto wave=*g.add("Wave",Waveform{});
 const auto sound=*g.add("Shared",Sound{wave});
 const auto alternate=*g.add("Other",Sound{wave});
 Instrument i;i.layers[0]={sound,true,12,96,10,110};
 i.layers[1]={sound,false};
 const auto inst=*g.add("Instrument",i);
 Arrangement a;a.tracks[0]={inst,true,1,104};a.tracks[1]={inst,false,2,111};
 p.active=*g.add("Song",a);
 p.originalV1=Bytes{1,2,3};
 GraphDraft d(p);auto gen=[&]{return d.generation();};
 assert(!d.assignLayer(inst,0,alternate,gen())); // shared, even disabled track
 assert(!d.detachSound(inst,0,gen()));
 assert(!d.assignTrack(0,none,gen()));
 assert(!d.assignTrack(0,sound,gen()));
 assert(!d.assignTrack(0,inst,gen()));
 assert(!d.assignTrack(16,inst,gen()));
 assert(!d.canUndo()&&d.project()==p&&gen()==1);
 assert(d.detachInstrument(0,gen()));
 const auto independent=d.project().graph.get<Arrangement>(p.active)->tracks[0].instrument;
 assert(independent!=inst);
 assert(d.project().graph.get<Arrangement>(p.active)->tracks[1].instrument==inst);
 assert(d.project().graph.get<Arrangement>(p.active)->tracks[0].volume==104);
 assert(!d.assignLayer(independent,0,alternate,1)); // stale
 assert(!d.assignLayer(independent,0,none,gen()));
 assert(d.assignLayer(independent,0,alternate,gen()));
 assert(d.project().graph.get<Instrument>(independent)->layers[0].low==12);
 assert(d.project().graph.get<Instrument>(independent)->layers[0].velocityLow==10);
 assert(d.detachSound(independent,0,gen()));
 auto copied=d.project().graph.get<Instrument>(independent)->layers[0].sound;
 assert(copied!=alternate&&d.project().graph.get<Sound>(copied)->waveform==wave);
 assert(d.project().graph.get<Instrument>(inst)->layers[0].sound==sound);
 assert(d.enableLayer(independent,0,false,gen()));
 assert(d.assignLayer(independent,0,none,gen()));
 assert(!d.enableLayer(independent,0,true,gen()));
 assert(d.undo(gen()));assert(d.undo(gen()));
 assert(d.project().graph.get<Instrument>(independent)->layers[0].sound==copied);
 assert(d.project().graph.get<Instrument>(independent)->layers[0].enabled);
 assert(d.undo(gen()));assert(!d.project().graph.find(copied));
 assert(d.redo(gen()));assert(d.project().graph.find(copied));
 assert(d.undo(gen()));
 assert(d.detachSound(independent,0,gen()));
 auto newer=d.project().graph.get<Instrument>(independent)->layers[0].sound;
 assert(newer>copied&&!d.canRedo());
 assert(d.enableTrack(0,false,gen()));
 assert(d.assignTrack(0,none,gen()));
 assert(!d.enableTrack(0,true,gen()));
 assert(d.assignTrack(0,independent,gen()));
 assert(d.enableTrack(0,true,gen()));
 auto plan=planArrangement(d.project(),p.active);
 assert(plan&&plan->rows[0].status==AllocationStatus::needsMapping);
 auto stored=project::encode(d.project());
 assert(stored&&project::decode(*stored)==d.project());
 assert(d.project().originalV1==p.originalV1&&p.graph.get<Arrangement>(p.active)->tracks[0].instrument==inst);
 for(int j=0;j<40;++j)assert(d.enableTrack(0,j%2!=0,gen()));
 int count=0;while(d.canUndo()){assert(d.undo(gen()));++count;}
 assert(count==24);
 count=0;while(d.canRedo()){assert(d.redo(gen()));++count;}
 assert(count==24);
 // Root changes are navigation, not edits or hardware requests; undo/redo
 // continues to affect the same graph while preserving current root.
 Project many=p;
 auto solo=*many.graph.add("Solo",i,{"SY85","v1 Voice instrument",{},false});
 GraphDraft navigation(many);
 assert(navigation.chooseRoot(solo,navigation.generation()));
 assert(navigation.project().active==solo&&!navigation.canUndo());
 assert(navigation.project().graph==many.graph);
 const auto stale=navigation.generation();
 assert(navigation.chooseRoot(p.active,stale));
 assert(!navigation.chooseRoot(solo,stale));
 assert(navigation.detachInstrument(0,navigation.generation()));
 assert(navigation.chooseRoot(solo,navigation.generation()));
 assert(navigation.canUndo()&&navigation.undo(navigation.generation()));
 assert(navigation.project().active==solo&&navigation.project().graph.nodes()==many.graph.nodes());
 assert(navigation.canRedo()&&navigation.redo(navigation.generation()));
 assert(navigation.project().active==solo&&navigation.project().originalV1==many.originalV1);
 assert(!navigation.chooseRoot(sound,navigation.generation()));

}
