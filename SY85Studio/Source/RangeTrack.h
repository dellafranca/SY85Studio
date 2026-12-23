#pragma once
#include <algorithm>
#include <cmath>
namespace sy85::ui {
// Each grip lies outside its boundary, so a one-note zone still has two grips.
struct RangeTrack {
 int minimum,low,high;
 float start,length;
 float x(int value)const{return start+length*float(value-minimum)/float(127-minimum);}
 float grip(bool left)const{return x(left?low:high)+(left?-5.f:5.f);}
 bool pickLow(float px)const{return px<(grip(true)+grip(false))*.5f;}
 int limit(bool left,int value)const{return left?std::clamp(value,minimum,high):std::clamp(value,low,127);}
 int drag(bool left,int initial,float dx)const{
  if(length<=0)return initial;
  return limit(left,initial+int(std::lround(dx*float(127-minimum)/length)));
 }
};
}
