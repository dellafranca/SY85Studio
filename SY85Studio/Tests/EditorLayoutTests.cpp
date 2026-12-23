#include "EditorLayout.h"
#include "PanelLCD.h"
#include "PanelTheme.h"
#include "BrandGeometry.h"
#include <cmath>
#include <set>
#include <iostream>
using namespace sy85::ui;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
int main(){
 for(int width: {minWidth,1100,1200,maxWidth})for(bool diagnostics:{false,true})for(bool samples:{false,true})for(bool envelope:{false,true})for(bool waves:{false,true})for(bool librarian:{false,true}){
  int height=requiredHeight(diagnostics,samples,envelope,waves,librarian);
  CHECK(panelHeight(height,diagnostics,samples,envelope,waves,librarian)>=cardHeight);
  CHECK(cardSliderHeight()>=100);
  CHECK(cardWidth(width)-2*cardInset>=105);
  for(int count=1;count<=8;++count){
   CHECK(cardControlsWidth(width,count)<=width-2*margin);
   CHECK(cardControlsWidth(width,count)==cardWidth(width)*count);
  }
  CHECK((width-2*margin-connectionWidth(width))/4>=168);
  CHECK((width-2*margin)/11>=88);
 }
 // Performance header buttons are wholly above the uninterrupted rule.
 CHECK(performanceHeaderControlHeight-2==21);
 CHECK(std::abs(2*performanceHeaderControlTop+performanceHeaderControlHeight-performanceHeaderRuleTop-performanceHeaderInset)<=1);
 CHECK(performanceHeaderControlTop+performanceHeaderControlHeight-1<=performanceHeaderRuleTop-3);
 for(float scale:{.48f,.75f,1.f,1.25f,1.5f,2.f,3.f}){
  const auto controlBottom=std::lround((performanceHeaderControlTop+performanceHeaderControlHeight-1)*scale);
  const auto ruleTop=std::lround(performanceHeaderRuleTop*scale);
  CHECK(controlBottom<ruleTop);
 }
 // Equal navigation buttons centred in the remaining gap, with and
 // without optional sample tools, at every supported logical width.
 CHECK(headerHeight-headerModeLabelHeight-2==34);
 for(int w=minWidth;w<=maxWidth;++w)for(bool samples:{false,true}){
  const int slot=headerButtonSlotWidth(w-2*margin,samples);
  const int free=w-2*margin-headerIdentityWidth-(samples?6:5)*slot;
  const auto pair=centreHeaderNav(free,slot);
  CHECK(pair.cellWidth==slot&&slot>0&&slot<=headerButtonWidth);
  CHECK(pair.x>=0&&pair.x+2*pair.cellWidth<=free);
  CHECK(std::abs(2*pair.x+2*pair.cellWidth-free)<=1);
  if(w>=1120)CHECK(pair.cellWidth==headerButtonWidth);
 }
 CHECK(centreHeaderNav(-2,104).cellWidth==0);
 CHECK(requiredHeight(false,false)==556);
 CHECK(cardSliderHeight()>=116);
 CHECK(requiredHeight(false,false)+performanceExtra-2*margin-headerHeight-transportHeight-voiceHeight-3*spacing>=510);
 CHECK(requiredHeight(true,true)>requiredHeight(false,false));
 // Every channel stays in its physical position regardless of page contents.
 for(int width=minWidth;width<=maxWidth;++width){
  const int w=cardWidth(width), bank=w*channelCount, left=(width-bank)/2;
  CHECK(left>=margin&&left+bank<=width-margin);
  CHECK(w-2*cardInset>=105);
  const int table=width-2*margin-6-2*performanceInset;
  CHECK(performanceColumnEdge(table,0)==performanceLabelWidth);
  CHECK(performanceColumnEdge(table,4)==table);
  for(int i=0;i<4;++i)CHECK(performanceColumnEdge(table,i+1)-performanceColumnEdge(table,i)>=190);
  for(bool native:{false,true}){
   const int available=brandWidth(width,native);
   const float s=brand::scaleFor(float(available),33.0f);
   CHECK(s>=.64f);
   CHECK(brand::markWidth*s+brand::studioWidth+brand::markGap+4.0f<=available+.001f);
   CHECK(brand::glyphHeight*s+4.0f<=33.001f);
  }
  const float screenWidth=float(width-2*margin-42),screenHeight=float(voiceHeight-26);
  for(size_t chars:{size_t(0),size_t(40),size_t(70),size_t(120)}){
   float dot=lcdCellSize(screenWidth,screenHeight,chars);
   CHECK(dot>0&&dot<=3.3f&&dot*16<=screenHeight+.001f);
   CHECK(dot*6*float(std::max<size_t>(40,chars))<=screenWidth+.001f);
   const float col=lcdColumnSize(screenWidth,dot,chars);CHECK(col>=dot-.001f&&col<=dot+.001f&&col*6*float(std::max<size_t>(40,chars))<=screenWidth+.001f);
  }
 }
 auto contains=[](const auto& shape,float origin){
  for(auto p:shape){auto q=brand::transformed(p,origin);if(q.x<0||q.x>brand::markWidth||q.y<0||q.y>brand::glyphHeight)return false;}return true;
 };
 CHECK(contains(brand::letterS,brand::origins[0]));
 CHECK(contains(brand::letterY,brand::origins[1]));
 CHECK(contains(brand::letter8,brand::origins[2]));
 CHECK(contains(brand::eightTop,brand::origins[2]));
 CHECK(contains(brand::eightBottom,brand::origins[2]));
 CHECK(contains(brand::letter5,brand::origins[3]));
 CHECK(cardLabel+cardSelect+cardSliderHeight()+cardLegend+2*cardInset==cardHeight);
 CHECK(performancePanelHeight(baseHeight+performanceExtra,false,false)>=510);
 CHECK(performanceLayerRowHeight(baseHeight+performanceExtra,false,false)>=27);
 CHECK(performanceLayerRowHeight(requiredHeight(true,true)+performanceExtra,true,true)==performanceLayerRowHeight(baseHeight+performanceExtra,false,false));
 CHECK(performancePanelHeight(requiredHeight(true,true)+performanceExtra,true,true)==performancePanelHeight(baseHeight+performanceExtra,false,false));
 CHECK(lcdCellSize(0,50,40)==0);
 CHECK(lcdGlyph(' ')==Glyph{}&&lcdGlyph('A')!=lcdGlyph('a'));
 CHECK(lcdDot(lcdGlyph('A'),2,0)&&!lcdDot(lcdGlyph('A'),0,0));
 CHECK(!lcdDot(lcdGlyph('A'),-1,0)&&!lcdDot(lcdGlyph('A'),4,7));
 std::set<Glyph> glyphs;
 for(char c='A';c<='Z';++c){auto g=lcdGlyph(c);for(auto r:g)CHECK(r<=31);glyphs.insert(g);}
 CHECK(glyphs.size()==26);
 glyphs.clear();for(char c='0';c<='9';++c)glyphs.insert(lcdGlyph(c));
 CHECK(glyphs.size()==10);
 // Contrast targets for small legends and numeric readouts; actual font
 // rasterisation / anti-aliasing are still verified on Windows.
 auto luminance=[](uint32_t c){
  auto ch=[](unsigned n){double s=(n&255)/255.0;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
  return .2126*ch(c>>16)+.7152*ch(c>>8)+.0722*ch(c);
 };
 auto contrast=[&](uint32_t a,uint32_t b){auto x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);};
 CHECK(contrast(theme::silverBottom,theme::chassisTop)>=4.5);
 CHECK(contrast(theme::ink,theme::keyTop)>=4.5);
 CHECK(contrast(theme::ink,theme::activeTop)>=4.5);
 CHECK(contrast(theme::muted,theme::selected)>=4.5);
 CHECK(contrast(theme::digitsInk,theme::digitsBg)>=7);
 CHECK(contrast(theme::lcdInk,theme::lcdBottom)>=4.5);
 CHECK(contrast(theme::commandInk,theme::commandBottom)>=4.5);
 CHECK(contrast(theme::muted,theme::tabSurface)>=4.5);
 std::cout<<"Fixed 8-channel panel, brand fit in both modes, LCD glyphs and palette contrast verified\n";
 return 0;
}
