#pragma once
#include <algorithm>
#include <cmath>
namespace sy85::ui {
inline double fitScale(int width,int height,int availableWidth,int availableHeight,double cap=1.0){
 return std::max(0.01,std::min({cap,double(std::max(1,availableWidth))/std::max(1,width),double(std::max(1,availableHeight))/std::max(1,height)}));
}
inline int scaledExtent(int extent,double scale){return std::max(1,int(std::floor(extent*scale)));}
}
