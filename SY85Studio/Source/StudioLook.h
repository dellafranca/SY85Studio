#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <algorithm>
#include <cmath>
#include <SY85PanelAssets.h>
#include "PanelTheme.h"
#include "FineSlider.h"
// Original hardware-inspired instrument panel; all font assets are SIL OFL.
class StudioLook final : public juce::LookAndFeel_V4 {
 static juce::Font embeddedFont(const juce::Typeface::Ptr& face,float h,int style=juce::Font::plain,float scale=1.0f){
  auto f=face?juce::Font(face):juce::Font("Arial",h,style);
  f.setHeight(h);f.setHorizontalScale(scale);return f;
 }
 static const juce::Typeface::Ptr& regularFace(){
  static auto face=juce::Typeface::createSystemTypefaceFor(SY85PanelAssets::panel_regular_ttf,SY85PanelAssets::panel_regular_ttfSize);return face;
 }
 static const juce::Typeface::Ptr& boldFace(){
  static auto face=juce::Typeface::createSystemTypefaceFor(SY85PanelAssets::panel_bold_ttf,SY85PanelAssets::panel_bold_ttfSize);return face;
 }
 static const juce::Typeface::Ptr& italicFace(){
  static auto face=juce::Typeface::createSystemTypefaceFor(SY85PanelAssets::panel_italic_ttf,SY85PanelAssets::panel_italic_ttfSize);return face;
 }
 static const juce::Typeface::Ptr& digitsFace(){
  static auto face=juce::Typeface::createSystemTypefaceFor(SY85PanelAssets::panel_digits_ttf,SY85PanelAssets::panel_digits_ttfSize);return face;
 }
public:
 static juce::Colour colour(uint32_t value){return juce::Colour(value);}
 static juce::Colour bg(){return colour(sy85::ui::theme::bg);}
 static juce::Colour surface(){return colour(sy85::ui::theme::surface);}
 static juce::Colour edge(){return colour(sy85::ui::theme::edge);}
 static juce::Colour accent(){return colour(sy85::ui::theme::accent);}
 static juce::Colour ink(){return colour(sy85::ui::theme::ink);}
 static juce::Colour ready(){return colour(sy85::ui::theme::ready);}
 static juce::Colour muted(){return colour(sy85::ui::theme::muted);}
 static juce::Colour selected(){return colour(sy85::ui::theme::selected);}
 static juce::Colour alternate(){return colour(sy85::ui::theme::alternate);}
 static juce::Colour greenPanel(){return colour(sy85::ui::theme::greenPanel);}
 static juce::Font panelFont(float h,int style=juce::Font::plain){
  return embeddedFont((style&juce::Font::italic)?italicFace():(style&juce::Font::bold)?boldFace():regularFace(),h,style,1.09f);
 }
 static juce::Font logoFont(float h){return embeddedFont(italicFace(),h,juce::Font::bold|juce::Font::italic,1.24f);}
 static juce::Font numberFont(float h){return embeddedFont(digitsFace(),h);}
 // Recessed panel recess used by mixer / library / waveform / FX panels.
 static void paintRecess(juce::Graphics& g,juce::Rectangle<float> r){
  using namespace sy85::ui::theme;
  if(r.isEmpty())return;
  g.setColour(colour(keyWell));g.fillRoundedRectangle(r,5);
  auto face=r.reduced(1.4f);
  juce::ColourGradient metal(colour(sy85::ui::theme::surface).brighter(.045f),face.getX(),face.getY(),colour(sy85::ui::theme::bg).brighter(.055f),face.getX(),face.getBottom(),false);
  g.setGradientFill(metal);g.fillRoundedRectangle(face,4);
  g.setColour(colour(sy85::ui::theme::edge));g.drawRoundedRectangle(face.reduced(.4f),4,.8f);
  g.setColour(colour(sy85::ui::theme::silverMid).withAlpha(.10f));g.drawHorizontalLine(int(face.getBottom()-1.5f),face.getX()+5,face.getRight()-5);
  g.setColour(colour(keyWell).withAlpha(.65f));g.drawHorizontalLine(int(face.getY()+2.0f),face.getX()+5,face.getRight()-5);
 }
 static void paintListRow(juce::Graphics& g,int w,int h,bool active,bool alternateRow){
  using namespace sy85::ui::theme;
  if(active){g.setColour(colour(sy85::ui::theme::selected));g.fillAll();g.setColour(colour(lampOn));g.fillRect(0,0,3,h);
   g.setColour(colour(selectionEdge).withAlpha(.45f));g.drawHorizontalLine(0,3.0f,float(w));}
  else if(alternateRow){g.setColour(colour(sy85::ui::theme::alternate));g.fillAll();}
  g.setColour(colour(sy85::ui::theme::edge).withAlpha(.22f));g.drawHorizontalLine(h-1,0.0f,float(w));
 }
 StudioLook(){
  setColour(juce::TextButton::buttonColourId,surface());
  setColour(juce::TextButton::buttonOnColourId,selected());
  setColour(juce::TextButton::textColourOffId,ink());
  setColour(juce::TextButton::textColourOnId,ink());
  setColour(juce::ComboBox::backgroundColourId,surface());
  setColour(juce::ComboBox::outlineColourId,edge());
  setColour(juce::ComboBox::textColourId,ink());
  setColour(juce::ComboBox::arrowColourId,accent());
  setColour(juce::PopupMenu::backgroundColourId,surface());
  setColour(juce::PopupMenu::textColourId,ink());
  setColour(juce::PopupMenu::highlightedBackgroundColourId,accent());
  setColour(juce::PopupMenu::highlightedTextColourId,bg());
  setColour(juce::Label::textColourId,ink());
  setColour(juce::ToggleButton::textColourId,ink());
  setColour(juce::ToggleButton::tickColourId,accent());
  setColour(juce::ToggleButton::tickDisabledColourId,edge());
  setColour(juce::Slider::thumbColourId,accent());
  setColour(juce::Slider::trackColourId,accent());
  setColour(juce::Slider::backgroundColourId,edge());
  setColour(juce::Slider::textBoxBackgroundColourId,colour(sy85::ui::theme::digitsBg));
  setColour(juce::Slider::textBoxTextColourId,colour(sy85::ui::theme::digitsInk));
  setColour(juce::Slider::textBoxOutlineColourId,edge());
  setColour(juce::TextEditor::backgroundColourId,bg());
  setColour(juce::TextEditor::textColourId,muted());
  setColour(juce::TextEditor::outlineColourId,edge());
  setColour(juce::TextEditor::focusedOutlineColourId,accent());
  setColour(juce::ScrollBar::thumbColourId,edge());
 }
 juce::Font getTextButtonFont(juce::TextButton&,int height) override{
  return panelFont(std::clamp(float(height)*.55f,12.0f,16.0f),juce::Font::bold);
 }
 juce::Font getComboBoxFont(juce::ComboBox& box) override{return panelFont(std::clamp(float(box.getHeight())*.52f,13.5f,16.0f));}
 juce::Font getPopupMenuFont() override{return panelFont(16.0f);}
 void drawComboBox(juce::Graphics& g,int width,int height,bool down,int bx,int by,int bw,int bh,juce::ComboBox& box) override{
  auto r=juce::Rectangle<float>(0.5f,0.5f,float(width)-1.0f,float(height)-1.0f);
  if(r.isEmpty())return;
  const float opacity=box.isEnabled()?1.0f:.45f;
  auto face=bg();
  if(down)face=face.brighter(.08f);
  g.setColour(face);g.fillRoundedRectangle(r,3.0f);
  g.setColour((box.hasKeyboardFocus(true)?accent():edge()).withMultipliedAlpha(opacity));g.drawRoundedRectangle(r,3.0f,.9f);
  const float cx=float(bx)+float(bw)*.5f,cy=float(by)+float(bh)*.5f;
  g.setColour(edge().withAlpha(.4f));g.drawVerticalLine(bx,float(by)+5.0f,float(by+bh)-5.0f);
  juce::Path chevron;chevron.startNewSubPath(cx-4.0f,cy-2.0f);chevron.lineTo(cx,cy+2.0f);chevron.lineTo(cx+4.0f,cy-2.0f);
  g.setColour(accent().withMultipliedAlpha(opacity));g.strokePath(chevron,juce::PathStrokeType(1.7f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
 }

 juce::Label* createSliderTextBox(juce::Slider& s) override{
  auto* l=juce::LookAndFeel_V4::createSliderTextBox(s);l->setFont(numberFont(14.0f));return l;
 }
 static bool hasLamp(juce::Button& b){return bool(b.getProperties().getWithDefault("sy85PanelKey",false))||b.getToggleState();}
 void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool) override{
  auto r=b.getLocalBounds().reduced(5,1);
  const int kind=int(b.getProperties().getWithDefault("sy85KeyKind",0));
  if(hasLamp(b)&&kind!=4)r.removeFromTop(3);
  auto text=kind==3&&b.isEnabled()?colour(sy85::ui::theme::commandInk):
    b.findColour(b.getToggleState()?juce::TextButton::textColourOnId:juce::TextButton::textColourOffId);
  if(kind==4&&!b.getToggleState()&&b.isEnabled())text=muted();
  g.setColour(text.withMultipliedAlpha(b.isEnabled()?1.0f:.48f));
  g.setFont(getTextButtonFont(b,b.getHeight()));
  g.drawFittedText(b.getButtonText().toUpperCase(),r,juce::Justification::centred,1,.70f);
 }
 void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool over,bool down) override{
  using namespace sy85::ui::theme;
  auto r=b.getLocalBounds().toFloat().reduced(1);
  if(r.getWidth()<4||r.getHeight()<4)return;
  const bool active=b.getToggleState();
  const int kind=int(b.getProperties().getWithDefault("sy85KeyKind",0));
  const float opacity=b.isEnabled()?1.0f:.48f;
  // Flat, backlit page selectors distinguish navigation from hardware commands.
  if(kind==4){
   auto face=r.reduced(1.0f,1.0f);
   auto base=colour(active?tabActive:tabSurface);
   if(over&&b.isEnabled())base=base.brighter(.09f);
   if(down)base=base.darker(.12f);
   g.setColour(base.withMultipliedAlpha(opacity));g.fillRoundedRectangle(face,3.0f);
   g.setColour(colour(active?selectionEdge:sy85::ui::theme::edge).withAlpha(active?.70f:.38f));g.drawRoundedRectangle(face,3.0f,.8f);
   if(active){g.setColour(accent().withMultipliedAlpha(opacity));g.fillRoundedRectangle(
    juce::Rectangle<float>(face.getX()+6.0f,face.getBottom()-2.7f,face.getWidth()-12.0f,2.0f),1.0f);}
   if(b.hasKeyboardFocus(false)){g.setColour(ready());g.drawRoundedRectangle(r,3.0f,1.0f);}
   return;
  }
  g.setColour(colour(keyWell).withMultipliedAlpha(opacity));g.fillRoundedRectangle(r,3);
  auto face=r.reduced(1.7f);if(down)face.translate(0,.65f);
  g.setColour(colour(silverMid).withAlpha(opacity*.14f));g.drawHorizontalLine(int(r.getBottom()-1.0f),r.getX()+3.0f,r.getRight()-3.0f);
  const bool command=kind==3&&b.isEnabled();
  auto top=colour(command?commandTop:active?activeTop:kind==1?modeTop:kind==2?actionTop:keyTop);
  auto bottom=colour(command?commandBottom:active?activeBottom:kind==1?modeBottom:kind==2?actionBottom:keyBottom);
  if(over&&b.isEnabled()){top=top.brighter(.10f);bottom=bottom.brighter(.08f);}
  if(down){top=top.darker(.14f);bottom=bottom.darker(.10f);}
  juce::ColourGradient bevel(top.withMultipliedAlpha(opacity),face.getX(),face.getY(),bottom.withMultipliedAlpha(opacity),face.getX(),face.getBottom(),false);
  g.setGradientFill(bevel);g.fillRoundedRectangle(face,2.0f);
  g.setColour(colour(active?selectionEdge:sy85::ui::theme::edge).withMultipliedAlpha(opacity));g.drawRoundedRectangle(face.reduced(.4f),2.0f,.8f);
  g.setColour(colour(silverMid).withAlpha(opacity*(active?.24f:.15f)));g.drawHorizontalLine(int(face.getY()+1.5f),face.getX()+3,face.getRight()-3);
  g.setColour(colour(keyWell).withAlpha(opacity*.34f));g.drawHorizontalLine(int(face.getBottom()-1.0f),face.getX()+3.0f,face.getRight()-3.0f);
  if(hasLamp(b)){
   auto lamp=juce::Rectangle<float>(12,2.6f).withCentre({face.getCentreX(),face.getY()+3.4f});
   if(active){g.setColour(colour(lampOn).withAlpha(.20f*opacity));g.fillRoundedRectangle(lamp.expanded(2.0f,1.3f),2);}
   g.setColour(colour(active?lampOn:lampOff).withMultipliedAlpha(opacity));g.fillRoundedRectangle(lamp,1);
  }
  if(b.hasKeyboardFocus(false)){
   g.setColour(ready().withAlpha(.75f));g.drawRoundedRectangle(r.reduced(.5f),3,1);
  }
 }
 int getSliderThumbRadius(juce::Slider&) override{return 10;}
 void drawLinearSlider(juce::Graphics& g,int x,int y,int width,int height,float pos,float minPos,float maxPos,
                       const juce::Slider::SliderStyle style,juce::Slider& slider) override {
  if(style!=juce::Slider::LinearVertical&&style!=juce::Slider::LinearHorizontal){
   juce::LookAndFeel_V4::drawLinearSlider(g,x,y,width,height,pos,minPos,maxPos,style,slider);return;
  }
  if(width<16||height<16)return;
  const float alpha=slider.isEnabled()?1.0f:.33f;
  const auto r=juce::Rectangle<float>(float(x),float(y),float(width),float(height));
  const bool vertical=style==juce::Slider::LinearVertical;
  const float cx=r.getCentreX(),cy=r.getCentreY();
  if(vertical){
   if(height<=20)return;
   // Recessed track; centre line and level fill are actual slider position,
   // not a signal meter. Preserve the host slider's hit testing.
   const float top=r.getY()+10.0f,bottom=r.getBottom()-10.0f;
   const float py=std::clamp(pos,top,bottom);
   auto slot=juce::Rectangle<float>(10.0f,r.getHeight()).withCentre({cx,cy});
   g.setColour(colour(sy85::ui::theme::faderWell).withMultipliedAlpha(alpha));g.fillRoundedRectangle(slot,4.0f);
   g.setColour(edge().withAlpha(alpha*.75f));g.drawRoundedRectangle(slot,4.0f,.8f);
   g.setColour(ready().withAlpha(alpha*.43f));g.fillRoundedRectangle(juce::Rectangle<float>(cx-1.5f,py,3.0f,std::max(0.0f,bottom-py)),1.5f);
   for(int i=0;i<=8;++i){
    float yy=top+(bottom-top)*float(i)/8.0f;
    float tick=i%4==0?10.0f:5.0f;
    g.setColour(muted().withAlpha(alpha*(i%4==0?.75f:.32f)));
    g.drawHorizontalLine(int(yy),cx-17-tick,cx-17);g.drawHorizontalLine(int(yy),cx+17,cx+17+tick);
   }
   auto cap=juce::Rectangle<float>(std::min(46.0f,r.getWidth()-12.0f),20.0f).withCentre({cx,py});
   g.setColour(juce::Colours::black.withAlpha(alpha*.65f));g.fillRoundedRectangle(cap.translated(0,2.3f),3.0f);
   juce::ColourGradient metal(colour(sy85::ui::theme::capTop).withMultipliedAlpha(alpha),cx,cap.getY(),
                             colour(sy85::ui::theme::capBottom).withMultipliedAlpha(alpha),cx,cap.getBottom(),false);
   metal.addColour(.20,colour(sy85::ui::theme::capTop).darker(.25f).withMultipliedAlpha(alpha));
   metal.addColour(.48,colour(sy85::ui::theme::capTop).darker(.44f).withMultipliedAlpha(alpha));
   metal.addColour(.65,colour(sy85::ui::theme::capBottom).brighter(.45f).withMultipliedAlpha(alpha));
   g.setGradientFill(metal);g.fillRoundedRectangle(cap,3.0f);
   g.setColour(colour(sy85::ui::theme::capRim).withMultipliedAlpha(alpha));g.drawRoundedRectangle(cap.reduced(.5f),3.0f,.8f);
   g.setColour(colour(sy85::ui::theme::silverTop).withAlpha(alpha*.75f));g.drawHorizontalLine(int(cap.getY()+2.0f),cap.getX()+4.0f,cap.getRight()-4.0f);
   g.setColour(colour(sy85::ui::theme::keyWell).withAlpha(alpha*.82f));
   g.fillRoundedRectangle(juce::Rectangle<float>(cap.getX()+4.0f,cap.getCentreY()-2.2f,cap.getWidth()-8.0f,4.4f),1.4f);
   g.setColour(ink().withMultipliedAlpha(alpha));g.fillRect(cap.getX()+6.0f,cap.getCentreY()-.7f,cap.getWidth()-12.0f,1.4f);
   if(slider.isMouseOverOrDragging()&&slider.isEnabled()){
    g.setColour(accent().withAlpha(.80f));g.drawRoundedRectangle(cap.expanded(1.0f),3.0f,1.0f);
   }
  }else{
   auto slot=juce::Rectangle<float>(r.getWidth(),6).withCentre({cx,cy});
   g.setColour(colour(sy85::ui::theme::faderWell).withMultipliedAlpha(alpha));g.fillRoundedRectangle(slot,3);
   g.setColour(edge().withAlpha(alpha*.7f));g.drawRoundedRectangle(slot,3,1);
   const float px=std::clamp(pos,r.getX()+7.0f,r.getRight()-7.0f);
   const bool bipolar=slider.getMinimum()<0.0&&slider.getMaximum()>0.0;
   const float zero=bipolar?r.getX()+7.0f+(r.getWidth()-14.0f)*float(slider.valueToProportionOfLength(0.0)):r.getX()+7.0f;
   if(bipolar){g.setColour(muted().withAlpha(alpha*.92f));g.drawVerticalLine(int(zero),cy-8.0f,cy+8.0f);g.drawHorizontalLine(int(cy-8.0f),zero-2.0f,zero+3.0f);g.drawHorizontalLine(int(cy+8.0f),zero-2.0f,zero+3.0f);}
   g.setColour(accent().withAlpha(alpha*.8f));g.fillRoundedRectangle(juce::Rectangle<float>(std::min(zero,px),cy-2,std::abs(px-zero),4),2);
   auto cap=juce::Rectangle<float>(14,std::min(19.0f,r.getHeight())).withCentre({px,cy});
   juce::ColourGradient metal(colour(sy85::ui::theme::capTop).withMultipliedAlpha(alpha),px,cap.getY(),
                             colour(sy85::ui::theme::capBottom).withMultipliedAlpha(alpha),px,cap.getBottom(),false);
   g.setGradientFill(metal);g.fillRoundedRectangle(cap,2);
   g.setColour(ink().withMultipliedAlpha(alpha));g.drawVerticalLine(int(px),cap.getY()+3,cap.getBottom()-3);
  }
 }
 void drawRotarySlider(juce::Graphics& g,int x,int y,int width,int height,float pos,float start,float end,juce::Slider& s) override{
  if(width<12||height<12)return;
  auto bounds=juce::Rectangle<float>(float(x),float(y),float(width),float(height));
  auto centre=bounds.getCentre();
  float radius=std::min({bounds.getWidth(),bounds.getHeight(),100.0f})*0.41f;
  if(radius<5)return;
  float opacity=s.isEnabled()?1.0f:0.35f;
  auto arc=[&](float a,float b,juce::Colour c){
   if(b<=a)return;juce::Path p;p.addCentredArc(centre.x,centre.y,radius+5,radius+5,0,a,b,true);
   g.setColour(c.withMultipliedAlpha(opacity));g.strokePath(p,juce::PathStrokeType(3.0f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
  };
  arc(start,end,edge());float angle=start+pos*(end-start);arc(start,angle,accent());
  auto knob=juce::Rectangle<float>(radius*2,radius*2).withCentre(centre);
  juce::ColourGradient gradient(colour(sy85::ui::theme::capTop).withMultipliedAlpha(opacity),centre.x,knob.getY(),juce::Colour(0xff282d30).withMultipliedAlpha(opacity),centre.x,knob.getBottom(),false);
  g.setGradientFill(gradient);g.fillEllipse(knob);g.setColour(edge().withMultipliedAlpha(opacity));g.drawEllipse(knob,1.5f);
  auto pointerStart=centre.getPointOnCircumference(radius*0.48f,angle);
  auto pointerEnd=centre.getPointOnCircumference(radius*0.85f,angle);
  g.setColour(accent().withMultipliedAlpha(opacity));g.drawLine(juce::Line<float>(pointerStart,pointerEnd),3.0f);
 }
};
