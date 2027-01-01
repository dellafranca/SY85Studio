#include "StudioCore/GraphDraft.h"
#include "StudioCore/LegacyProject.h"
#include "StudioCore/VoiceAudition.h"
#include "StudioCore/ArrangementPlan.h"
#include "EditHistory.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace sy85::studio;
int main(int argc,char** argv){
 assert(argc==2);
 const SoundEditTicket ticket{17,99};
 assert(soundEditTicketMatches(ticket,ticket));
 assert(!soundEditTicketMatches(SoundEditTicket{18,99},ticket));
 assert(!soundEditTicketMatches(SoundEditTicket{17,100},ticket));
 assert(!soundEditTicketMatches(std::nullopt,ticket));
 assert(graphHistoryTarget(false,true,true)==GraphHistoryTarget::draft);
 assert(graphHistoryTarget(false,true,false)==GraphHistoryTarget::draft);
 assert(graphHistoryTarget(false,false,true)==GraphHistoryTarget::liveSound);
 assert(graphHistoryTarget(false,false,false)==GraphHistoryTarget::none);
 assert(graphHistoryTarget(true,true,true)==GraphHistoryTarget::none);
 assert(graphHistoryTarget(true,false,true)==GraphHistoryTarget::none);
 std::ifstream f(argv[1],std::ios::binary);Bytes raw((std::istreambuf_iterator<char>(f)),{});
 // Continuous live edits send the latest value, not every mouse event.
 // Only the exact original Voice and the last accepted bytes are retained.
 const int cutoffIndex=soundParameterIndex(139),resonanceIndex=soundParameterIndex(133);
 assert(cutoffIndex>=0&&resonanceIndex>=0);
 SoundDrag drag(ticket,raw,cutoffIndex);
 assert(!drag.request(resonanceIndex,30,false,100));
 assert(!drag.request(cutoffIndex,128,false,100));
 assert(drag.request(cutoffIndex,20,false,100)&&drag.ready(100));
 auto first=soundParameterEdit(drag.expected,cutoffIndex,*drag.pending);
 assert(first);drag.accepted(*first,100);
 assert(drag.initial==raw&&drag.expected==*first&&!drag.pending);
 assert(drag.request(cutoffIndex,40,false,101)&&!drag.ready(101));
 assert(drag.request(cutoffIndex,60,false,104)&&!drag.ready(124));
 assert(*drag.pending==60&&drag.ready(125));
 auto middle=soundParameterEdit(drag.expected,cutoffIndex,*drag.pending);
 assert(middle);drag.accepted(*middle,125);
 assert(drag.request(cutoffIndex,80,true,126)&&drag.ready(126)&&!drag.done());
 assert(!drag.request(cutoffIndex,90,false,127));
 assert(!drag.expired(1125)&&drag.expired(1126));
 auto last=soundParameterEdit(drag.expected,cutoffIndex,*drag.pending);
 assert(last);drag.accepted(*last,130);
 assert(drag.done()&&!drag.expired(1200)&&drag.expected==*last);
 // One history entry for the entire sweep, not the intermediate positions.
 sy85::EditHistory history;
 assert(history.record(drag.initial,drag.expected,ticket.epoch,true));
 Bytes current=drag.expected;
 // The same one-parameter transport can undo and redo a live sweep.
 // Rebuild the target through the mapped parameter, rather than adopt a
 // new Voice (which resets the buffer identity and invokes the bulk guard).
 auto apply=[&](const auto& expected,const auto& target,bool live){
  assert(current==expected&&live);
  auto change=soundHistoryParameter(expected,target);assert(change&&change->index==cutoffIndex);
  auto next=soundParameterEdit(current,change->index,change->value);assert(next&&*next==target);
  const auto wire=sy85::parameterChange(sy85::parameters[change->index],change->value);
  assert(wire.size()==11&&wire[9]==change->value);current=*next;return true;
 };
 assert(history.step(current,ticket.epoch,false,apply)&&current==raw);
 assert(!history.can(current,ticket.epoch,false));
 assert(history.step(current,ticket.epoch,true,apply)&&current==*last);
 assert(!history.can(current,ticket.epoch+1,false));
 // An identical snapshot, mixed change, unsupported FX field, altered
 // checksum or unrelated native data must not use the single-field route.
 assert(!soundHistoryParameter(raw,raw));
 const auto& resonance=sy85::parameters[resonanceIndex];
 auto other=soundParameterEdit(*last,resonanceIndex,raw[resonance.offset]==30?31:30);
 assert(other&&!soundHistoryParameter(raw,*other));
 auto unknown=raw;unknown[20]=(unknown[20]+1)%128;
 unsigned sum=0;for(size_t k=6;k<unknown.size()-2;++k)sum+=unknown[k];
 unknown[unknown.size()-2]=(128-sum%128)%128;
 assert(sy85::validSessionVoice(unknown)&&!soundHistoryParameter(raw,unknown));
 auto broken=*last;broken[broken.size()-2]^=1;
 assert(!soundHistoryParameter(raw,broken)&&!soundHistoryParameter(broken,raw));
 auto p=preserveLegacyProject(sy85::encodeProjectState(false,raw));assert(p&&p->active);
 HierarchyView v(*p);assert(v.selectLayer(0)&&nativeSoundRoot(v));
 const auto sound=v.branch().sound,wave=v.branch().waveform,inst=v.branch().instrument;
 auto* source=soundParameterSource(p->graph,sound);assert(source&&*source==raw);
 for(auto& page:soundPages)for(int number:page.numbers)if(number>=0){
  int i=soundParameterIndex(number);assert(soundParameterAllowed(i)&&!sy85::isEffectType(sy85::parameters[i]));
  const auto& field=sy85::parameters[i];
  const int value=raw[field.offset]==field.maximum?field.minimum:field.maximum;
  auto next=soundParameterEdit(raw,i,value);assert(next&&sy85::validSessionVoice(*next));
  for(size_t j=0;j<raw.size();++j)if(j!=size_t(field.offset)&&j!=raw.size()-2)assert(raw[j]==(*next)[j]);
  assert((*next)[field.offset]==value);
  if(raw[field.offset]>=field.minimum&&raw[field.offset]<=field.maximum){
   auto forward=soundHistoryParameter(raw,*next),back=soundHistoryParameter(*next,raw);
   assert(forward&&forward->index==i&&forward->value==value);
   assert(back&&back->index==i&&back->value==raw[field.offset]);
  }else assert(!soundHistoryParameter(raw,*next)&&!soundHistoryParameter(*next,raw));
  assert(!soundParameterEdit(raw,i,field.maximum+1));
  assert(!soundParameterEdit(raw,i,field.minimum-1));
 }
 assert(!soundParameterEdit(raw,-1,1)&&!soundParameterEdit(raw,soundParameterIndex(2),1));
 auto invalid=raw;invalid[20]^=1;assert(!soundParameterEdit(invalid,0,100));
 GraphDraft d(*p);auto revision=p->graph.find(sound)->revision;
 const int cutoff=raw[sy85::parameters[0].offset]==100?101:100;
 assert(!d.editSoundParameter(sound,revision+1,0,cutoff,d.generation()));
 assert(!d.editSoundParameter(sound,revision,0,cutoff,0));
 assert(d.editSoundParameter(sound,revision,0,cutoff,d.generation()));
 assert(d.project().originalV1==p->originalV1);
 auto* edited=d.project().graph.find(sound);assert(edited->revision==revision+1&&edited->origin.native[211]==cutoff);
 assert(edited->origin.locator.ends_with(" | Local parameter edit"));
 assert(d.project().graph.find(wave)->origin==p->graph.find(wave)->origin);
 assert(!d.editSoundParameter(sound,revision,0,105,d.generation()));
 HierarchyView revised(d.project());assert(revised.selectLayer(0)&&!nativeSoundRoot(revised));
 revised.focus(Focus::sound);assert(!voiceAuditionCandidate(revised).empty());
 auto encoded=project::encode(d.project());assert(encoded&&project::decode(*encoded)==d.project());
 assert(d.undo(d.generation())&&d.project().graph.find(sound)->origin==p->graph.find(sound)->origin);
 assert(d.redo(d.generation())&&d.project().graph.find(sound)->origin.native[211]==cutoff);
 // Both direct shared references and transitive shared Instrument references
 // must be isolated before local editing.
 Project shared=*p;
 auto i=*shared.graph.get<Instrument>(inst);i.layers[1]={sound,false};
 auto* orig=shared.graph.find(inst);
 assert(shared.graph.replace(inst,orig->revision,orig->name,i,orig->origin));
 assert(soundShared(shared.graph,sound));
 GraphDraft a(shared);assert(!a.editSoundParameter(sound,revision,0,cutoff,a.generation()));
 assert(a.detachSound(inst,0,a.generation()));
 auto copy=a.project().graph.get<Instrument>(inst)->layers[0].sound;assert(copy!=sound);
 assert(a.editSoundParameter(copy,a.project().graph.find(copy)->revision,0,cutoff,a.generation()));
 assert(a.project().graph.find(sound)->origin.native==raw);
 Project tracks=*p;Arrangement arr;arr.tracks[0]={inst,true,1,127};arr.tracks[1]={inst,false,2,127};
 tracks.active=*tracks.graph.add("Arrangement",arr);assert(soundShared(tracks.graph,sound));
 HierarchyView nested(tracks);assert(nested.selectLayer(0)&&!nativeSoundRoot(nested));
 GraphDraft b(tracks);assert(!b.editSoundParameter(sound,revision,0,cutoff,b.generation()));
 assert(b.detachInstrument(0,b.generation()));
 const auto independent=b.project().graph.get<Arrangement>(tracks.active)->tracks[0].instrument;
 assert(b.detachSound(independent,0,b.generation()));
 const auto independentSound=b.project().graph.get<Instrument>(independent)->layers[0].sound;
 assert(b.editSoundParameter(independentSound,b.project().graph.find(independentSound)->revision,0,cutoff,b.generation()));
 assert(b.project().graph.find(sound)->origin.native==raw);
 // Unreachable, missing and mismatched waveform data cannot be edited.
 auto unrelated=*tracks.graph.add("Unrelated",Sound{wave},p->graph.find(sound)->origin);
 GraphDraft c(tracks);assert(!c.editSoundParameter(unrelated,tracks.graph.find(unrelated)->revision,0,cutoff,c.generation()));
 auto* oldWave=tracks.graph.find(wave);auto badOrigin=oldWave->origin;badOrigin.native={1,2,3};
 assert(tracks.graph.replace(wave,oldWave->revision,oldWave->name,oldWave->asset,badOrigin));
 assert(!soundParameterSource(tracks.graph,sound));
}
