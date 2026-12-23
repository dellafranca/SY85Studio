// Windows-only smoke test: actual Win32 messages on a private off-screen
// tool window, not an Ableton/JUCE peer and not a visual flicker test.
#define JUCE_WINDOWS 1
#include "WindowsWingPaint.h"
#include <iostream>
static unsigned erases=0,positions=0;
static LRESULT CALLBACK testProc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_WINDOWPOSCHANGING)++positions;
 if(msg==WM_ERASEBKGND){++erases;return 1;}
 return DefWindowProcW(window,msg,wp,lp);
}
#define CHECK(expr) do {if(!(expr)){std::cerr<<"Failed: " #expr "\n";return 1;}}while(false)
int main(){
 const auto instance=GetModuleHandleW(nullptr);
 WNDCLASSW klass{};klass.lpfnWndProc=testProc;klass.hInstance=instance;klass.lpszClassName=L"SY85WingPaintSmoke";
 CHECK(RegisterClassW(&klass)!=0);
 auto hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,klass.lpszClassName,L"",WS_POPUP,
                           -30000,-30000,64,64,nullptr,nullptr,instance,nullptr);
 CHECK(hwnd!=nullptr);
 sy85::ui::StandalonePaintBoundary boundary;
 CHECK(!boundary.attach(nullptr));
 CHECK(boundary.attach(hwnd)&&boundary.valid()&&boundary.get()==hwnd);
 const auto count=erases;
 CHECK(SendMessageW(hwnd,WM_ERASEBKGND,0,0)==1&&erases==count);
 {sy85::ui::NativeWingPaintBatch batch(hwnd);}
 CHECK(!IsWindowVisible(hwnd)); // never resurrect a hidden window
 ShowWindow(hwnd,SW_SHOWNOACTIVATE);
 CHECK(IsWindowVisible(hwnd));
 {
  sy85::ui::NativeWingPaintBatch batch(hwnd);
  CHECK(SetWindowPos(hwnd,nullptr,-30000,-30000,97,71,SWP_NOACTIVATE|SWP_NOZORDER));
 }
 CHECK(IsWindowVisible(hwnd));
 RECT rect{};CHECK(GetClientRect(hwnd,&rect)&&rect.right==97&&rect.bottom==71);
 // An independent pane is an owned top-level HWND, not a child. Visibility
 // changes must not alter the owner's native rectangle.
 auto pane=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,klass.lpszClassName,L"",WS_POPUP,
                           -30100,-30000,90,71,nullptr,nullptr,instance,nullptr);
 CHECK(pane&&sy85::ui::linkOwnedWindow(pane,hwnd)&&GetWindow(pane,GW_OWNER)==hwnd);
 CHECK(!sy85::ui::linkOwnedWindow(hwnd,hwnd));
 RECT ownerBefore{},ownerAfter{};CHECK(GetWindowRect(hwnd,&ownerBefore));
 for(int n=0;n<4;++n){ShowWindow(pane,SW_SHOWNOACTIVATE);ShowWindow(pane,SW_HIDE);}
 CHECK(GetWindowRect(hwnd,&ownerAfter)&&EqualRect(&ownerBefore,&ownerAfter));
 // Native docking uses one deferred batch, including negative and
 // off-work-area positions, with no move on an already aligned pair.
 auto right=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,klass.lpszClassName,L"",WS_POPUP,
                           -29800,-30000,100,71,nullptr,nullptr,instance,nullptr);
 CHECK(right&&sy85::ui::linkOwnedWindow(right,hwnd));
 CHECK(!sy85::ui::alignOwnedWings(hwnd,{hwnd,90},{right,100}));
 for(int x:{-30000,-25,1800,5000,-30000}){
  CHECK(SetWindowPos(hwnd,nullptr,x,-40,97,71,SWP_NOACTIVATE|SWP_NOZORDER));
  CHECK(GetWindowRect(hwnd,&ownerBefore));
  CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,90},{right,100}));
  RECT l{},r{};CHECK(GetWindowRect(pane,&l)&&GetWindowRect(right,&r));
  CHECK(l.right==ownerBefore.left&&r.left==ownerBefore.right);
  CHECK(l.top==ownerBefore.top&&r.top==ownerBefore.top&&l.bottom==ownerBefore.bottom&&r.bottom==ownerBefore.bottom);
  CHECK(l.right-l.left==90&&r.right-r.left==100);
  CHECK(GetWindowRect(hwnd,&ownerAfter)&&EqualRect(&ownerBefore,&ownerAfter));
  const auto before=positions;
  CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,90},{right,100})&&positions==before);
 }
 // Synthetic invisible resize margins: verify the visible edge is covered.
 CHECK(GetWindowRect(hwnd,&ownerBefore));
 CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,90},{right,100},{6,0,6,4},1));
 RECT seamLeft{},seamRight{};
 CHECK(GetWindowRect(pane,&seamLeft)&&GetWindowRect(right,&seamRight));
 CHECK(seamLeft.right==ownerBefore.left+7&&seamRight.left==ownerBefore.right-7);
 CHECK(seamLeft.top==ownerBefore.top&&seamLeft.bottom==ownerBefore.bottom-4);
 CHECK(GetWindowRect(hwnd,&ownerAfter)&&EqualRect(&ownerBefore,&ownerAfter));
 CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,90},{right,100}));
 // Outer corners are truly excluded from the native clip/hit area, not
 // painted with a desktop-coloured rectangle. Both inner and outer corners are rounded.
 sy85::ui::NativeWingCorners leftCorners,rightCorners;
 using Change=sy85::ui::NativeWingCorners::Change;
 CHECK(leftCorners.update(hwnd,hwnd,8)==Change::failed);
 CHECK(leftCorners.update(pane,right,8)==Change::failed);
 CHECK(leftCorners.update(pane,hwnd,8)==Change::applied);
 CHECK(rightCorners.update(right,hwnd,8)==Change::applied);
 CHECK(leftCorners.rounded()&&rightCorners.rounded());
 auto region=CreateRectRgn(0,0,0,0);CHECK(region!=nullptr);
 CHECK(GetWindowRgn(pane,region)!=ERROR);
 CHECK(!PtInRegion(region,0,0)&&!PtInRegion(region,0,70));
 CHECK(!PtInRegion(region,89,0)&&!PtInRegion(region,89,70));
 CHECK(PtInRegion(region,0,35)&&PtInRegion(region,45,35));
 CHECK(GetWindowRgn(right,region)!=ERROR);
 CHECK(!PtInRegion(region,99,0)&&!PtInRegion(region,99,70));
 CHECK(!PtInRegion(region,0,0)&&!PtInRegion(region,0,70));
 CHECK(PtInRegion(region,99,35));
 const auto beforeShape=positions;
 CHECK(leftCorners.update(pane,hwnd,8)==Change::unchanged);
 CHECK(rightCorners.update(right,hwnd,8)==Change::unchanged);
 CHECK(positions==beforeShape); // no SetWindowRgn during a settled sync
 CHECK(SetWindowPos(hwnd,nullptr,-29500,-40,97,71,SWP_NOACTIVATE|SWP_NOZORDER));
 CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,90},{right,100}));
 const auto beforeMove=positions;
 CHECK(leftCorners.update(pane,hwnd,8)==Change::unchanged);
 CHECK(rightCorners.update(right,hwnd,8)==Change::unchanged);
 CHECK(positions==beforeMove);
 // Resize owner and pane, then rebuild only the changed local outline.
 CHECK(GetWindowRect(hwnd,&ownerBefore));
 CHECK(sy85::ui::alignOwnedWings(hwnd,{pane,125},{right,100}));
 CHECK(leftCorners.update(pane,hwnd,12)==Change::applied);
 CHECK(rightCorners.update(right,hwnd,8)==Change::unchanged);
 CHECK(GetWindowRgn(pane,region)!=ERROR);
 CHECK(!PtInRegion(region,0,0)&&!PtInRegion(region,124,0));
 CHECK(!PtInRegion(region,124,70)&&PtInRegion(region,0,35)&&PtInRegion(region,124,35));
 CHECK(GetWindowRect(hwnd,&ownerAfter)&&EqualRect(&ownerBefore,&ownerAfter));
 CHECK(leftCorners.update(pane,hwnd,0)==Change::applied&&!leftCorners.rounded());
 CHECK(GetWindowRgn(pane,region)==ERROR);
 DeleteObject(region);
 DestroyWindow(right);
 DestroyWindow(pane);
 boundary.detach();CHECK(!boundary.valid());
 SendMessageW(hwnd,WM_ERASEBKGND,0,0);CHECK(erases>count);
 CHECK(boundary.attach(hwnd));
 DestroyWindow(hwnd);CHECK(!boundary.valid());
 UnregisterClassW(klass.lpszClassName,instance);
 std::cout<<"Win32 erase guard, hidden-window safety, redraw restoration and native resize, adjacent position batch and four-corner masks tested\n";
}
