#include "StudioCore/HierarchyView.h"
#include "StudioCore/WorkspaceNavigation.h"
#include "StudioCore/ProjectCodec.h"
#include "StudioCore/LegacyProject.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;

int main(int argc,char** argv){
 assert(argc==2);
 Project project;
 auto add=[&](std::string name,Asset a,Origin origin={}){
  auto id=project.graph.add(std::move(name),std::move(a),std::move(origin));assert(id);return *id;
 };
 const auto firstSample=add("Low local sample",Sample{"low.wav",44100,2048,Loop{100,1000}});
 const auto secondSample=add("High local sample",Sample{"high.wav",48000,4096,{}});
 const auto wave=add("Keyboard multisample",Waveform{{Zone{firstSample,0,63,48},Zone{secondSample,64,127,72}}});
 const auto preset=add("Preset piano",Waveform{},Origin{"SY85","P001 | PCM unavailable",{0,0,1},true});
 const auto sound=add("Shared Sound",Sound{wave},Origin{"SY85","Synthetic archived candidate",{1,2,3},false});
 const auto other=add("Preset Sound",Sound{preset});
 const auto missing=add("Missing Voice",Sound{},Origin{"SY85","No archive",{},true});
 Instrument inst;
 inst.layers[0]={sound,false};inst.layers[1]={other,true,18,112,1,99};
 inst.layers[2]={missing,false};inst.layers[3]={sound,true,60,88,90,127};
 auto multiLayer=add("Layered instrument",inst);
 Instrument single;single.layers[0]={sound,true};
 auto oneLayer=add("One-layer instrument",single);
 Arrangement arr;
 arr.tracks[0]={multiLayer,false,1,87};
 arr.tracks[4]={oneLayer,true,5,99};
 arr.tracks[15]={multiLayer,true,16,100};
 auto arrangement=add("Arrangement",arr);project.active=arrangement;
 const auto frozen=project;
 HierarchyView v(project);
 assert(v.tracks()&&v.tracks()->tracks.size()==16);
 assert(v.selection().track==4&&v.selection().layer==0&&v.selection().zone==0);
 assert(v.branch().instrument==oneLayer&&v.branch().sound==sound&&v.branch().waveform==wave&&v.branch().sample==firstSample);
 assert(v.focusedId()==arrangement&&v.trackText(4).find("MIDI CH 5 | ON")!=std::string::npos);
 assert(v.selectTrack(15)&&v.selection().layer==1&&v.branch().instrument==multiLayer);
 assert(v.branch().waveform==preset&&!v.branch().zone&&v.selection().zone==-1);
 v.focus(Focus::waveform);
 assert(v.inspectorText().find("Sample zones / PCM unavailable")!=std::string::npos);
 assert(v.layerText(1).find("key 18-112 | vel 1-99")!=std::string::npos);
 // Disabled track and layer are inspectable without changing enabled states.
 assert(v.selectTrack(0)&&!v.branch().track->enabled);
 assert(v.selectLayer(0)&&!v.branch().layer->enabled&&v.focusedId()==sound);
 auto report=v.inspectorText();
 assert(report.find("Used by: 3 references")!=std::string::npos);
 assert(report.find("layer A OFF")!=std::string::npos&&report.find("layer D ON")!=std::string::npos);
 assert(v.selectZone(1)&&v.focusedId()==secondSample);
 assert(v.zoneText(1).find("key 64-127 | root 72")!=std::string::npos);
 assert(v.inspectorText().find("48000 Hz, 4096 frames")!=std::string::npos);
 assert(v.selectZone(0)&&v.inspectorText().find("Loop: 100 to 1000 (exclusive)")!=std::string::npos);
 const auto before=v.selection();
 assert(!v.selectTrack(-1)&&!v.selectTrack(16)&&!v.selectLayer(4)&&!v.selectZone(2)&&v.selection()==before);
 // The same positions survive a snapshot recreation; IDs remain project-local.
 const auto encoded=project::encode(v.project());assert(encoded);
 auto decoded=project::decode(*encoded);assert(decoded);
 HierarchyView reopened(*decoded,before);
 assert(reopened.selection()==before&&reopened.inspectorText()==v.inspectorText());
 assert(v.selectLayer(2)&&v.branch().sound==missing&&!v.branch().waveform&&!v.branch().sample);
 v.focus(Focus::waveform);assert(v.inspectorText().find("No asset at this position")!=std::string::npos);
 // Empty track has neither fake layer nor sample; restore an invalid index safely.
 assert(v.selectTrack(1)&&!v.branch().instrument&&v.selection().layer==-1&&!v.layers());
 assert(!v.selectLayer(0)&&!v.selectZone(0));
 HierarchyView clamped(project,{999,999,999,Focus::sample});
 assert(clamped.selection().track==4&&clamped.selection().layer==0&&clamped.selection().zone==0);
 assert(v.project()==frozen&&project==frozen);
 // Standalone Instrument root has no invented Arrangement or MIDI route.
 project.active=multiLayer;HierarchyView performance(project);
 assert(!performance.tracks()&&!performance.branch().track&&performance.selection().track==-1);
 assert(performance.branch().root==multiLayer&&performance.branch().instrument==multiLayer);
 assert(performance.selection().layer==1&&!performance.selectTrack(0));
 // Native Voice import preserves an unresolved preset waveform; no PCM fake.
 std::ifstream f(argv[1],std::ios::binary);Bytes raw((std::istreambuf_iterator<char>(f)),{});
 auto imported=preserveLegacyProject(sy85::encodeProjectState(true,raw));
 assert(imported&&imported->active);
 HierarchyView voice(*imported);
 assert(!voice.tracks()&&voice.branch().instrument&&voice.branch().sound&&voice.branch().waveform);
 assert(voice.selection().layer==0&&!voice.branch().sample);
 voice.focus(Focus::waveform);
 assert(voice.inspectorText().find("Sample zones / PCM unavailable")!=std::string::npos);
 auto empty=HierarchyView(Project{});
 assert(empty.focusedId()==none&&!empty.tracks()&&!empty.layers()&&!empty.zones());
 assert(empty.inspectorText().find("No asset at this position")!=std::string::npos);
 // Workspace roots are selectable without mutating the graph, host bytes,
 // or a dependent Instrument. Root IDs may shift on a new snapshot.
 auto local=project;
 local.active=arrangement;
 auto localRoots=workspaceRoots(local);
 assert(localRoots.size()==1&&localRoots.front().id==arrangement);
 assert(!selectWorkspaceRoot(local,multiLayer)&&local.active==arrangement);
 auto localSound=*local.graph.add("Solo sound",single,{"SY85","v1 Voice instrument",{},false});
 auto localPerf=*local.graph.add("Layered patch",inst,{"SY85","v1 Performance snapshot | not an addressed backup",{},false});
 localRoots=workspaceRoots(local);
 assert(localRoots.size()==3&&localRoots[0].type==WorkspaceRootType::arrangement);
 assert(localRoots[1].id==localPerf&&localRoots[2].id==localSound);
 auto originalGraph=local.graph;
 auto originalBytes=local.originalV1;
 assert(selectWorkspaceRoot(local,localSound));
 auto picked=currentWorkspaceRoot(local);assert(picked&&picked->type==WorkspaceRootType::sound);
 assert(local.graph==originalGraph&&local.originalV1==originalBytes);
 auto selected=HierarchyView(local);assert(!selected.tracks()&&selected.branch().sound==sound);
 assert(selectWorkspaceRoot(local,localPerf));
 assert(HierarchyView(local).layers()->layers.size()==4);
 assert(selectWorkspaceRoot(local,arrangement)&&HierarchyView(local).tracks());
 Project next;
 auto nextSound=*next.graph.add("Another sound",Sound{});Instrument nextSingle;nextSingle.layers[0]={nextSound,true};
 next.active=*next.graph.add("New patch",nextSingle,{"SY85","v1 Voice instrument",{},false});
 assert(next.active!=localSound&&refreshedWorkspaceRoot(next,picked)==next.active);
 assert(sameWorkspaceRoot(*picked,*currentWorkspaceRoot(next)));
 assert(refreshedWorkspaceRoot(Project{},picked)==none);
 // Draft construction cannot change the original selected hardware state.
 assert(imported->originalV1==voice.project().originalV1);

}
