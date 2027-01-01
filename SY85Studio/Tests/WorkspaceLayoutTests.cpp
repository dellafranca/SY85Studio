#include "WorkspaceLayout.h"
#include "WingCorners.h"
#include <cassert>
#include <iostream>
using namespace sy85::ui;
int main(){
 static_assert(nativeWingRadius(1120,1120)==8);
 static_assert(nativeWingRadius(1400,1120)==10);
 static_assert(nativeWingRadius(1680,1120)==12);
 static_assert(nativeWingRadius(2240,1120)==16);
 static_assert(nativeWingRadius(0,1120)==8);
 static_assert(nativeWingRadius(100000,1)==48);
 static_assert(nativeWingRadius(1,100000)==1);
 static_assert(wingOutline(10,7,8).radius==3);
 static_assert(wingOutline(10,7,-1).radius==0);
 static_assert(wingOutline(-1,7,8).width==0);
 for(int w:{1,2,16,300,500})for(int h:{1,8,600,1200})for(int r:{0,1,8,12,48}){
  const auto shape=wingOutline(w,h,r);
  assert(shape.width==w&&shape.height==h);
  assert(shape.radius>=0&&2*shape.radius<=std::min(w,h));
  const auto bands=wingBands(shape);
  assert(bands.count>0&&bands.count<=wingMaxBands);
  int y=0;
  for(int b=0;b<bands.count;++b){
   const auto row=bands.bands[b];
   assert(row.top==y&&row.bottom>y);
   assert(row.left==w-row.right&&row.left>=0&&row.left<=shape.radius&&row.right>row.left);
   const auto mirror=bands.bands[bands.count-1-b];
   assert(mirror.left==row.left&&mirror.right==row.right&&mirror.top==h-row.bottom&&mirror.bottom==h-row.top);
   if(row.top<=h/2&&row.bottom>h/2)assert(row.left==0&&row.right==w);
   y=row.bottom;
  }
  assert(y==h);
  if(shape.radius>=4)assert(bands.bands[0].left>0&&bands.bands[0].right<w);
 }
 const DockRect raw{100,50,1120,800}, vis{108,50,1104,792};
 const auto inset=calculateFrameInsets(raw,vis);
 assert((inset==FrameInsets{8,0,8,8}));
 assert(validFrameInsets(raw,inset));
 assert(!validFrameInsets(raw,{-1,0,8,8}));
 assert(!validFrameInsets(raw,{0,0,8,8}));
 assert(!validFrameInsets(raw,{2147483647,0,8,8}));
 assert(visibleFrame(raw,{900,0,900,8}).width==raw.width);
 for(int x:{-3000,0,100,3000})for(int y:{-900,50,2000}){
  DockRect moved{x,y,raw.width,raw.height};
  auto v=visibleFrame(moved,inset);
  auto l=dockWing(v,300,true,dockSeamOverlap),r=dockWing(v,350,false,dockSeamOverlap);
  assert(l.x+l.width==v.x+1&&r.x==v.x+v.width-1);
  assert(l.y==v.y&&r.y==v.y&&l.height==v.height&&r.height==v.height);
 }
 for(int lx:{0,300})for(int rx:{0,350})for(auto work:{DockRect{0,0,1920,1040},DockRect{-2560,-800,2560,1400},DockRect{-1200,40,1200,700}}){
  const auto startup=centreStartupGroup(raw,inset,work,lx,rx,dockSeamOverlap);
  auto v=visibleFrame(startup,inset);
  assert(startup.width==raw.width&&startup.height==raw.height);
  const int left=lx?dockWing(v,lx,true,1).x:v.x;
  const int right=rx?dockWing(v,rx,false,1).x+rx:v.x+v.width;
  assert(std::abs(left+right-2*work.x-work.width)<=1);
  assert(std::abs(2*v.y+v.height-2*work.y-work.height)<=1);
 }
 assert(wingPhysicalWidth(278,1120,1120,1120)==scaledWidth(278+dividerWidth+2*margin,1120));
 std::cout<<"Four-corner shapes, visible-frame docking and centred launch group passed\n";
 static_assert(workspaceFit==886); // 34px FX routing and capture toolbar
 assert(openingHeight(1120,740,1040,true)==886);
 assert(openingHeight(1120,740,900,true)==852);
 assert(openingHeight(1120,740,900,false)==820);
 assert(openingHeight(1120,740,728,true)==680);
 assert(openingHeight(1120,980,1440,true)==980);
 for(int w=540;w<=1350;++w){
  const int fit=openingHeight(w,480,1800,false);
  for(bool app:{false,true})for(int usable:{600,720,800,900,1040,1400,2160}){
   const int height=openingHeight(w,480,usable,app);
   assert(height<=usable-(app?48:80)&&height>=480);
   assert(height==std::min(fit,usable-(app?48:80)));
  }
  int viewport=fit*workspaceMinWidth/w-workspaceChrome;
  assert(viewport>=workspaceBodyHeight(true,false,false,false));
  assert(viewport>=workspaceBodyHeight(false,true,false,false));
  assert(viewport>=workspaceBodyHeight(false,false,true,false));
  assert(viewport>=workspaceBodyHeight(false,false,false,true));
 }
 std::cout<<"Opening height, scaled content fit, retained tall windows and screen limits passed\n";
 WorkspacePreferences p;
 // Opening an old session cannot hide the Browser or detach it from the
 // graph. Saved widths and diagnostics visibility are retained.
 for(bool detached:{false,true})for(bool visible:{false,true})for(bool log:{false,true}){
  WorkspacePreferences old{visible,log,317,411,940,861,false,detached,false};
  permanentBrowser(old);
  assert(old.browser&&!old.detachedSides&&old.sideModeInitialized);
  assert(old.browserWidth==317&&old.diagnostics==log&&old.width==940&&old.height==861);
  assert(contentColumns(old).browserWidth==317);
 }
 assert(!p.reserveSides&&p.browser&&!p.diagnostics);
 const auto initial=workspaceColumns(p);
 assert(initial.editorWidth==workspaceMinWidth&&initial.total()==workspaceMinWidth+278+dividerWidth);
 // Fixed centre is the unconditional layout rule, regardless of which
 // wing is hidden or whether the window reserves hidden wings.
 for(int base=540;base<=1350;++base)for(bool l:{false,true})for(bool r:{false,true})
 for(int a:{-1,238,278,420,999})for(int b:{-1,284,330,500,999}){
  p={l,r,a,b,base,740,false};auto c=workspaceColumns(p);
  assert(c.browserWidth==(l?std::clamp(a,238,420):0));
  assert(c.diagnosticsWidth==(r?std::clamp(b,284,500):0));
  assert(c.total()-c.left()-c.diagnosticsWidth-c.rightDivider==workspaceMinWidth);
  const auto width=scaledWidth(c.total(),base);
  assert(centreFor(width,c.total())==base);
  assert(width>=base&&width<=2751);
  const auto body=workspaceContentWidth(c.editorWidth-28,20)-8;
  assert(body/8>=125&&body/11>=95);
  auto full=p;full.browser=full.diagnostics=true;
  const auto expected=workspaceColumns(full);
  auto compact=p;
  for(bool reserve:{false,true}){
   p=compact;p.reserveSides=reserve;
   auto frame=workspaceColumns(p);auto content=contentColumns(p);
   assert(content.total()==frame.total()&&content.left()==frame.left());
   assert(content.editorWidth==workspaceMinWidth);
   assert(content.browserWidth==frame.browserWidth&&content.diagnosticsWidth==frame.diagnosticsWidth);
   if(reserve)assert(frame.total()==expected.total()&&frame.left()==expected.left());
   else assert(frame.total()==c.total());
   for(bool nextLeft:{false,true})for(bool nextRight:{false,true}){
    auto after=p;after.browser=nextLeft;after.diagnostics=nextRight;
    const auto next=contentColumns(after);
    const auto resize=wingResize(after,frame.left(),p.height);
    assert(next.editorWidth==workspaceMinWidth);
    assert(resize.centre==base&&resize.height==740);
    assert(resize.width==scaledWidth(next.total(),base));
    assert(resize.shift+scaledWidth(next.left(),base)==scaledWidth(frame.left(),base));
    const int mid=scaledWidth(next.left(),base)+base/2;
    const auto title=centredTitleSpan(mid,80,resize.width-160);
    assert(title.width>0&&title.x>=80&&title.x+title.width<=resize.width-80);
    assert(title.x+title.width/2==mid);
    const int beforeMid=scaledWidth(frame.left(),base)+base/2;
    assert(resize.shift+mid==beforeMid);
    assert(layoutCentre(resize.width,next.total(),base,true)==base);
    // Even a temporary host constraint or one-pixel rounding mismatch is
    // not a reason to infer a different scale during an internal toggle.
    assert(layoutCentre(std::max(1,resize.width-13),next.total(),base,true)==base);
    assert(layoutCentre(resize.width,next.total(),base,false)==base);
    if(reserve)assert(resize.width==scaledWidth(frame.total(),base)&&resize.shift==0);
    if(!nextLeft&&!nextRight&&!reserve)assert(resize.width==base);
   }
  }
 }
 // Simulate a long sequence of compact panel toggles at non-default scale.
 p={true,false,317,411,997,861,false};int outer=scaledWidth(workspaceColumns(p).total(),p.width);
 for(int i=0;i<1000;++i){
  const auto old=workspaceColumns(p);p.browser=!p.browser;if(i%3==0)p.diagnostics=!p.diagnostics;
  const auto next=contentColumns(p);const auto plan=wingResize(p,old.left(),p.height);
  outer=plan.width;assert(layoutCentre(outer,next.total(),p.width,true)==997);
  assert(scaledWidth(next.editorWidth,p.width)==997&&plan.height==861);
 }
 // Manual resize remains possible, and the chosen new scale is retained
 // across later toggles.
 auto frame=workspaceColumns(p);
 p.width=layoutCentre(scaledWidth(frame.total(),1203),frame.total(),997,false);
 assert(p.width==1203);p.browser=p.diagnostics=false;
 const auto plan=wingResize(p,frame.left(),861);
 assert(plan.width==1203&&plan.centre==1203);
 std::cout<<"Fixed centre, exact wing-only resize plans, reserved visibility-only mode, repeated toggles and independent manual resize passed\n";
 // Long/tiny title safe regions cannot move the text towards a wing.
 assert(centredTitleSpan(200,50,400).x==50);
 assert(centredTitleSpan(200,50,400).width==300);
 assert(centredTitleSpan(500,50,400).width==0);
 assert(centredTitleSpan(200,210,0).width==0);
 // Independent wings are not part of the main frame at any scale, even if
 // both are visible or their dimensions change. Owner geometry is immutable.
 for(int width=540;width<=1350;++width)for(bool left:{false,true})for(bool right:{false,true}){
  WorkspacePreferences detached{left,right,317,411,width,861,false,true,true};
  auto frame=contentColumns(detached);auto plan=wingResize(detached,0,861);
  assert(frame.total()==workspaceMinWidth&&frame.left()==0);
  assert(plan.width==width&&plan.height==861&&plan.shift==0&&plan.centre==width);
  detached.browserWidth=browserMax;detached.diagnosticsWidth=diagnosticsMax;
  assert(wingResize(detached,0,861).width==width);
 }
 // Across edges and mixed monitor origins the wings stay adjacent rather
 // than being clamped into the instrument. Height is not screen-limited.
 DockRect owner{500,50,1120,800};
 auto left=dockWing(owner,300,true),right=dockWing(owner,360,false);
 assert(left.x==200&&left.y==50&&left.width==300&&left.height==800);
 assert(right.x==1620&&right.width==360);
 owner={10,60,1900,1100};
 left=dockWing(owner,400,true);right=dockWing(owner,500,false);
 assert(left.x==-390&&right.x==1910&&left.y==60&&left.height==1100);
 owner={-1400,-100,900,700};
 left=dockWing(owner,300,true);right=dockWing(owner,350,false);
 assert(left.x==-1700&&right.x==-500&&right.y==-100);
 for(int x=-4000;x<=5000;x+=11)for(int y:{-1100,-200,0,60,1500})
 for(int w:{540,1120,1940,4000})for(int height:{480,800,1300,2200}){
  DockRect centre{x,y,w,height};
  auto l=dockWing(centre,317,true),r=dockWing(centre,411,false);
  assert(l.x+l.width==centre.x&&r.x==centre.x+centre.width);
  assert(l.y==centre.y&&r.y==centre.y&&l.height==height&&r.height==height);
  assert(l.width==317&&r.width==411);
  // Drag across an arbitrary monitor boundary or return to the old point.
  auto translated=centre;translated.x+=93;translated.y-=47;
  auto l2=dockWing(translated,317,true),r2=dockWing(translated,411,false);
  assert(l2.x-l.x==93&&r2.x-r.x==93&&l2.y-l.y==-47&&r2.y-r.y==-47);
  assert(dockWing(centre,317,true).x==l.x&&dockWing(centre,411,false).x==r.x);
 }
 assert(dockWing({0,0,10,0},0,true).width==1);
 std::cout<<"Edge-independent docking, constant widths, virtual monitor origins and drag invariants passed\n";
 ConnectionRead sync;
 assert(!sync.poll(10,true,true,true)&&!sync.poll(609,true,true,true));
 assert(sync.poll(610,true,true,true)&&!sync.poll(50000,true,true,true));
 assert(!sync.poll(51000,false,true,true)&&!sync.poll(52000,true,true,true));
 assert(!sync.poll(53000,true,false,true)&&!sync.poll(54000,true,true,true));
 sync.reset();assert(!sync.poll(1,true,true,true)&&!sync.poll(610,true,true,false));
 assert(!sync.poll(620,true,true,true)&&sync.poll(1220,true,true,true));
 std::cout<<"Centre scaling, all wing states, divider limits, connection debounce and recall protection passed\n";
}
