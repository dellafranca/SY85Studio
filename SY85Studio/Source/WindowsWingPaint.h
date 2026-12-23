#pragma once
// Only the application's own standalone HWND is ever subclassed/frozen.
// The plugin must not manipulate its host's window or renderer.
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <commctrl.h>
 #include <dwmapi.h>
 #include "WorkspaceLayout.h"
 #include "WingCorners.h"

namespace sy85::ui {
inline bool ownsMessageThreadWindow(HWND window) noexcept {
 DWORD process=0;
 return window && ::IsWindow(window)
  && ::GetWindowThreadProcessId(window,&process)==::GetCurrentThreadId()
  && process==::GetCurrentProcessId();
}
// An owned popup is not a child HWND of the instrument and does not share
// its paint area. Never assign an external owner or a child HWND.
inline bool linkOwnedWindow(HWND pane,HWND owner) noexcept {
 if(pane==owner||!ownsMessageThreadWindow(pane)||!ownsMessageThreadWindow(owner)
    ||(::GetWindowLongPtrW(pane,GWL_STYLE)&WS_CHILD)
    ||(::GetWindowLongPtrW(owner,GWL_STYLE)&WS_CHILD))return false;
 if(::GetWindow(pane,GW_OWNER)!=owner)
  ::SetWindowLongPtrW(pane,GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(owner));
 return ::GetWindow(pane,GW_OWNER)==owner;
}
// All native rectangles are in the same Win32 screen-coordinate space.
// Moving both owned panes in one deferred batch avoids a second, independently
// scheduled JUCE setBounds() while the owner is being dragged. Never move the
// owner or another application's window, and never change z-order or focus.
inline DockRect nativeRect(const RECT& r)noexcept{
 return {int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top)};
}
// Query the DWM frame once per peer/DPI/frame style, then follow raw window
// translation using local insets. DWM can lag during a drag; never use its
// moving absolute rectangle to position the panes on each callback.
class VisibleFrameCache {
 HWND window=nullptr;
 UINT dpi=0;
 LONG_PTR style=0;
 bool maximized=false,measured=false;
 FrameInsets cached{};
 static UINT windowDpi(HWND hwnd)noexcept{
  using GetDpi=UINT(WINAPI*)(HWND);
  static const auto read=reinterpret_cast<GetDpi>(::GetProcAddress(::GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
  const UINT d=read?read(hwnd):96;return d?d:96;
 }
 static bool convertToWindowCoordinates(HWND hwnd,RECT& rect)noexcept{
  using Convert=BOOL(WINAPI*)(HWND,LPPOINT);
  static const auto convert=reinterpret_cast<Convert>(::GetProcAddress(::GetModuleHandleW(L"user32.dll"),"PhysicalToLogicalPointForPerMonitorDPI"));
  if(!convert)return false;
  POINT a{rect.left,rect.top},b{rect.right,rect.bottom};
  if(!convert(hwnd,&a)||!convert(hwnd,&b))return false;
  rect={a.x,a.y,b.x,b.y};return true;
 }
public:
 FrameInsets read(HWND hwnd,DockRect raw)noexcept{
  if(!ownsMessageThreadWindow(hwnd))return {};
  const UINT nextDpi=windowDpi(hwnd);
  const auto nextStyle=::GetWindowLongPtrW(hwnd,GWL_STYLE)&(WS_THICKFRAME|WS_CAPTION);
  const bool zoomed=::IsZoomed(hwnd)!=FALSE;
  if(window!=hwnd||dpi!=nextDpi||style!=nextStyle||maximized!=zoomed){
   // Keep a proportional fallback for a DPI transition until new bounds
   // are available; reset for a different window/frame style.
   if(window==hwnd&&dpi&&style==nextStyle&&maximized==zoomed){
    auto scale=[&](int n){return int((int64_t(n)*nextDpi+dpi/2)/dpi);};
    cached={scale(cached.left),scale(cached.top),scale(cached.right),scale(cached.bottom)};
   }else cached={};
   window=hwnd;dpi=nextDpi;style=nextStyle;maximized=zoomed;measured=false;
  }
  if(!measured&&::IsWindowVisible(hwnd)&&!::IsIconic(hwnd)){
   RECT frame{};
   if(SUCCEEDED(::DwmGetWindowAttribute(hwnd,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof(frame)))){
    auto candidate=calculateFrameInsets(raw,nativeRect(frame));
    if(!validFrameInsets(raw,candidate)&&convertToWindowCoordinates(hwnd,frame))
     candidate=calculateFrameInsets(raw,nativeRect(frame));
    if(validFrameInsets(raw,candidate)){cached=candidate;measured=true;}
   }
  }
  return validFrameInsets(raw,cached)?cached:FrameInsets{};
 }
};
struct OwnedWingPosition { HWND pane=nullptr; int width=0; };
inline bool alignOwnedWings(HWND owner,OwnedWingPosition left,OwnedWingPosition right,FrameInsets insets={},int overlap=0) noexcept {
 if(!ownsMessageThreadWindow(owner))return false;
 RECT rect{};
 if(!::GetWindowRect(owner,&rect))return false;
 const DockRect main=visibleFrame(nativeRect(rect),insets);
 struct Move {HWND pane=nullptr;DockRect target{};UINT flags=0;};
 Move moves[2]{};
 int count=0;
 for(int i=0;i<2;++i){
  const auto spec=i==0?left:right;
  if(!spec.pane)continue;
  if(spec.pane==owner||!ownsMessageThreadWindow(spec.pane)
     ||::GetWindow(spec.pane,GW_OWNER)!=owner
     ||(::GetWindowLongPtrW(spec.pane,GWL_STYLE)&WS_CHILD))return false;
  RECT actual{};
  if(!::GetWindowRect(spec.pane,&actual))return false;
  const auto target=dockWing(main,spec.width,i==0,overlap);
  const bool move=actual.left!=target.x||actual.top!=target.y;
  const bool size=actual.right-actual.left!=target.width||actual.bottom-actual.top!=target.height;
  if(!move&&!size)continue; // polling is a no-op after the geometry settles
  UINT flags=SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER;
  if(!move)flags|=SWP_NOMOVE;
  if(!size)flags|=SWP_NOSIZE;
  moves[count++]={spec.pane,target,flags};
 }
 if(count==0)return true;
 auto batch=::BeginDeferWindowPos(count);
 if(!batch)return false;
 for(int i=0;i<count;++i){
  const auto& m=moves[i];
  batch=::DeferWindowPos(batch,m.pane,nullptr,m.target.x,m.target.y,m.target.width,m.target.height,m.flags);
  if(!batch)return false;
 }
 return ::EndDeferWindowPos(batch)!=FALSE;
}
// Window-region cache for an independent owned pane only. The main frame,
// host windows and the renderer are deliberately outside this code path.
// SetWindowRgn transfers ownership on success; never delete that HRGN.
// Geometry is local to the native window, independent of its desktop origin.
class NativeWingCorners {
 HWND lastWindow=nullptr;
 WingOutline last{};
 bool attempted=false,shaped=false;
public:
 enum class Change {unchanged,applied,failed};
 void reset()noexcept{lastWindow=nullptr;last={};attempted=false;shaped=false;}
 bool rounded()const noexcept{return shaped;}
 WingOutline outline()const noexcept{return last;}
 Change update(HWND pane,HWND owner,int radius)noexcept{
  if(pane==owner||!ownsMessageThreadWindow(pane)||!ownsMessageThreadWindow(owner)
     ||::GetWindow(pane,GW_OWNER)!=owner
     ||(::GetWindowLongPtrW(pane,GWL_STYLE)&WS_CHILD))return Change::failed;
  RECT r{};
  if(!::GetWindowRect(pane,&r)||r.right<=r.left||r.bottom<=r.top)return Change::failed;
  const auto next=wingOutline(int(r.right-r.left),int(r.bottom-r.top),radius);
  if(attempted&&lastWindow==pane&&last==next)return Change::unchanged;
  const bool previouslyShaped=lastWindow==pane&&shaped;
  lastWindow=pane;last=next;attempted=true;shaped=false;
  // No redraw of a hidden peer; visible resizes use the existing erase
  // boundary. Pure movement never enters this block.
  const BOOL redraw=::IsWindowVisible(pane);
  if(next.radius==0){
   if(!previouslyShaped||::SetWindowRgn(pane,nullptr,redraw))return Change::applied;
   return Change::failed;
  }
  const auto bands=wingBands(next);
  struct RegionBuffer {RGNDATAHEADER header;RECT rects[wingMaxBands];};
  static_assert(offsetof(RegionBuffer,rects)==sizeof(RGNDATAHEADER));
  RegionBuffer data{};
  const DWORD rectBytes=DWORD(bands.count*sizeof(RECT));
  data.header={DWORD(sizeof(RGNDATAHEADER)),RDH_RECTANGLES,DWORD(bands.count),rectBytes,{0,0,next.width,next.height}};
  for(int n=0;n<bands.count;++n){
   const auto b=bands.bands[size_t(n)];data.rects[n]={b.left,b.top,b.right,b.bottom};
  }
  auto rounded=::ExtCreateRegion(nullptr,DWORD(sizeof(RGNDATAHEADER))+rectBytes,
                                  reinterpret_cast<const RGNDATA*>(&data));
  if(rounded&&::SetWindowRgn(pane,rounded,redraw)){shaped=true;return Change::applied;}
  if(rounded)::DeleteObject(rounded);
  // Do not retain a stale smaller region on a wider pane after a failed
  // resize. Prefer the previous square-window appearance, still usable.
  if(previouslyShaped)::SetWindowRgn(pane,nullptr,redraw);
  return Change::failed;
 }
};
class StandalonePaintBoundary {
 HWND hwnd=nullptr;
 UINT_PTR token()const noexcept{return reinterpret_cast<UINT_PTR>(this);}
 static LRESULT CALLBACK procedure(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
  // The JUCE surface is opaque and paints its entire damaged client area.
  // Do not let DefWindowProc erase it with a white class brush first.
  if(msg==WM_ERASEBKGND)return 1;
  if(msg==WM_NCDESTROY)::RemoveWindowSubclass(window,procedure,id);
  return ::DefSubclassProc(window,msg,wp,lp);
 }
public:
 StandalonePaintBoundary()=default;
 StandalonePaintBoundary(const StandalonePaintBoundary&)=delete;
 StandalonePaintBoundary& operator=(const StandalonePaintBoundary&)=delete;
 ~StandalonePaintBoundary(){detach();}
 bool attach(HWND window) noexcept {
  if(window==hwnd&&valid())return true;
  detach();
  if(!ownsMessageThreadWindow(window))return false;
  if(!::SetWindowSubclass(window,procedure,token(),0))return false;
  hwnd=window;return true;
 }
 bool valid()const noexcept {
  DWORD_PTR data=0;
  return ownsMessageThreadWindow(hwnd)&&::GetWindowSubclass(hwnd,procedure,token(),&data)!=FALSE;
 }
 HWND get()const noexcept{return valid()?hwnd:nullptr;}
 void detach()noexcept {
  if(valid())::RemoveWindowSubclass(hwnd,procedure,token());
  hwnd=nullptr;
 }
};
class NativeWingPaintBatch {
 HWND window=nullptr;
public:
 explicit NativeWingPaintBatch(HWND candidate) noexcept {
  // WM_SETREDRAW must never be used on a hidden or minimized window; on
  // DefWindowProc it temporarily removes WS_VISIBLE.
  if(!ownsMessageThreadWindow(candidate)||!::IsWindowVisible(candidate)||::IsIconic(candidate))return;
  window=candidate;::SendMessageW(window,WM_SETREDRAW,FALSE,0);
 }
 NativeWingPaintBatch(const NativeWingPaintBatch&)=delete;
 NativeWingPaintBatch& operator=(const NativeWingPaintBatch&)=delete;
 ~NativeWingPaintBatch(){
  if(!ownsMessageThreadWindow(window))return;
  ::SendMessageW(window,WM_SETREDRAW,TRUE,0);
  // Commit only the final geometry. No erase pass and no intermediate
  // native peer flush. The cached centre composes into the final paint.
  ::RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_NOERASE|RDW_UPDATENOW|RDW_NOCHILDREN);
 }
};
}
#endif
