#pragma once
#include "Codec.h"
#include <cmath>
#include <optional>
#include <string_view>
#include <iterator>
namespace sy85::eg {
enum class Kind { none, amplitude, pitch, filter };
constexpr Kind forPage(int page){
 return page==1?Kind::amplitude:page==2?Kind::pitch:
  (page==0||page==9||page==10)?Kind::filter:Kind::none;
}
constexpr bool initiallyOpen(int page){return page==1||page==2||page==9||page==10;}
constexpr int index(int number){
 for(std::size_t i=0;i<std::size(parameters);++i)if(parameters[i].number==number)return int(i);
 return -1;
}
struct Point {
 int parameter=-1,raw=0,minimum=0,maximum=63;
 std::string_view label;
 float level()const{return float(std::clamp(raw,minimum,maximum)-minimum)/float(std::max(1,maximum-minimum));}
 bool editable()const{return parameter>=0;}
};
struct Rate {int parameter=-1,raw=0;std::string_view label;};
struct Phase {std::vector<Point> points;std::vector<Rate> rates;};
struct Shape {Kind kind=Kind::none;Phase held,release;};
// Shape of the documented stage sequence. Timing is a deliberately schematic,
// bounded monotonic mapping, not measured clock time or native EG emulation.
inline std::optional<Shape> shape(Kind kind,std::span<const uint8_t> voice){
 if(kind==Kind::none||voice.size()!=239)return {};
 auto point=[&](int id,std::string_view label){
  int i=index(id);if(i<0)throw std::logic_error("Missing EG level mapping");
  auto p=parameters[i];return Point{i,voice[p.offset],p.minimum,p.maximum,label};
 };
 auto rate=[&](int id,std::string_view label){
  int i=index(id);if(i<0)throw std::logic_error("Missing EG rate mapping");
  return Rate{i,voice[parameters[i].offset],label};
 };
 auto fixed=[](int value,std::string_view label){return Point{-1,value,0,63,label};};
 auto releaseStart=[](Point p){p.parameter=-1;p.label="Key off";return p;};
 Shape s;s.kind=kind;
 if(kind==Kind::amplitude){
  // The R1/HT mode bit is not decoded: the graph draws both attack and hold
  // alternatives. R4 completes the held envelope; RR releases from current
  // level, illustrated separately from L3.
  s.held={{fixed(0,"Start"),fixed(63,"Peak"),point(120,"L2"),point(121,"L3"),fixed(0,"End")},
          {rate(115,"R1/HT"),rate(116,"R2"),rate(117,"R3"),rate(118,"R4")}};
  s.release={{releaseStart(s.held.points[3]),fixed(0,"End")},{rate(119,"RR")}};
 }else if(kind==Kind::pitch){
  s.held={{point(96,"L0"),point(97,"L1"),point(98,"L2"),point(99,"L3")},{rate(92,"R1"),rate(93,"R2"),rate(94,"R3")}};
  s.release={{releaseStart(s.held.points.back()),point(100,"RL1")},{rate(95,"RR")}};
 }else{
  s.held={{point(146,"L0"),point(147,"L1"),point(148,"L2"),point(149,"L3"),point(150,"L4")},
          {rate(140,"R1"),rate(141,"R2"),rate(142,"R3"),rate(143,"R4")}};
  s.release={{releaseStart(s.held.points.back()),point(151,"RL1"),point(152,"RL2")},{rate(144,"RR1"),rate(145,"RR2")}};
 }
 return s;
}
inline std::vector<float> positions(const Phase& phase){
 std::vector<float> x{0.0f};float total=0;
 // A minimum span keeps every handle legible even at maximum rates.
 for(auto r:phase.rates){total+=1.f+2.f*float(63-std::clamp(r.raw,0,63))/63.f;x.push_back(total);}
 if(total>0)for(auto& value:x)value/=total;
 return x;
}
inline int dragValue(int parameter,int start,float delta,float pixels){
 if(parameter<0||std::size_t(parameter)>=std::size(parameters))return start;
 const auto& p=parameters[parameter];
 int base=std::clamp(start,p.minimum,p.maximum);
 // Horizontal: slower to the right. Vertical: higher upwards.
 float steps=delta*float(p.maximum-p.minimum)/std::max(1.f,pixels);
 return std::clamp(base-int(std::lround(std::clamp(steps,-1000.f,1000.f))),p.minimum,p.maximum);
}
}
