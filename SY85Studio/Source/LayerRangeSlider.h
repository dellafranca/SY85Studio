#pragma once
#include "StudioLook.h"
#include "MusicalValues.h"
#include "RangeTrack.h"
#include <functional>
namespace sy85::ui {
class LayerRangeSlider final : public juce::Component, public juce::SettableTooltipClient {
 juce::Label lower,upper;
 MusicalValue kind=MusicalValue::number;
 RangeTrack track{0,0,127,0,1};
 bool active=false,left=true,dragging=false,valid=false,fineDrag=false;
 int initial=0;
 void endDrag(){if(dragging){dragging=false;if(onHistoryGesture)onHistoryGesture(false);}}
 void display(){
  lower.setText(valid?juce::String(formatValue(kind,track.low)):juce::String("-"),juce::dontSendNotification);
  upper.setText(valid?juce::String(formatValue(kind,track.high)):juce::String("-"),juce::dontSendNotification);
  repaint();
 }
 void change(bool lo,int n){
  if(!isEnabled()||!valid||!onEndpoint)return;
  n=track.limit(lo,n);
  if(n!=(lo?track.low:track.high))onEndpoint(lo,n);
 }
 void entry(bool lo){
  auto n=parseValue(kind,(lo?lower:upper).getText().toStdString(),track.minimum,127);
  if(n&&track.limit(lo,*n)==*n)change(lo,*n);
  display();
 }
public:
 std::function<void(bool,int)> onEndpoint;
 std::function<void(bool)> onHistoryGesture;
 void setup(MusicalValue type,const juce::String& title){
  kind=type;track.minimum=type==MusicalValue::note?0:1;
  setTitle(title);setWantsKeyboardFocus(true);
  setTooltip("Drag either marker. Hold Shift before dragging for fine adjustment. Double-click a marker to reset it. Left/right arrows adjust the selected marker. Up selects high, down selects low.");
  for(auto* box:{&lower,&upper}){
   addAndMakeVisible(*box);box->setEditable(true,true,true);
   box->setJustificationType(juce::Justification::centred);
   box->setFont(StudioLook::panelFont(15.f,juce::Font::bold));
   box->setColour(juce::Label::textColourId,StudioLook::ink());
   box->setColour(juce::Label::outlineColourId,StudioLook::edge());
   box->setBorderSize(juce::BorderSize<int>(1));
   box->setTitle(title+(box==&lower?" low":" high"));
   box->setTooltip(type==MusicalValue::note?"Type a note or MIDI number (C3 = 60)":"Type a velocity from 1 to 127");
  }
  lower.onTextChange=[this]{entry(true);};
  upper.onTextChange=[this]{entry(false);};
 }
 void cancelDrag(){
  endDrag();
  lower.hideEditor(true);upper.hideEditor(true);
 }
 void sync(int lo,int hi,bool ok,bool busy,bool enabled){
  active=enabled;
  if(!ok||busy||!enabled)cancelDrag();
  valid=ok;track.low=ok?lo:track.minimum;track.high=ok?hi:127;
  setEnabled(ok&&!busy&&enabled);display();
 }
 void resized()override{
  auto r=getLocalBounds().withSizeKeepingCentre(getWidth(),std::min(24,getHeight()));
  lower.setBounds(r.removeFromLeft(42));upper.setBounds(r.removeFromRight(42));
  track.start=float(r.getX()+14);track.length=float(std::max(1,r.getWidth()-28));
 }
 void paint(juce::Graphics& g)override{
  if(!valid)return;
  const float y=float(getHeight())*.5f,a=isEnabled()?1.f:.38f;
  const float x1=track.x(track.low),x2=track.x(track.high);
  g.setColour(StudioLook::colour(theme::faderWell).withMultipliedAlpha(a));
  g.fillRoundedRectangle(track.start-9,y-4,track.length+18,8.f,4.f);
  g.setColour((active?StudioLook::accent():juce::Colour(0xff949494)).withMultipliedAlpha(a));
  g.fillRoundedRectangle(x1-2,y-2,x2-x1+4,4.f,2.f);
  for(bool lo:{true,false}){
   const float x=track.grip(lo);
   const bool selected=lo==left&&(dragging||hasKeyboardFocus(false));
   g.setColour((selected?StudioLook::accent():StudioLook::ink()).withMultipliedAlpha(a));
   g.fillRoundedRectangle(x-4,y-8,8.f,16.f,2.f);
   g.setColour(StudioLook::colour(theme::faderWell).withAlpha(.65f*a));
   g.drawVerticalLine(int(x),y-5,y+5);
  }
 }
 void mouseDown(const juce::MouseEvent& e)override{
  if(!valid||!isEnabled())return;
  left=track.pickLow(e.position.x);initial=left?track.low:track.high;
  dragging=true;fineDrag=e.mods.isShiftDown();grabKeyboardFocus();if(onHistoryGesture)onHistoryGesture(true);repaint();
 }
 void mouseDrag(const juce::MouseEvent& e)override{
  if(dragging)change(left,track.drag(left,initial,rangeDragMotion(float(e.getDistanceFromDragStartX()),track.length,127-track.minimum,fineDrag)));
 }
 void mouseUp(const juce::MouseEvent&)override{endDrag();repaint();}
 void mouseDoubleClick(const juce::MouseEvent&)override{endDrag();change(left,left?track.minimum:127);}
 void focusGained(juce::Component::FocusChangeType)override{repaint();}
 void focusLost(juce::Component::FocusChangeType)override{endDrag();repaint();}
 bool keyPressed(const juce::KeyPress& key)override{
  if(!valid||!isEnabled())return false;
  const int k=key.getKeyCode();
  if(k==juce::KeyPress::upKey||k==juce::KeyPress::downKey){left=k==juce::KeyPress::downKey;repaint();return true;}
  if(k!=juce::KeyPress::leftKey&&k!=juce::KeyPress::rightKey)return false;
  change(left,(left?track.low:track.high)+(k==juce::KeyPress::leftKey?-1:1));return true;
 }
};
}
