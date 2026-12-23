#pragma once
#include "StudioLook.h"
#include "BrandGeometry.h"
namespace sy85::ui {
// Label retains the accessible instrument name; only its rendering changes.
class InstrumentBrand final : public juce::Label {
 template<size_t N> static void contour(juce::Path& path,const std::array<brand::Point,N>& points,
                                       float origin,float x,float y,float scale){
  for(size_t i=0;i<N;++i){
   const auto p=brand::transformed(points[i],origin);
   if(i==0)path.startNewSubPath(x+p.x*scale,y+p.y*scale);
   else path.lineTo(x+p.x*scale,y+p.y*scale);
  }
  path.closeSubPath();
 }
public:
 InstrumentBrand(){
  setInterceptsMouseClicks(true,false);
  setTooltip("About SY85 Studio - independent, unofficial editor for the Yamaha SY85");
 }
 void mouseUp(const juce::MouseEvent& e) override {
  if(e.mouseWasClicked() && !e.mods.isPopupMenu())
   juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
    "About SY85 Studio",
    "Independent, unofficial editor and librarian for the Yamaha SY85. "
    "Not affiliated with, endorsed by or sponsored by Yamaha Corporation.\n\n"
    "Original project code: GNU AGPL v3 (AGPL-3.0-only). "
    "Third-party materials retain their respective terms; see Docs/ThirdPartyNotices.md.");
 }
 void paint(juce::Graphics& g) override {
  const auto r=getLocalBounds().toFloat();
  const float scale=brand::scaleFor(r.getWidth(),r.getHeight());
  if(scale<=0)return;
  const float x=r.getX()+2.0f,y=r.getCentreY()-brand::glyphHeight*scale*.5f;
  juce::Path outlined,solid;
  contour(outlined,brand::letterS,brand::origins[0],x,y,scale);
  contour(outlined,brand::letterY,brand::origins[1],x,y,scale);
  solid.setUsingNonZeroWinding(false);
  contour(solid,brand::letter8,brand::origins[2],x,y,scale);
  contour(solid,brand::eightTop,brand::origins[2],x,y,scale);
  contour(solid,brand::eightBottom,brand::origins[2],x,y,scale);
  contour(solid,brand::letter5,brand::origins[3],x,y,scale);
  const auto c=[](uint32_t argb){return juce::Colour(argb);};
  juce::ColourGradient silver(c(theme::silverTop),x,y,c(theme::silverBottom),x,y+brand::glyphHeight*scale,false);
  silver.addColour(.48,c(theme::silverMid));
  g.setGradientFill(silver);
  g.strokePath(outlined,juce::PathStrokeType(std::max(.9f,1.75f*scale),juce::PathStrokeType::curved));
  g.fillPath(solid);
  auto studio=juce::Rectangle<float>(x+brand::markWidth*scale+brand::markGap,y,brand::studioWidth,brand::glyphHeight*scale).toNearestInt();
  g.setColour(c(theme::silverMid));g.setFont(StudioLook::panelFont(16.0f,juce::Font::bold));
  g.drawFittedText("STUDIO",studio,juce::Justification::centredLeft,1,.85f);
 }
};
// Use the existing mode label state, with a physical-looking inset and lamp.
class ModeIndicator final : public juce::Label {
public:
 void paint(juce::Graphics& g) override{
  auto r=getLocalBounds().toFloat().reduced(1);
  if(r.isEmpty())return;
  g.setColour(StudioLook::colour(theme::keyWell));g.fillRoundedRectangle(r,3);
  auto face=r.reduced(2);
  auto light=findColour(juce::Label::textColourId);
  auto base=findColour(juce::Label::backgroundColourId);
  juce::ColourGradient inlay(base.brighter(.09f),face.getX(),face.getY(),base.darker(.25f),face.getX(),face.getBottom(),false);
  g.setGradientFill(inlay);g.fillRoundedRectangle(face,2);
  g.setColour(light.withAlpha(.22f));g.drawRoundedRectangle(face.reduced(.5f),2,.8f);
  auto lamp=juce::Rectangle<float>(4.0f,9.0f).withCentre({face.getX()+7.0f,face.getCentreY()});
  g.setColour(light.withAlpha(.12f));g.fillRoundedRectangle(lamp.expanded(2.0f),2);
  g.setColour(light);g.fillRoundedRectangle(lamp,1.0f);
  g.setFont(getFont());g.drawFittedText(getText(),face.toNearestInt().withTrimmedLeft(13).withTrimmedRight(3),juce::Justification::centred,1,.80f);
 }
};
}
