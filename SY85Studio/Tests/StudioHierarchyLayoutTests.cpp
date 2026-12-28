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
 for(bool multi:{false,true})for(bool editing:{false,true})for(bool zones:{false,true}){
  auto l=workspace(w,h,multi,editing,zones);
  assert(inside({0,0,w,h},l.canvas)&&inside({0,0,w,h},l.sidebar)&&!intersects(l.canvas,l.sidebar));
  assert(l.sidebar.w>=272);
  noOverlap(l.canvas,l.lanes);
  int first=multi?0:2;
  for(int i=0;i<int(tierCount);++i){
   assert(l.lanes[i].empty()==(i<first));
   if(i<first)continue;
   assert(std::abs(l.lanes[i].h-l.lanes[first].h)<=1);
   assert(l.lanes[i].h>=55);
   assert(inside(l.lanes[i],l.labels[i])&&inside(l.lanes[i],l.contents[i]));
   assert(!intersects(l.labels[i],l.contents[i]));
   assert(l.labels[i].w>=96);
  }
  noOverlap(l.contents[size_t(Tier::track)],l.tracks);noOverlap(l.contents[size_t(Tier::layer)],l.layers);
  if(multi)for(auto r:l.tracks)assert(!r.empty()&&r.w>=23&&r.h>=20);
  else for(auto r:l.tracks)assert(r.empty());
  for(auto r:l.layers)assert(r.w>=90&&r.h>=20);
  assert(l.zones.empty()!=zones);
  assert(!intersects(l.sample,l.zones));
  assert(l.details.h>=70&&l.details.w>=240);
  std::array controls{l.selectedHeading,l.selectedTitle,l.context,l.details,l.assignHeading,l.search,l.targets,l.assign,l.detach,l.enable,
   l.draftHeading,l.edit,l.open,l.undo,l.redo,l.save,l.discard,l.importLibrary,l.importSyx,l.status};
  noOverlap(l.sidebar,controls);
  if(editing){
   for(auto r:{l.assignHeading,l.search,l.targets,l.assign,l.detach,l.enable,l.undo,l.redo,l.save,l.discard,l.importLibrary,l.importSyx})assert(!r.empty());
   assert(l.edit.empty()&&l.open.empty());
  }else{
   assert(!l.edit.empty()&&!l.open.empty()&&l.targets.empty()&&l.undo.empty());
  }
 }
 // Seven clearly distinct label hues, with at least 4.5:1 contrast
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
}
