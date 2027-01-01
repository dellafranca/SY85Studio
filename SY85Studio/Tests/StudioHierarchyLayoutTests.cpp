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
 // The modeless popup fits the hierarchy only; the permanent Browser is
 // an external column and cannot be covered by the popup.
 for(int w:{626,700,856,936,1100,1576})for(int h:{480,532,650,1100})
 for(bool data:{false,true}){
  const auto box=soundPopupBounds(w,h,data);
  assert(inside({0,0,w,h},box)&&!box.empty());
  assert(box.right()==w-8&&box.w<=560&&box.h<=(data?520:230));
  const auto graph=workspace(w,h,true,false,false);
  if(w>=936)assert(!intersects(graph.sound,box));
 }

 // The inner panel at Windows minimum 650x620 is smaller after title,
 // header, tabs and margins; test tighter than those expected bounds.
 for(int w:{626,700,856,936,1200,1576})for(int h:{480,500,532,580,650,1100})
 for(bool multi:{false,true})for(bool editing:{false,true})for(bool zones:{false,true})for(bool audition:{false,true}){
  auto l=workspace(w,h,multi,editing,zones,audition);
  assert(inside({0,0,w,h},l.canvas)&&inside({0,0,w,h},l.sidebar)&&!intersects(l.canvas,l.sidebar));
  assert(l.sidebar.w>=272);
  noOverlap(l.canvas,l.lanes);
  int first=multi?1:2;
  for(int i=0;i<int(laneCount);++i){
   assert(l.lanes[i].empty()==(i<first));
   if(i<first)continue;
   if(i>first&&i<int(laneCount)-1)assert(std::abs(l.lanes[i].h-l.lanes[first+1].h)<=1);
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
  // All relationships have visible wiring space. Never cross a sibling card,
  // including two-row layouts.
  const auto checkRoute=[&](const Connector& path,const auto& cards){
   assert(path.size()>=2);
   for(size_t j=1;j<path.size();++j){
    auto a=path[j-1],b=path[j];
    assert(a.x==b.x||a.y==b.y);
    for(auto r:cards){
     if(r.empty())continue;
     if(a.x==b.x)assert(!(a.x>r.x&&a.x<r.right()&&std::min(a.y,b.y)<r.bottom()&&std::max(a.y,b.y)>r.y));
     if(a.y==b.y)assert(!(a.y>r.y&&a.y<r.bottom()&&std::min(a.x,b.x)<r.right()&&std::max(a.x,b.x)>r.x));
    }
   }
  };
  const auto lane=[&](Tier t){return l.lanes[size_t(t)];};
  const auto content=[&](Tier t){return l.contents[size_t(t)];};
  if(multi){
   for(auto t:l.tracks){
    auto route=arrangementConnector(l.arrangement,t,content(Tier::track));
    assert(l.arrangement.bottom()<t.y&&inside(lane(Tier::track),l.arrangement));
    assert(l.arrangement.x==l.instrument.x&&l.arrangement.w==l.instrument.w);
    assert(l.arrangement.w>=t.w*8&&!intersects(l.arrangement,t));
    assert(inside(l.labels[size_t(Tier::track)],l.arrangementHeading)&&!intersects(l.arrangementHeading,l.trackHeading));
    checkRoute(route,std::array{l.arrangement});
    checkRoute(route,l.tracks);
    checkRoute(downConnector(t,l.instrument,lane(Tier::track),lane(Tier::instrument),content(Tier::instrument)),l.tracks);
   }
  }
  for(auto t:l.layers){
   checkRoute(downConnector(l.instrument,t,lane(Tier::instrument),lane(Tier::layer),content(Tier::layer)),l.layers);
   checkRoute(downConnector(t,l.sound,lane(Tier::layer),lane(Tier::sound),content(Tier::sound)),l.layers);
  }
  checkRoute(soundConnector(l.sound,l.waveform),std::array{l.sound,l.waveform,l.sample});
  checkRoute(soundConnector(l.waveform,l.sample),std::array{l.sound,l.waveform,l.sample});
  // Except when narrow cards or zone selector require the minimum,
  // all bands have equal visual weight (within rounding).
  const int gap=std::clamp(l.canvas.h/27,12,23);
  auto natural=(l.canvas.h-gap*(int(laneCount)-first-1))/(int(laneCount)-first);
  const int minSound=group.w<350?(zones?150:120):(zones?106:72);
  if(!multi&&natural>=minSound)assert(std::abs(l.lanes.back().h-l.lanes[first].h)<=1);
  if(multi)assert(l.lanes[first].h>l.lanes[first+1].h);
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
 auto compact=workspace(1100,650,true,false,false,false,true);
 assert(!compact.inspectorNavigation.empty()&&!intersects(compact.inspectorNavigation,compact.selectedHeading));
 assert(compact.lanes[size_t(Tier::arrangement)].empty());
 // Seven distinct colours for the four visual lanes and their sub-cards, with at least 4.5:1 contrast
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
 assert(v.selectTrack(0)&&focusTier(v)==Tier::track&&contextText(v).find("104")!=std::string::npos);
 assert(v.selectLayer(0)&&focusTier(v)==Tier::layer);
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
 assert(m.selectLayer(0)&&m.focusedId()==snd&&focusTier(m)==Tier::layer);
 m.focus(Focus::waveform);assert(m.focusedId()==wave&&focusTier(m)==Tier::waveform);
 assert(m.selectZone(0)&&m.focusedId()==sample1&&focusTier(m)==Tier::sample);
 assert(m.selectZone(1)&&m.focusedId()==sample2&&focusTier(m)==Tier::sample);
 assert(contextText(m).find("64-127")!=std::string::npos&&m.project()==mapped);
}
