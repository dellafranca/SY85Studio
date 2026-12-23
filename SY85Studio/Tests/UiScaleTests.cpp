#include "UiScale.h"
#include <cassert>
int main(){using namespace sy85::ui; for(int h:{556,836,1086,1500})for(int w:{800,1280,1920})for(int a:{600,768,1080}){auto s=fitScale(1120,h,w,a);assert(s>0&&s<=1);assert(scaledExtent(1120,s)<=w);assert(scaledExtent(h,s)<=a);}assert(fitScale(1120,556,1920,1080)==1.0);}
