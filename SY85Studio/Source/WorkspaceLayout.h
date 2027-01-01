#pragma once
#include <algorithm>
#include "EditorLayout.h"
#include <cstdint>
namespace sy85::ui {
inline constexpr int workspaceMinWidth=1120,dividerWidth=7,browserMin=238,browserMax=420,diagnosticsMin=284,diagnosticsMax=500;
struct WorkspacePreferences {
 bool browser=true,diagnostics=false;
 int browserWidth=278,diagnosticsWidth=330,width=1120,height=740; // width of instrument including margins
 bool reserveSides=false; // compact window with a fixed-width centre; per instance
 bool detachedSides=false,sideModeInitialized=false; // standalone-only independent wings
};
// Legacy project preferences may hide the Browser or place it in a separate
// window. The graph workspace always keeps it docked and visible.
constexpr void permanentBrowser(WorkspacePreferences& p){
 p.browser=true;p.detachedSides=false;p.sideModeInitialized=true;
}
struct WorkspaceColumns {
 int browserWidth,editorWidth,diagnosticsWidth,leftDivider,rightDivider;
 constexpr int left()const{return browserWidth+leftDivider;}
 constexpr int total()const{return left()+editorWidth+diagnosticsWidth+rightDivider;}
};
constexpr WorkspaceColumns workspaceColumns(const WorkspacePreferences& p){
 const bool left=p.browser||p.reserveSides,right=p.diagnostics||p.reserveSides;
 return {left?std::clamp(p.browserWidth,browserMin,browserMax):0,workspaceMinWidth,
         right?std::clamp(p.diagnosticsWidth,diagnosticsMin,diagnosticsMax):0,
         left?dividerWidth:0,right?dividerWidth:0};
}
// Toggling a wing changes only the outer column allocation, never the
// instrument's logical width. Reserved mode keeps the unused wings as
// placeholders, not more instrument space.
constexpr WorkspaceColumns contentColumns(const WorkspacePreferences& p){
 return p.detachedSides?WorkspaceColumns{0,workspaceMinWidth,0,0,0}:workspaceColumns(p);
}
constexpr int scaledWidth(int logical,int centre){return (logical*centre+workspaceMinWidth/2)/workspaceMinWidth;}
constexpr int centreFor(int outer,int logical){return (outer*workspaceMinWidth+logical/2)/logical;}
// Wing operations retain the user's established centre scale. Only an actual
// external/window resize may establish a different scale.
constexpr int layoutCentre(int outer,int logical,int savedCentre,bool wingsOnly){
 return std::max(1,wingsOnly?savedCentre:centreFor(outer,logical));
}
struct TitleSpan {int x,width;};
// Keep the title centred over the instrument, with symmetric clipping to the
// available title-bar space between the platform's buttons.
constexpr TitleSpan centredTitleSpan(int centre,int availableX,int availableWidth){
 const int end=availableX+std::max(0,availableWidth);
 const int half=std::max(0,std::min(centre-availableX,end-centre));
 return {centre-half,2*half};
}
struct WingResize {
 int width,height,centre,shift;
};
constexpr WingResize wingResize(const WorkspacePreferences& p,int previousLeft,int height){
 const auto columns=contentColumns(p);
 return {scaledWidth(columns.total(),p.width),height,p.width,
         scaledWidth(previousLeft,p.width)-scaledWidth(columns.left(),p.width)};
}
// Companion panes remain attached to the owner's edges in virtual-screen
// coordinates. Do not clamp to a monitor: that would make panes slide over
// the instrument, and jump when the active monitor changes.
struct DockRect {int x,y,width,height;};
// DWM's visible frame excludes the invisible resize border of the main
// window. Store local insets instead of cached screen coordinates so a
// translated owner always produces the exact same seam.
struct FrameInsets {int left=0,top=0,right=0,bottom=0;constexpr bool operator==(const FrameInsets&)const=default;};
constexpr bool validFrameInsets(DockRect raw,FrameInsets i)noexcept{
 return i.left>=0&&i.top>=0&&i.right>=0&&i.bottom>=0
  &&i.left<=64&&i.top<=64&&i.right<=64&&i.bottom<=64
  &&i.left-i.right>=-2&&i.left-i.right<=2
  &&raw.width>i.left+i.right&&raw.height>i.top+i.bottom;
}
constexpr FrameInsets calculateFrameInsets(DockRect raw,DockRect visible)noexcept{
 return {visible.x-raw.x,visible.y-raw.y,raw.x+raw.width-visible.x-visible.width,raw.y+raw.height-visible.y-visible.height};
}
constexpr DockRect visibleFrame(DockRect raw,FrameInsets i)noexcept{
 if(!validFrameInsets(raw,i))return raw;
 return {raw.x+i.left,raw.y+i.top,raw.width-i.left-i.right,raw.height-i.top-i.bottom};
}
inline constexpr int dockSeamOverlap=1; // physical pixel, only the frame edge
constexpr int seamOverlap(int width,int overlap)noexcept{return std::clamp(overlap,0,std::max(0,width-1));}
constexpr DockRect dockWing(DockRect owner,int requestedWidth,bool left,int overlap=0){
 const int w=std::max(1,requestedWidth),lap=seamOverlap(w,overlap);
 return {left?owner.x-w+lap:owner.x+owner.width-lap,owner.y,w,std::max(1,owner.height)};
}
constexpr int wingPhysicalWidth(int width,int centre,int ownerNativeWidth,int ownerLogicalWidth)noexcept{
 const int pixels=scaledWidth(width+dividerWidth+2*margin,centre);
 return ownerLogicalWidth>0&&ownerNativeWidth>0
  ?std::max(1,int((int64_t(pixels)*ownerNativeWidth+ownerLogicalWidth/2)/ownerLogicalWidth)):std::max(1,pixels);
}
// Exactly centre the visible group, not the invisible owner frame. This
// position is used only once at startup; later wing toggles never move it.
constexpr DockRect centreStartupGroup(DockRect raw,FrameInsets insets,DockRect work,int left,int right,int overlap=0)noexcept{
 const auto centre=visibleFrame(raw,insets);
 const int l=std::max(0,left-seamOverlap(left,overlap)),r=std::max(0,right-seamOverlap(right,overlap));
 const int groupWidth=centre.width+l+r;
 return {work.x+(work.width-groupWidth)/2+l-(centre.x-raw.x),
         work.y+(work.height-centre.height)/2-(centre.y-raw.y),raw.width,raw.height};
}
constexpr int workspaceContentWidth(int width,int scrollbar){return std::max(1,width-scrollbar);}
// Share the actual scroll content geometry with the one-time opening size.
// Optional stacked tools may scroll. Ordinary pages share a stable outer height.
constexpr int workspaceBodyHeight(bool performance,bool fx,bool waves,bool envelope){
 return (performance?620:tabsHeight+cardHeight+toolsHeight+3*spacing+
   (fx?effectsHeight:0)+(waves?waveBrowserHeight:0)+(envelope?envelopeHeight:0))+12;
}
constexpr int workspaceChrome=2*margin+headerHeight+transportHeight+voiceHeight+3*spacing;
constexpr int workspaceFit=workspaceChrome+std::max(workspaceBodyHeight(true,false,false,false),
                                                    workspaceBodyHeight(false,true,false,false));
constexpr int openingHeight(int centre,int remembered,int usableHeight,bool standalone){
 const int target=(workspaceFit*centre+workspaceMinWidth-1)/workspaceMinWidth;
 const int available=std::clamp(usableHeight-(standalone?48:80),480,1600);
 return std::clamp(std::max(target,remembered),480,available);
}
class ConnectionRead {
 bool used=false;
 std::uint64_t due=0;
public:
 void reset(){due=0;used=false;}
 bool poll(std::uint64_t now,bool ready,bool empty,bool idle){
  if(!ready){reset();return false;}
  if(used)return false;
  if(!empty){used=true;return false;}
  if(!idle){due=0;return false;}
  if(!due){due=now+600;return false;}
  if(now<due)return false;
  used=true;return true;
 }
};
}
