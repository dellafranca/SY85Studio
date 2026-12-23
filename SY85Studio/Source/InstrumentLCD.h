#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PanelLCD.h"
#include "PanelTheme.h"
namespace sy85::ui {
// Retains Label text and accessibility; paint is an original LCD face.
class InstrumentLCD final : public juce::Label {
public:
 InstrumentLCD(){setOpaque(false);}
 void paint(juce::Graphics& g) override {
  auto outer=getLocalBounds().toFloat().reduced(1);
  if(outer.getWidth()<50||outer.getHeight()<28)return;
  using namespace theme;
  auto colour=[](uint32_t argb){return juce::Colour(argb);};
  g.setColour(colour(lcdBezel));g.fillRoundedRectangle(outer,5);
  g.setColour(colour(edge));g.drawRoundedRectangle(outer,5,1);
  g.setColour(colour(silverMid).withAlpha(.22f));g.drawHorizontalLine(int(outer.getY()+1.0f),outer.getX()+7.0f,outer.getRight()-7.0f);
  g.setColour(colour(silverMid).withAlpha(.15f));g.drawHorizontalLine(int(outer.getBottom()-1.0f),outer.getX()+7.0f,outer.getRight()-7.0f);
  g.setColour(colour(keyWell));g.drawRoundedRectangle(outer.reduced(2),3,2);
  auto screen=outer.reduced(7,6);
  juce::ColourGradient glass(colour(lcdTop),screen.getX(),screen.getY(),colour(lcdBottom),screen.getX(),screen.getBottom(),false);
  glass.addColour(.42,colour(lcdTop).interpolatedWith(colour(lcdBottom),.30f));
  g.setGradientFill(glass);g.fillRoundedRectangle(screen,2);
  g.setColour(colour(lcdEdge));g.drawRoundedRectangle(screen.reduced(.5f),2,1);
  g.setColour(colour(lcdBezel).withAlpha(.20f));g.fillRect(screen.getX()+2.0f,screen.getY()+1.0f,screen.getWidth()-4.0f,1.0f);
  g.setColour(colour(lcdGlint).withAlpha(.35f));g.fillRect(screen.getX()+2.0f,screen.getBottom()-2.0f,screen.getWidth()-4.0f,1.0f);
  auto textArea=screen.reduced(13,5);
  auto lines=juce::StringArray::fromLines(getText());
  size_t longest=1;for(int row=0;row<std::min(2,lines.size());++row)longest=std::max(longest,size_t(lines[row].length()));
  const float step=lcdCellSize(textArea.getWidth(),textArea.getHeight(),longest);
  if(step<=0)return;
  float y0=textArea.getCentreY()-8*step; // always two 7-row lines, separated by two cells
  const auto cells=std::max<size_t>(40,longest);
  const float column=lcdColumnSize(textArea.getWidth(),step,cells);
  // The unlit matrix extends across the complete display, not just the words.
  // Fixed 5x7 cell shapes, no character-generator ROM or image assets.
  for(int row=0;row<2;++row){
   auto line=row<lines.size()?lines[row]:juce::String{};
   auto t=line.getCharPointer();
   for(size_t col=0;col<cells;++col){
    const auto c=t.isEmpty()?32u:static_cast<unsigned int>(t.getAndAdvance());
    const auto glyph=lcdGlyph(c<128?char(c):'?');
    const float gx=textArea.getX()+6*column*float(col);
    if(gx+5*column>textArea.getRight()+.01f)break;
    for(int y=0;y<7;++y)for(int x=0;x<5;++x){
     g.setColour(lcdDot(glyph,x,y)?colour(lcdInk):colour(lcdGhost).withAlpha(.065f));
     g.fillRect(gx+float(x)*column,y0+float(row*9+y)*step,column*.84f,step*.84f);
    }
   }
  }
 }
};
}
