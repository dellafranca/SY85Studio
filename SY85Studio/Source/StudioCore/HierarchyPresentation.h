#pragma once
#include "HierarchyView.h"

namespace sy85::studio::presentation {
// Every tier has its own hue and explicit label. Colour is not the only
// way to distinguish a tier, selected position, missing source or on/off state.
enum class Tier:size_t {arrangement,track,instrument,layer,sound,waveform,sample,count};
inline constexpr size_t tierCount=size_t(Tier::count);
// Sound, Waveform and Sample remain distinct focus targets, but share one visual lane.
inline constexpr size_t laneCount=size_t(Tier::sound)+1;
struct TierStyle {const char* name;uint32_t colour;};
inline constexpr std::array<TierStyle,tierCount> styles{{
 {"Arrangement",0xffaab5ee},{"Tracks",0xff79c6d5},{"Instrument",0xffe9c18c},
 {"Layers",0xff9dd19e},{"Sound",0xffc5a9e9},{"Waveform",0xffe6a89e},{"Sample",0xff99bdf2}
}};
inline constexpr auto style(Tier tier){return styles[size_t(tier)];}
struct Rect {
 int x=0,y=0,w=0,h=0;
 constexpr int right()const{return x+w;}constexpr int bottom()const{return y+h;}
 constexpr bool empty()const{return w<=0||h<=0;}
 constexpr bool operator==(const Rect&)const=default;
};
inline constexpr Rect inset(Rect r,int x,int y){return {r.x+x,r.y+y,std::max(0,r.w-2*x),std::max(0,r.h-2*y)};}
inline constexpr Rect takeTop(Rect& r,int h,int gap=0){
 h=std::min(std::max(0,h),r.h);Rect out{r.x,r.y,r.w,h};auto n=std::min(r.h,h+gap);r.y+=n;r.h-=n;return out;
}
inline constexpr Rect takeBottom(Rect& r,int h,int gap=0){
 h=std::min(std::max(0,h),r.h);Rect out{r.x,r.bottom()-h,r.w,h};r.h-=std::min(r.h,h+gap);return out;
}
inline constexpr Rect takeLeft(Rect& r,int w,int gap=0){
 w=std::min(std::max(0,w),r.w);Rect out{r.x,r.y,w,r.h};auto n=std::min(r.w,w+gap);r.x+=n;r.w-=n;return out;
}
inline constexpr Rect takeRight(Rect& r,int w,int gap=0){
 w=std::min(std::max(0,w),r.w);Rect out{r.right()-w,r.y,w,r.h};r.w-=std::min(r.w,w+gap);return out;
}
template<size_t N> constexpr std::array<Rect,N> grid(Rect r,int columns,int gap=4,int rowGap=-1){
 if(rowGap<0)rowGap=gap;
 std::array<Rect,N> result{};
 const int rows=(int(N)+columns-1)/columns;
 for(int row=0;row<rows;++row){
  auto line=takeTop(r,(r.h-rowGap*(rows-row-1))/(rows-row),rowGap);
  const int count=std::min(columns,int(N)-row*columns);
  for(int col=0;col<count;++col)result[size_t(row*columns+col)]=takeLeft(line,(line.w-gap*(count-col-1))/(count-col),gap);
 }
 return result;
}
struct WorkspaceLayout {
 Rect canvas,sidebar;
 std::array<Rect,laneCount> lanes,labels,contents;
 Rect arrangement,arrangementHeading,trackHeading,instrument,sound,waveform,sample,zones,inspectorNavigation;
 std::array<Rect,16> tracks;
 std::array<Rect,4> layers;
 Rect selectedHeading,selectedTitle,context,details,audition,assignHeading,search,targets,assign,detach,enable,draftHeading,
      edit,open,undo,redo,save,discard,importLibrary,importSyx,status;
};
// Modeless Sound editor overlays the inspector and part of the canvas, not
// the Browser or the hierarchy's root. Anchor to the right so the selected
// Sound and its upstream path remain visible wherever space permits.
inline Rect soundPopupBounds(int width,int height,bool hasParameters){
 const auto available=inset({0,0,std::max(0,width),std::max(0,height)},8,8);
 const int w=std::min(available.w,560),h=std::min(available.h,hasParameters?520:230);
 return {available.right()-w,available.y+(available.h-h)/2,w,h};
}
// Geometry is shared with native JUCE bounds and portable regression tests.
// Five visual lanes; Voice/Performance omit both Multi-only tiers.
// The Sound lane contains three selectable cards, with a zone picker when mapped.
inline WorkspaceLayout workspace(int width,int height,bool arrangement,bool editing,bool hasZones,bool auditionVisible=false,bool contextualNavigation=false){
 WorkspaceLayout l;Rect available=inset({0,0,std::max(0,width),std::max(0,height)},2,2);
 const int sideWidth=std::min(std::max(0,available.w-164),std::clamp(available.w*33/100,272,400));
 l.sidebar=takeRight(available,sideWidth,12);l.canvas=available;
 const int first=arrangement?1:2; // Arrangement and Tracks share a band, with the root above its strips.
 auto rows=l.canvas;
 const int gap=std::clamp(rows.h/27,12,23); // visible inter-tier wiring gutters
 const int labelWidth=std::clamp(rows.w/6,96,118);
 const int contentWidth=std::max(0,rows.w-16-labelWidth-6);
 const bool stackSound=contentWidth<350;
 // Only the narrow multi-zone case needs extra room; all other lanes
 // share remaining height equally. Keep the zone picker in its own space.
 const int count=int(laneCount)-first;
 const int soundMin=stackSound?(hasZones?150:120):(hasZones?106:72);
 const int soundHeight=std::min(rows.h,std::max(soundMin,(rows.h-gap*(count-1))/count));
 for(int i=first;i<int(laneCount);++i){
  const int preceding=int(laneCount)-i-1;
  const int h=preceding?(rows.h-soundHeight-gap*preceding+(arrangement&&i==first?70:0))/preceding:rows.h;
  auto band=takeTop(rows,h,gap);
  l.lanes[size_t(i)]=band;auto inside=inset(band,8,6);
  l.labels[size_t(i)]=takeLeft(inside,labelWidth,6);l.contents[size_t(i)]=inside;
 }
 auto content=[&](Tier t){return l.contents[size_t(t)];};
 l.instrument=content(Tier::instrument);
 if(arrangement){
  auto& trackContent=l.contents[size_t(Tier::track)];
  auto labels=l.labels[size_t(Tier::track)];
  const int banner=std::clamp(trackContent.h/4,30,42);
  l.arrangement=takeTop(trackContent,banner,14);
  l.arrangementHeading=takeTop(labels,banner,14);
  l.trackHeading=labels;
 }
 auto soundGroup=content(Tier::sound);
 if(hasZones)l.zones=takeBottom(soundGroup,25,4);
 auto cards=grid<3>(soundGroup,stackSound?1:3,22,15);
 l.sound=cards[0];l.waveform=cards[1];l.sample=cards[2];
 if(arrangement)l.tracks=grid<16>(content(Tier::track),content(Tier::track).w>=440?16:8,3,10);
 l.layers=grid<4>(content(Tier::layer),content(Tier::layer).w>=378?4:2,4,10);
 // Inspector, contextual assignment and document commands occupy distinct,
 // non-overlapping groups. Full report remains a separate clipboard action.
 auto side=inset(l.sidebar,11,9);
 if(contextualNavigation)l.inspectorNavigation=takeTop(side,30,5);
 l.selectedHeading=takeTop(side,19,3);l.selectedTitle=takeTop(side,28,2);
 l.context=takeTop(side,23,6);
 if(auditionVisible)l.audition=takeTop(side,28,5);
 l.status=takeBottom(side,42,5);
 if(editing){
  auto import=grid<2>(takeBottom(side,28,4),2);l.importLibrary=import[0];l.importSyx=import[1];
  auto persistence=grid<2>(takeBottom(side,28,4),2);l.save=persistence[0];l.discard=persistence[1];
  auto history=grid<2>(takeBottom(side,28,4),2);l.undo=history[0];l.redo=history[1];
  l.draftHeading=takeBottom(side,18,7);
  auto actions=takeBottom(side,30,4);
  l.enable=takeRight(actions,std::max(55,actions.w/4),4);
  l.assign=takeLeft(actions,std::max(54,actions.w/3),4);l.detach=actions;
  l.targets=takeBottom(side,29,4);l.search=takeBottom(side,28,4);
  l.assignHeading=takeBottom(side,20,7);
 }else{
  auto actions=grid<2>(takeBottom(side,32,4),2);l.edit=actions[0];l.open=actions[1];
  l.draftHeading=takeBottom(side,18,8);
 }
 l.details=side;return l;
}
// Orthogonal graph routing in the visible gutters. The first/last points
// touch the source and target card; intermediate points stay outside cards.
struct Point {int x,y;bool operator==(const Point&)const=default;};
using Connector=std::vector<Point>;
inline Connector downConnector(Rect from,Rect to,Rect fromLane,Rect toLane,Rect toContent){
 if(from.empty()||to.empty()||fromLane.empty()||toLane.empty()||to.y<=from.bottom())return {};
 const int x=from.x+from.w/2,tx=to.x+to.w/2;
 const int bus=(fromLane.bottom()+toLane.y)/2;
 Connector p{{x,from.bottom()}};
 // If the source shares a lane with a lower row, use the right-hand rail.
 if(from.bottom()+8<fromLane.bottom()){
  const int rail=fromLane.right()-4,turn=from.bottom()+5;
  p.push_back({x,turn});p.push_back({rail,turn});p.push_back({rail,bus});
 }else p.push_back({x,bus});
 // For targets in a second row, approach through the left rail and row gap.
 if(to.y>toContent.y+5){
  const int rail=toContent.x-4,turn=to.y-5;
  p.push_back({rail,bus});p.push_back({rail,turn});p.push_back({tx,turn});
 }else p.push_back({tx,bus});
 p.push_back({tx,to.y});
 return p;
}
// The full-width Arrangement banner feeds the strips below via a shared bus.
inline Connector arrangementConnector(Rect root,Rect track,Rect content){
 if(root.empty()||track.empty()||content.empty()||root.bottom()>=track.y)return {};
 const int x=root.x+root.w/2,tx=track.x+track.w/2,bus=(root.bottom()+content.y)/2;
 Connector p{{x,root.bottom()},{x,bus}};
 if(track.y>content.y+5){
  const int rail=content.x-4,turn=track.y-5;
  p.push_back({rail,bus});p.push_back({rail,turn});p.push_back({tx,turn});
 }else p.push_back({tx,bus});
 p.push_back({tx,track.y});return p;
}
inline Connector soundConnector(Rect from,Rect to){
 if(from.empty()||to.empty())return {};
 if(from.right()<=to.x)return {{from.right(),from.y+from.h/2},{to.x,to.y+to.h/2}};
 if(from.bottom()<=to.y)return {{from.x+from.w/2,from.bottom()},{to.x+to.w/2,to.y}};
 return {};
}
inline std::string shortName(const HierarchyView& view,Id id,std::string fallback="Unassigned"){
 auto* n=view.node(id);if(!n)return fallback;
 auto name=n->name;
 // Factory directory names are useful hints, not claims about a user's
 // overwritten internal slot or about the contents of an opaque alias.
 constexpr std::string_view marker=" | Factory reference: ";
 if(n->origin.unresolved)if(auto pos=n->origin.locator.find(marker);pos!=std::string::npos){
  auto hint=n->origin.locator.substr(pos+marker.size());
  if(auto end=hint.find(" | ");end!=std::string::npos)hint.resize(end);
  return hint+" (factory)"+(name.ends_with(" (independent)")?" (independent)":"");
 }
 // Separate provenance/status from the musical name without changing
 // source metadata (full caption remains in tooltip and report).
 if(name.starts_with("Unresolved layer "))return "Unresolved voice";
 if(n->kind()==Kind::arrangement&&name.starts_with("Song ")){
  if(auto p=name.find(" | ");p!=std::string::npos)return name.substr(p+3);
 }
 if(n->origin.unresolved){
  auto p=name.find(" | Missing backup");if(p==std::string::npos)p=name.find(" | Ambiguous backup");
  if(p!=std::string::npos){
   const bool independent=name.ends_with(" (independent)");name.resize(p);
   if(independent)name+=" (independent)";
  }
 }
 return name;
}
inline std::string assetStatus(const HierarchyView& view,Id id,std::string fallback="Unavailable"){
 const auto* n=view.node(id);if(!n)return fallback;
 if(n->origin.unresolved&&n->origin.locator.find(" | Factory reference: ")!=std::string::npos)
  return "Factory name only - unverified";
 if(n->origin.locator.find(" | Archived candidate")!=std::string::npos)
  return n->origin.unresolved?"Archived candidate - dependencies incomplete":"Archived candidate - unverified";
 if(n->origin.unresolved){
  if(n->origin.locator.find("Missing backup")!=std::string::npos)return "Missing backup";
  if(n->origin.locator.find("Ambiguous")!=std::string::npos)return "Ambiguous source";
  if(n->kind()==Kind::waveform&&n->origin.locator.starts_with("Preset waveform"))return "Preset reference - PCM unavailable";
  return "Incomplete dependencies";
 }
 auto uses=view.project().graph.usedBy(id).size();
 if(uses>1)return "Shared by "+std::to_string(uses)+" references";
 return "Local asset";
}
inline Tier focusTier(const HierarchyView& v){
 switch(v.selection().focus){
 case Focus::track:return Tier::track;
 case Focus::layer:return Tier::layer;
 case Focus::instrument:return Tier::instrument;
 case Focus::sound:return Tier::sound;
 case Focus::waveform:return Tier::waveform;
 case Focus::sample:return Tier::sample;
 case Focus::root:return v.tracks()?Tier::arrangement:Tier::instrument;
 }
 return Tier::instrument;
}
inline std::string contextText(const HierarchyView& v){
 auto b=v.branch();auto s=v.selection();
 if(s.focus==Focus::track&&b.track)
  return "Track "+std::to_string(s.track+1)+" | Ch "+std::to_string(b.track->channel)+" | Level "+std::to_string(b.track->volume)+(b.track->enabled?" | On":" | Off");
 if(s.focus==Focus::layer&&b.layer)
  return "Layer "+std::string(1,char('A'+s.layer))+(b.layer->enabled?" | On":" | Off")+" | Key "+std::to_string(b.layer->low)+"-"+std::to_string(b.layer->high)+" | Vel "+std::to_string(b.layer->velocityLow)+"-"+std::to_string(b.layer->velocityHigh);
 if(s.focus==Focus::sample&&b.zone)
  return "Zone "+std::to_string(s.zone+1)+" | Key "+std::to_string(b.zone->low)+"-"+std::to_string(b.zone->high);
 if(v.node(v.focusedId()))return assetStatus(v,v.focusedId());
 return "No asset at this position";
}
}
