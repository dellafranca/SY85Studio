#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstddef>
namespace sy85::ui {
// Original 5x7 display glyphs, defined as rows of five light/dark cells.
// The hardware's actual character-generator ROM/font is not used.
using Glyph=std::array<uint8_t,7>;
constexpr Glyph lcdGlyph(char c){
 switch(c){
 case 'A':return {14,17,17,31,17,17,17};
 case 'B':return {30,17,17,30,17,17,30};
 case 'C':return {14,17,16,16,16,17,14};
 case 'D':return {30,17,17,17,17,17,30};
 case 'E':return {31,16,16,30,16,16,31};
 case 'F':return {31,16,16,30,16,16,16};
 case 'G':return {14,17,16,23,17,17,15};
 case 'H':return {17,17,17,31,17,17,17};
 case 'I':return {14,4,4,4,4,4,14};
 case 'J':return {7,2,2,2,18,18,12};
 case 'K':return {17,18,20,24,20,18,17};
 case 'L':return {16,16,16,16,16,16,31};
 case 'M':return {17,27,21,21,17,17,17};
 case 'N':return {17,25,21,19,17,17,17};
 case 'O':return {14,17,17,17,17,17,14};
 case 'P':return {30,17,17,30,16,16,16};
 case 'Q':return {14,17,17,17,21,18,13};
 case 'R':return {30,17,17,30,20,18,17};
 case 'S':return {15,16,16,14,1,1,30};
 case 'T':return {31,4,4,4,4,4,4};
 case 'U':return {17,17,17,17,17,17,14};
 case 'V':return {17,17,17,17,17,10,4};
 case 'W':return {17,17,17,21,21,27,17};
 case 'X':return {17,17,10,4,10,17,17};
 case 'Y':return {17,17,10,4,4,4,4};
 case 'Z':return {31,1,2,4,8,16,31};
 case 'a':return {0,0,14,1,15,17,15};
 case 'b':return {16,16,22,25,17,17,30};
 case 'c':return {0,0,14,17,16,17,14};
 case 'd':return {1,1,13,19,17,17,15};
 case 'e':return {0,0,14,17,31,16,14};
 case 'f':return {6,9,8,28,8,8,8};
 case 'g':return {0,15,17,17,15,1,14};
 case 'h':return {16,16,22,25,17,17,17};
 case 'i':return {4,0,12,4,4,4,14};
 case 'j':return {2,0,6,2,2,18,12};
 case 'k':return {16,16,18,20,24,20,18};
 case 'l':return {12,4,4,4,4,4,14};
 case 'm':return {0,0,26,21,21,21,21};
 case 'n':return {0,0,22,25,17,17,17};
 case 'o':return {0,0,14,17,17,17,14};
 case 'p':return {0,0,30,17,30,16,16};
 case 'q':return {0,0,15,17,15,1,1};
 case 'r':return {0,0,22,25,16,16,16};
 case 's':return {0,0,15,16,14,1,30};
 case 't':return {8,8,30,8,8,9,6};
 case 'u':return {0,0,17,17,17,19,13};
 case 'v':return {0,0,17,17,17,10,4};
 case 'w':return {0,0,17,17,21,21,10};
 case 'x':return {0,0,17,10,4,10,17};
 case 'y':return {0,0,17,17,15,1,14};
 case 'z':return {0,0,31,2,4,8,31};
 case '0':return {14,17,19,21,25,17,14};
 case '1':return {4,12,4,4,4,4,14};
 case '2':return {14,17,1,2,4,8,31};
 case '3':return {30,1,1,14,1,1,30};
 case '4':return {2,6,10,18,31,2,2};
 case '5':return {31,16,16,30,1,1,30};
 case '6':return {14,16,16,30,17,17,14};
 case '7':return {31,1,2,4,8,8,8};
 case '8':return {14,17,17,14,17,17,14};
 case '9':return {14,17,17,15,1,1,14};
 case ' ':return {};
 case '-':return {0,0,0,31,0,0,0};
 case '_':return {0,0,0,0,0,0,31};
 case '+':return {0,4,4,31,4,4,0};
 case '=':return {0,0,31,0,31,0,0};
 case '.':return {0,0,0,0,0,6,6};
 case ',':return {0,0,0,0,6,6,4};
 case ':':return {0,6,6,0,6,6,0};
 case ';':return {0,6,6,0,6,6,4};
 case '/':return {1,1,2,4,8,16,16};
 case '|':return {4,4,4,4,4,4,4};
 case '\\':return {16,16,8,4,2,1,1};
 case '(':return {2,4,8,8,8,4,2};
 case ')':return {8,4,2,2,2,4,8};
 case '[':return {14,8,8,8,8,8,14};
 case ']':return {14,2,2,2,2,2,14};
 case '*':return {0,21,14,31,14,21,0};
 case '&':return {12,18,20,8,21,18,13};
 case '#':return {10,10,31,10,31,10,10};
 case '!':return {4,4,4,4,4,0,4};
 case '%':return {25,25,2,4,8,19,19};
 case '>':return {16,8,4,2,4,8,16};
 case '<':return {1,2,4,8,4,2,1};
 case '\'':return {4,4,8,0,0,0,0};
 case '"':return {10,10,0,0,0,0,0};
 default:return {14,17,1,2,4,0,4};
 }
}
constexpr float lcdCellSize(float width,float height,size_t longest){
 if(width<=0||height<=0)return 0.0f;
 return std::min({3.3f,width/(6.0f*float(std::max<size_t>(40,longest))),height/16.0f});
}
// Square LCD raster dots: 20% narrower than v0.50, without reducing height.
constexpr float lcdColumnSize(float width,float rowStep,size_t cells){
 if(width<=0||rowStep<=0)return 0.0f;
 return std::min(rowStep,width/(6.0f*float(std::max<size_t>(40,cells))));
}
constexpr bool lcdDot(const Glyph& g,int x,int y){return x>=0&&x<5&&y>=0&&y<7&&(g[size_t(y)]&(1u<<(4-x)))!=0;}
}
