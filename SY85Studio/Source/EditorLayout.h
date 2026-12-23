#pragma once
#include <algorithm>
namespace sy85::ui {
// Shared geometry for tests and the JUCE panel. Fixed 8 physical channels,
// even when a page has fewer than eight editable parameters.
inline constexpr int minWidth=1000,maxWidth=1800,baseHeight=556,margin=14;
inline constexpr int headerHeight=50,transportHeight=38,settingsHeight=38,sampleHeight=38;
inline constexpr int headerIdentityWidth=200,headerModeLabelHeight=14,headerButtonWidth=104;
inline constexpr int headerGroupGap=8;
constexpr int headerButtonSlotWidth(int headingWidth,bool samples)noexcept{
 return std::min(headerButtonWidth,std::max(0,headingWidth-headerIdentityWidth-2*headerGroupGap)/(samples?8:7));
}
struct HeaderNavPair {int x,cellWidth;};
constexpr HeaderNavPair centreHeaderNav(int freeWidth,int slotWidth)noexcept{
 const int span=std::max(0,freeWidth);
 const int cell=std::clamp(slotWidth,0,span/2);
 return {(span-2*cell)/2,cell};
}
inline constexpr int voiceHeight=84,tabsHeight=36,toolsHeight=34,diagnosticHeight=174,performanceExtra=280,libraryHeight=324,waveBrowserHeight=236,envelopeHeight=218,spacing=6;
inline constexpr int effectsHeight=328;
inline constexpr int cardHeight=240,cardLabel=25,cardSelect=28,cardLegend=18,cardInset=6,channelCount=8;
constexpr int requiredHeight(bool diagnostics,bool samples,bool envelope=false,bool waves=false,bool librarian=false){
 return baseHeight+(diagnostics?diagnosticHeight+2*settingsHeight:0)+(samples?sampleHeight:0)+(envelope?envelopeHeight:0)+(waves?waveBrowserHeight:0)+(librarian?libraryHeight:0);
}
constexpr int panelHeight(int height,bool diagnostics,bool samples,bool envelope=false,bool waves=false,bool librarian=false){
 return height-2*margin-headerHeight-transportHeight-voiceHeight-tabsHeight-toolsHeight-6*spacing
  -(diagnostics?diagnosticHeight+2*settingsHeight:0)-(samples?sampleHeight:0)-(envelope?envelopeHeight:0)-(waves?waveBrowserHeight:0)-(librarian?libraryHeight:0);
}
constexpr int cardWidth(int width){return (width-2*margin)/channelCount;}
constexpr int cardControlsWidth(int width,int count){return cardWidth(width)*std::clamp(count,1,channelCount);}
constexpr int cardSliderHeight(){return cardHeight-2*cardInset-cardLabel-cardSelect-cardLegend;}
// Exact widths of the right-hand header controls, including the native
// audition stop replacing Patches. Keep the brand clear at minimum width.
constexpr int headerToolsWidth(bool native){return 126+100+94+56+104+(native?138:96)+140;}
constexpr int brandWidth(int width,bool native){return width-2*margin-headerToolsWidth(native)-4;}
constexpr int connectionWidth(int width){return width>=1240?320:282;}
constexpr int performancePanelHeight(int height,bool diagnostics,bool samples){
 return height-2*margin-headerHeight-transportHeight-voiceHeight-3*spacing-(diagnostics?diagnosticHeight+2*settingsHeight:0)-(samples?sampleHeight:0);
}
// Performance table uses the same integer-division boundaries for
// every heading and row, including the remainder at odd widths.
inline constexpr int performanceLabelWidth=136, performanceInset=10, performanceRangeHeight=118;
inline constexpr int performanceHeaderHeight=34, performanceHeaderInset=2, performanceHeaderRuleHeight=2;
inline constexpr int performanceHeaderRuleTop=performanceHeaderHeight-performanceHeaderInset-performanceHeaderRuleHeight;
// Keep compact controls centred in the usable header band above the rule.
inline constexpr int performanceHeaderControlHeight=23;
inline constexpr int performanceHeaderControlTop=(performanceHeaderInset+performanceHeaderRuleTop-performanceHeaderControlHeight)/2;
// Actual panel body loses a further 4px to the outer reduced(3,2) call.
constexpr int performanceLayerRowHeight(int height,bool diagnostics,bool samples){
 return (performancePanelHeight(height,diagnostics,samples)-4-2*performanceInset-32-110-4-performanceRangeHeight-performanceHeaderHeight-23)/8;
}
constexpr int performanceColumnEdge(int width,int edge){
 return performanceLabelWidth+(std::max(0,width-performanceLabelWidth)*std::clamp(edge,0,4))/4;
}
// At 1000px width, 8x (121px) controls, 109px inner fader travel box.
}
