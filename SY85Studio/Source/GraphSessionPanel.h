#pragma once
#include "SoundInspector.h"
#include "PerformanceInspector.h"
#include "StudioCore/GraphEditSession.h"

// A contextual overlay inside the graph, not an application mode. Native
// controls are reused, with callbacks bound exclusively to the session.
class GraphSessionPanel final:public juce::Component{
 using Bytes=sy85::studio::Bytes;
 using Key=sy85::studio::PerformanceParameter;
 SoundInspector sound;
 PerformanceInspector perf;
 juce::Label title;
 HierarchyAction finish{"Return to Song"};
 std::array<HierarchyAction,5> layers;
 HierarchyAction ranges{"Key / vel"};
 bool performance=false,live=false,closing=false,range=false,undo=false,redo=false;
 int layer=-1;
 Bytes raw;
 juce::String name;
 void context(){
  const auto detail=closing?"Verifying the edited buffer, restoring the original, then returning to the Song.":
   "Temporary live edit buffer. Play the SY85 to hear changes. No stored patch is written.";
  if(performance){
   PerformanceInspector::Context c;
   c.name=layer<0?name:"Layer "+juce::String(std::string(1,char('A'+layer)))+" - "+name;
   c.scope=closing?"RETURNING TO SONG":"LIVE TEMPORARY PERFORMANCE";c.detail=detail;c.raw=raw;c.layer=layer;c.ranges=range;
   c.live=true;c.writable=live;c.enabled=layer>=0&&sy85::pf::layout(raw)&&sy85::pf::value(raw,layer,sy85::pf::Field::enabled);
   // Switching layer assignment/enable is outside the first live session.
   c.canUndo=live&&undo;c.canRedo=live&&redo;c.canSwitch=false;
   perf.setContext(std::move(c));perf.setVisible(true);sound.setVisible(false);
  }else{
   SoundInspector::Context c;c.name=name;c.scope=closing?"RETURNING TO SONG":"LIVE TEMPORARY SOUND";c.detail=detail;c.raw=raw;
   c.live=true;c.writable=live;c.canUndo=live&&undo;c.canRedo=live&&redo;
   sound.setContext(std::move(c));sound.setVisible(true);perf.setVisible(false);
  }
  finish.setButtonText(closing?"Returning...":"Return to Song");finish.setEnabled(live&&!closing);
  for(int i=0;i<5;++i){layers[i].setVisible(performance);layers[i].setEnabled(live);layers[i].setEmphasis(i==layer+1);}
  ranges.setVisible(performance&&layer>=0);ranges.setEnabled(live);ranges.setEmphasis(range);
  resized();
 }
public:
 std::function<bool(const Bytes&)> onBegin;
 std::function<void()> onEnd,onClose;
 std::function<void(int,int)> onVoice;
 std::function<void(Key,int)> onPerf;
 std::function<void(bool)> onHistory;
 GraphSessionPanel(){
  setWantsKeyboardFocus(true);
  title.setFont(juce::Font(juce::FontOptions(16.f,juce::Font::bold)));title.setColour(juce::Label::textColourId,StudioLook::ink());
  title.setText("Live edit session",juce::dontSendNotification);
  addAndMakeVisible(title);addAndMakeVisible(finish);finish.setEmphasis(true);
  finish.onClick=[this]{if(live&&!closing&&onClose)onClose();};
  for(int i=0;i<5;++i){layers[i].setButtonText(i==0?juce::String("Common"):juce::String(std::string(1,char('A'+i-1))));addChildComponent(layers[i]);layers[i].onClick=[this,i]{if(live&&!perf.interacting()){layer=i-1;range=false;context();}};}
  addChildComponent(ranges);ranges.onClick=[this]{if(live&&!perf.interacting()){range=!range;context();}};
  addChildComponent(sound);addChildComponent(perf);
  sound.onLiveBegin=[this](const Bytes& b,int){return live&&onBegin&&onBegin(b);};
  sound.onLiveValue=[this](int index,int value,bool end){if(onVoice)onVoice(index,value);if(end&&onEnd)onEnd();};
  sound.onParameter=[this](const Bytes& b,int index,int value){if(live&&b==raw&&onVoice)onVoice(index,value);};
  perf.onLiveBegin=[this](const Bytes& b,Key key){return live&&!sy85::studio::performanceSwitch(key)&&onBegin&&onBegin(b);};
  perf.onLiveValue=[this](Key key,int value,bool end){if(onPerf)onPerf(key,value);if(end&&onEnd)onEnd();};
  perf.onParameter=[this](const Bytes& b,Key key,int value){if(live&&b==raw&&onPerf)onPerf(key,value);};
  sound.onHistory=perf.onHistory=[this](bool red){if(live&&onHistory)onHistory(red);};
 }
 bool interacting()const{return performance?perf.interacting():sound.interacting();}
 void open(bool isPerformance,juce::String n,const Bytes& b,int initialLayer=-1,bool initialRanges=false){
  performance=isPerformance;name=std::move(n);raw=b;layer=performance?std::clamp(initialLayer,-1,3):-1;range=layer>=0&&initialRanges;live=true;closing=false;undo=redo=false;context();
 }
 void update(const Bytes& b,bool writable,bool returning,bool canUndo,bool canRedo){
  if(b==raw&&live==writable&&closing==returning&&undo==canUndo&&redo==canRedo)return;
  if(writable&&interacting())return;
  raw=b;live=writable;closing=returning;undo=canUndo;redo=canRedo;context();
 }
 bool keyPressed(const juce::KeyPress& k)override{
  if(!live||closing)return false;
  if(k.getKeyCode()==juce::KeyPress::escapeKey){if(!interacting()&&onClose)onClose();return true;}
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  if(dynamic_cast<juce::TextEditor*>(focused))return false;
  if(k.getModifiers().isCtrlDown()||k.getModifiers().isCommandDown()){
   auto ch=k.getKeyCode();
   if(ch=='z'||ch=='Z'||ch=='y'||ch=='Y'){if(onHistory)onHistory(ch=='y'||ch=='Y'||k.getModifiers().isShiftDown());return true;}
  }
  return false;
 }
 void paint(juce::Graphics& g)override{
  auto b=getLocalBounds().toFloat();g.setColour(StudioLook::bg());g.fillRoundedRectangle(b,8.f);
  g.setColour(StudioLook::accent());g.drawRoundedRectangle(b.reduced(1.f),8.f,2.f);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(12);auto h=r.removeFromTop(34);finish.setBounds(h.removeFromRight(145).reduced(2));title.setBounds(h.reduced(3));
  if(performance){
   auto t=r.removeFromTop(32);for(int i=0;i<5;++i)layers[i].setBounds(t.removeFromLeft(i==0?86:44).reduced(2));
   if(ranges.isVisible())ranges.setBounds(t.removeFromLeft(std::min(110,t.getWidth())).reduced(2));
  }
  sound.setBounds(r);perf.setBounds(r);
 }
};
