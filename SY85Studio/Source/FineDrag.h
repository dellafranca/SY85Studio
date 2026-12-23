#pragma once
#include <algorithm>
#include <cmath>
namespace sy85::ui {
// Relative precision: at least eight times the ordinary track travel and
// at least four logical pixels per discrete step.
inline int fineDragExtent(double trackPixels,double span,double interval=1.0){
 const double stepExtent=interval>0?4.0*std::abs(span)/interval:0.0;
 return int(std::ceil(std::clamp(std::max(8.0*trackPixels,stepExtent),1.0,1000000.0)));
}
inline float rangeDragMotion(float dx,float trackPixels,int span,bool fine){
 if(!fine||trackPixels<=0)return dx;
 return dx*trackPixels/float(fineDragExtent(trackPixels,span));
}
}
