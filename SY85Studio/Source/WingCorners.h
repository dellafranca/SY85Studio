#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
namespace sy85::ui {
// An eight-logical-pixel chassis radius, converted with the owner's native
// width ratio rather than the instrument zoom or a wing's current monitor.
inline constexpr int wingCornerLogicalRadius=8,wingMaxRadius=48,wingMaxBands=2*wingMaxRadius+1;
constexpr int nativeWingRadius(int ownerNativeWidth,int ownerLogicalWidth) noexcept{
 if(ownerNativeWidth<=0||ownerLogicalWidth<=0)return wingCornerLogicalRadius;
 return int(std::clamp((int64_t(wingCornerLogicalRadius)*ownerNativeWidth+ownerLogicalWidth/2)/ownerLogicalWidth,int64_t(1),int64_t(wingMaxRadius)));
}
struct WingOutline {
 int width=0,height=0,radius=0;

 constexpr bool operator==(const WingOutline&)const=default;
};
// Both outside and inside corners match the centre window.
constexpr WingOutline wingOutline(int width,int height,int radius)noexcept{
 const int w=std::max(0,width),h=std::max(0,height);
 return {w,h,std::clamp(radius,0,std::min(wingMaxRadius,std::min(w,h)/2))};
}
// Pixel-centre quarter-circle test. Build a bounded list of nonoverlapping,
// top-to-bottom horizontal bands, with symmetric cuts only in the corner rows and no reliance on GDI's round-rectangle edge rounding.
struct WingBand {int left,top,right,bottom;};
struct WingBands {std::array<WingBand,wingMaxBands> bands{};int count=0;};
constexpr WingBands wingBands(WingOutline o)noexcept{
 WingBands result;
 if(o.width<=0||o.height<=0)return result;
 o=wingOutline(o.width,o.height,o.radius);
 const int r=o.radius,diameter=2*r;
 const auto cut=[&](int y){
  const int dy=diameter-2*y-1;
  int x=0;
  for(;x<r;++x){
   const int dx=diameter-2*x-1;
   if(dx*dx+dy*dy<=diameter*diameter)break;
  }
  return x;
 };
 const auto add=[&](int inset,int top,int bottom){
  if(top>=bottom)return;
  const int l=std::min(inset,(o.width-1)/2),rr=o.width-l;
  if(result.count>0){
   auto& previous=result.bands[std::size_t(result.count-1)];
   if(previous.left==l&&previous.right==rr&&previous.bottom==top){previous.bottom=bottom;return;}
  }
  result.bands[std::size_t(result.count++)]={l,top,rr,bottom};
 };
 for(int y=0;y<r;++y)add(cut(y),y,y+1);
 add(0,r,o.height-r);
 for(int y=o.height-r;y<o.height;++y)add(cut(o.height-1-y),y,y+1);
 return result;
}
}
