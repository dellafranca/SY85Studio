#pragma once
#include <array>
#include <cstddef>
namespace sy85::ui::brand {
// Original geometric lettering based on the generated SY85 Studio icon's
// outlined SY, filled 85, silver finish and forward rake. No hardware logo
// trace or proprietary font. Keep these paths resolution independent.
struct Point {float x,y;};
inline constexpr float glyphHeight=38.0f;
inline constexpr float shear=0.22f;
inline constexpr float markWidth=216.4f;
inline constexpr int studioWidth=57;
inline constexpr int markGap=8;
inline constexpr std::array<Point,23> letterS{{
 {7,0},{46,0},{46,7},{10,7},{8,9},{8,14},{10,16},{36,16},
 {42,18},{46,23},{46,32},{40,38},{0,38},{0,31},{35,31},
 {38,28},{38,25},{36,23},{10,23},{4,21},{0,16},{0,6},{3,2}
}};
inline constexpr std::array<Point,9> letterY{{
 {0,0},{11,0},{24,15},{37,0},{48,0},{29,23},{29,38},{20,38},{20,23}
}};
inline constexpr std::array<Point,14> letter8{{
 {6,0},{42,0},{48,6},{48,14},{43,19},{48,24},{48,32},{42,38},
 {6,38},{0,32},{0,24},{5,19},{0,14},{0,6}
}};
inline constexpr std::array<Point,8> eightTop{{
 {10,7},{38,7},{40,9},{40,13},{38,15},{10,15},{8,13},{8,9}
}};
inline constexpr std::array<Point,8> eightBottom{{
 {10,23},{38,23},{40,25},{40,29},{38,31},{10,31},{8,29},{8,25}
}};
inline constexpr std::array<Point,17> letter5{{
 {0,0},{48,0},{48,7},{9,7},{9,15},{38,15},{44,17},{48,23},
 {48,31},{42,38},{0,38},{0,30},{36,30},{39,27},{39,24},{36,22},{0,22}
}};
inline constexpr std::array<float,4> origins{0,53,106,159};
constexpr Point transformed(Point p,float origin){return {p.x+origin+shear*(glyphHeight-p.y),p.y};}
constexpr float scaleFor(float width,float height){
 const float w=(width-studioWidth-markGap-4.0f)/markWidth;
 const float h=(height-4.0f)/glyphHeight;
 return w<h?w:h;
}
}
