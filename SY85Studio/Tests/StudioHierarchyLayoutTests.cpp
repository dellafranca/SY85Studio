#include "StudioCore/HierarchyPresentation.h"
#include <cassert>
#include <cmath>
using namespace sy85::studio;
using namespace sy85::studio::presentation;
static bool inside(Rect outer,Rect inner){
 return inner.empty()||(inner.x>=outer.x&&inner.y>=outer.y&&inner.right()<=outer.right()&&inner.bottom()<=outer.bottom());
}
static bool intersects(Rect a,Rect b){
 return !a.empty()&&!b.empty()&&a.x<b.right()&&a.right()>b.x&&a.y<b.bottom()&&a.bottom()>b.y;
}
template<typename C> static void noOverlap(Rect bounds,const C& rectangles){
 for(size_t i=0;i<rectangles.size();++i){
  assert(inside(bounds,rectangles[i]));
  for(size_t j=i+1;j<rectangles.size();++j)assert(!intersects(rectangles[i],rectangles[j]));
 }
}
static double channel(unsigned x){auto v=double(x)/255;return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);}
static double lum(uint32_t c){return .2126*channel((c>>16)&255)+.7152*channel((c>>8)&255)+.0722*channel(c&255);}
int main(){
 // The inner panel at Windows minimum 650x620 is smaller after title,
 // header, tabs and margins; test tighter than those expected bounds.
 for(int w:{626,700,856,936,1200,1576})for(int h:{480,500,532,580,650,1100})
 for(bool multi:{false,true})for(bool editing:{false,true})for(bool zones:{false,true})for(bool audition:{false,true}){
  auto l=workspace(w,h,multi,editing,zones,audition);
  assert(inside({0,0,w,h},l.canvas)&&inside({0,0,w,h},l.sidebar)&&!intersects(l.canvas,l.sidebar));
  assert(l.sidebar.w>=272);
  noOverlap(l.canvas,l.lanes);
  int first=multi?0:2;
  for(int i=0;i<int(laneCount);++i){
   assert(l.lanes[i].empty()==(i<first));
   if(i<first)continue;
   if(i<int(laneCount)-1)assert(std::abs(l.lanes[i].h-l.lanes[first].h)<=1);
   assert(l.lanes[i].h>=55);
   assert(inside(l.lanes[i],l.labels[i])&&inside(l.lanes[i],l.contents[i]));
   assert(!intersects(l.labels[i],l.contents[i]));
   assert(l.labels[i].w>=96);
  }
  noOverlap(l.contents[size_t(Tier::track)],l.tracks);noOverlap(l.contents[size_t(Tier::layer)],l.layers);
  if(multi)for(auto r:l.tracks)assert(!r.empty()&&r.w>=23&&r.h>=20);
  else for(auto r:l.tracks)assert(r.empty());
  for(auto r:l.layers)assert(r.w>=90&&r.h>=20);
  static_assert(laneCount==5);
  const auto group=l.contents[size_t(Tier::sound)];
  noOverlap(group,std::array{l.sound,l.waveform,l.sample,l.zones});
  for(auto r:{l.sound,l.waveform,l.sample})assert(r.w>=90&&r.h>=24);
  assert(l.zones.empty()!=zones);
  if(zones)assert(l.zones.h==25&&l.zones.bottom()==group.bottom());
  if(group.w>=350){
   assert(l.sound.y==l.waveform.y&&l.waveform.y==l.sample.y);
   assert(l.sound.h==l.waveform.h&&l.waveform.h==l.sample.h);
   assert(l.sound.right()<l.waveform.x&&l.waveform.right()<l.sample.x);
   assert(l.sound.h>=54);
  }else{
   assert(l.sound.x==l.waveform.x&&l.waveform.x==l.sample.x);
   assert(l.sound.bottom()<l.waveform.y&&l.waveform.bottom()<l.sample.y);
  }
  // Except when narrow cards or zone selector require the minimum,
  // all bands have equal visual weight (within rounding).
  auto natural=(l.canvas.h-7*(int(laneCount)-first-1))/(int(laneCount)-first);
  const int minSound=group.w<350?(zones?124:96):(zones?102:68);
  if(natural>=minSound)assert(std::abs(l.lanes.back().h-l.lanes[first].h)<=1);
  assert(l.details.h>=(audition?37:70)&&l.details.w>=240);
  assert(l.audition.empty()!=audition);
  std::array controls{l.selectedHeading,l.selectedTitle,l.context,l.details,l.audition,l.assignHeading,l.search,l.targets,l.assign,l.detach,l.enable,
   l.draftHeading,l.edit,l.open,l.undo,l.redo,l.save,l.discard,l.importLibrary,l.importSyx,l.status};
  noOverlap(l.sidebar,controls);
  if(editing){
   for(auto r:{l.assignHeading,l.search,l.targets,l.assign,l.detach,l.enable,l.undo,l.redo,l.save,l.discard,l.importLibrary,l.importSyx})assert(!r.empty());
   assert(l.edit.empty()&&l.open.empty());
  }else{
   assert(!l.edit.empty()&&!l.open.empty()&&l.targets.empty()&&l.undo.empty());
  }
 }
 // Seven distinct colours for the five tiers and their sub-cards, with at least 4.5:1 contrast
 // against the dark lane base (worst-case slightly lighter background).
 std::set<uint32_t> colours;
 for(auto style:styles){assert(colours.insert(style.colour).second);assert((lum(style.colour)+.05)/(lum(0xff29323a)+.05)>=4.5);}
 // Compact names do not lose independent-copy meaning or change source metadata.
 Project p;auto s=*p.graph.add("Voice Internal 1 I B1 | Missing backup (independent)",Sound{},{"SY85","Missing backup",{},true});
 Instrument i;i.layers[0]={s,true};auto inst=*p.graph.add("Instrument",i);Arrangement a;a.tracks[0]={inst,true,1,104};
 p.active=*p.graph.add("Song 1 | SYnergy",a);
 HierarchyView v(p);
 assert(shortName(v,p.active)=="SYnergy"&&shortName(v,s)=="Voice Internal 1 I B1 (independent)");
 assert(assetStatus(v,s)=="Missing backup");assert(focusTier(v)==Tier::arrangement);
 assert(v.selectTrack(0)&&focusTier(v)==Tier::instrument&&contextText(v).find("104")!=std::string::npos);
 assert(v.selectLayer(0)&&focusTier(v)==Tier::sound);
 assert(v.selectedDetailsText(false).find("Asset #"+std::to_string(s))!=std::string::npos);
 assert(v.inspectorText().find("Missing backup (independent)")!=std::string::npos&&v.project()==p);
 // Folding the presentation must not collapse graph identities or hide
 // additional zones. Both zones remain separately navigable and reported.
 Project mapped;
 auto sample1=*mapped.graph.add("Low sample",Sample{"low.wav",44100,100});
 auto sample2=*mapped.graph.add("High sample",Sample{"high.wav",44100,200});
 auto wave=*mapped.graph.add("Split waveform",Waveform{{{sample1,0,63,36},{sample2,64,127,84}}});
 auto snd=*mapped.graph.add("Split sound",Sound{wave});
 Instrument split;split.layers[0]={snd,true};mapped.active=*mapped.graph.add("Split instrument",split);
 HierarchyView m(mapped);
 assert(m.selectLayer(0)&&m.focusedId()==snd&&focusTier(m)==Tier::sound);
 m.focus(Focus::waveform);assert(m.focusedId()==wave&&focusTier(m)==Tier::waveform);
 assert(m.selectZone(0)&&m.focusedId()==sample1&&focusTier(m)==Tier::sample);
 assert(m.selectZone(1)&&m.focusedId()==sample2&&focusTier(m)==Tier::sample);
 assert(contextText(m).find("64-127")!=std::string::npos&&m.project()==mapped);
}
