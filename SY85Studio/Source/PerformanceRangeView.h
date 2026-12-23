#pragma once
#include "Performance.h"
#include "MusicalValues.h"
#include "StudioLook.h"
#include <functional>
#include <array>
namespace sy85::ui {
// A chromatically aligned keyboard: each of the 128 MIDI notes has exactly
// the same width as its range-band column (black keys occupy the upper row).
class PerformanceRangeView final : public juce::Component,public juce::SettableTooltipClient {
 pf::Bytes snapshot;
 std::array<bool,128> pressed{};
 std::array<uint32_t,3> lastEvents{};
 int learnedNote=-1,learnedLayer=-1;bool learnedLow=false;uint64_t learnedUntil=0;
 bool busy=true,audioKeySource=false;
 int dragLayer=-1,learnLayer=-1,initialLow=0,initialHigh=0;
 bool dragLow=false,moveBand=false,learnLow=false,fineDrag=false;
 float dragStart=0;
 juce::Rectangle<float> area()const{auto r=getLocalBounds().toFloat().reduced(5,3);r.removeFromLeft(28);r.removeFromRight(8);return r;}
 juce::Rectangle<float> keyboard()const{auto r=area();return r.removeFromBottom(28);}
 juce::Rectangle<float> lanes()const{auto r=area();r.removeFromBottom(45);r.removeFromTop(15);return r;}
 int low(int l)const{return pf::value(snapshot,l,pf::Field::noteLow);}
 int high(int l)const{return pf::value(snapshot,l,pf::Field::noteHigh);}
 bool editable(int l)const{return pf::layerUiEditable(snapshot,l,busy);}
 static bool black(int n){const int p=n%12;return p==1||p==3||p==6||p==8||p==10;}
 int layerAt(juce::Point<float> p)const{auto r=lanes();if(r.getHeight()<=0||!r.contains(p))return -1;return std::clamp(int((p.y-r.getY())/(r.getHeight()/4)),0,3);}
 float x(int n)const{auto r=lanes();return r.getX()+float(noteBoundary(n,r.getWidth()));}
 void apply(int l,int lo,int hi){if(editable(l)&&onRange&&(lo!=low(l)||hi!=high(l)))onRange(l,lo,hi);}
public:
 static juce::Colour laneColour(int l){constexpr uint32_t colours[]={0xff9cce86,0xff6ebbc5,0xffd6ab68,0xffad9bd7};return juce::Colour(colours[l]);}
 std::function<void(bool)> onHistoryGesture;
 std::function<void(int,int,int)> onRange;
 std::function<void(int)> onAudition;
 PerformanceRangeView(){setTitle("Performance keyboard mapping");setTooltip("Hold Shift before dragging for fine adjustment. Drag edges: key limits. Drag body: move range. Double-click edge, then play a MIDI note to learn. Ctrl-double-click: reset. Click keyboard: preview.");}
 void setAudioKeySource(bool value){audioKeySource=value;repaint();}
 void cancelDrag(){if(dragLayer>=0&&onHistoryGesture)onHistoryGesture(false);dragLayer=-1;learnLayer=-1;learnedUntil=0;}
 void setSnapshot(const pf::Bytes& raw,bool isBusy){
  snapshot=raw;busy=isBusy||!pf::layout(snapshot);
  if(busy||(dragLayer>=0&&!editable(dragLayer))||(learnLayer>=0&&!editable(learnLayer)))cancelDrag();
  repaint();
 }
 void finishLearn(int n){
  int l=learnLayer;bool lo=learnLow;learnLayer=-1;
  if(editable(l)){
   apply(l,lo?std::min(n,high(l)):low(l),lo?high(l):std::max(n,low(l)));
   learnedNote=n;learnedLayer=l;learnedLow=lo;learnedUntil=uint64_t(juce::Time::getMillisecondCounterHiRes())+1400;
  }
 }
 void updateKeys(const std::array<bool,128>& a,const std::array<uint32_t,3>& e){
  bool changed=a!=pressed;pressed=a;
  for(size_t i=0;i<e.size();++i)if(e[i]!=lastEvents[i]){
    if(learnLayer>=0&&(e[i]&128u)){
     finishLearn(int(e[i]&127u));changed=true;
    }
  }
  lastEvents=e;if(changed||learnLayer>=0||learnedUntil)repaint();
 }
 void paint(juce::Graphics& g)override{
  StudioLook::paintRecess(g,getLocalBounds().toFloat());auto r=lanes(),k=keyboard();float w=r.getWidth();
  if(w<=0||r.getHeight()<=0)return;
  const auto now=uint64_t(juce::Time::getMillisecondCounterHiRes());
  if(learnedUntil&&now>=learnedUntil)learnedUntil=0;
  const auto flash=(now/220)%2==0;
  bool valid=pf::layout(snapshot);
  g.setFont(StudioLook::numberFont(10.0f));
  for(int l=0;l<4;++l){
   float h=r.getHeight()/4,y=r.getY()+l*h;bool enabled=valid&&pf::value(snapshot,l,pf::Field::enabled);
   g.setColour(enabled?laneColour(l):juce::Colour(0xff989898));g.drawText(juce::String("ABCD").substring(l,l+1),2,int(y),28,int(h),juce::Justification::centred);
   g.setColour(StudioLook::bg());g.fillRoundedRectangle(juce::Rectangle<float>(r.getX(),y+1,w,h-2),2);
   if(!enabled)continue;
   float a=x(low(l)),b=x(high(l)+1);auto col=laneColour(l);
   g.setColour(col);g.fillRoundedRectangle(juce::Rectangle<float>(a,y+1,std::max(1.0f,b-a),h-2),2);
   auto handle=[&](bool left){
    const bool learning=learnLayer==l&&learnLow==left;
    const bool learned=learnedUntil&&learnedLayer==l&&learnedLow==left;
    const float width=std::min(7.f,std::max(2.f,(b-a)*.5f));
    const float hx=left?a:b-width;
    auto rect=juce::Rectangle<float>(hx,y+1,width,h-2);
    g.setColour(learning?(flash?juce::Colours::white:StudioLook::accent()):learned?StudioLook::accent():col.brighter(.52f));
    g.fillRoundedRectangle(rect,1.5f);g.setColour(StudioLook::bg());g.drawRoundedRectangle(rect,1.5f,1.f);
    if(width>=5.f){g.drawVerticalLine(int(rect.getCentreX()),y+3,y+h-3);}
   };
   handle(true);handle(false);
   auto label=juce::String(noteName(low(l)))+" - "+juce::String(noteName(high(l)));
   if(b-a>85){g.setColour(juce::Colours::black.withAlpha(.87f));g.drawText(label,int(a+8),int(y),int(b-a-16),int(h),juce::Justification::centred);}

  }
  const float step=w/128.f;
  for(int n=0;n<128;++n)if(!black(n)){
   float a=x(n)-(n>0&&black(n-1)?step*.5f:0.f),b=x(n+1)+(n<127&&black(n+1)?step*.5f:0.f);
   auto key=juce::Rectangle<float>(a,k.getY(),std::max(.5f,b-a),k.getHeight());
   g.setColour(learnedUntil&&learnedNote==n?StudioLook::accent():pressed[n]?StudioLook::ready():juce::Colour(0xffe6e5d8));g.fillRect(key);g.setColour(juce::Colour(0xff41464a));g.drawVerticalLine(int(a),k.getY(),k.getBottom());
  }
  for(int n=0;n<128;++n)if(black(n)){
   auto key=juce::Rectangle<float>(x(n),k.getY(),std::max(.5f,step),k.getHeight()*.67f);
   g.setColour(learnedUntil&&learnedNote==n?StudioLook::accent():pressed[n]?StudioLook::ready():juce::Colour(0xff24292c));g.fillRect(key);g.setColour(juce::Colour(0xff121719));g.drawRect(key,0.5f);
  }
  for(int n=0;n<128;++n){
   if(pressed[n]){g.setColour(StudioLook::ready().withAlpha(.40f));g.drawVerticalLine(int(x(n)+step*.5f),r.getY(),r.getBottom());}
   if(n%12==0){g.setColour(StudioLook::muted());g.drawText(juce::String(noteName(n)),int(x(n)),int(k.getY()-15),29,14,juce::Justification::centredLeft);}
  }
  g.setColour(StudioLook::muted());
  if(learnLayer>=0){
   g.setColour(StudioLook::accent());g.fillRoundedRectangle(juce::Rectangle<float>(r.getX(),r.getY()-16,std::min(w,350.f),15.f),2.f);
   g.setColour(StudioLook::bg());g.setFont(StudioLook::panelFont(12.f,juce::Font::bold));
   g.drawText("MIDI LEARN - Play a key | Layer "+juce::String("ABCD").substring(learnLayer,learnLayer+1)+(learnLow?" LOW":" HIGH"),int(r.getX()+5),int(r.getY()-16),int(std::min(w-5,345.f)),15,juce::Justification::centredLeft);
  }else if(learnedUntil){
   g.setColour(StudioLook::accent());g.drawText("Learned "+juce::String(noteName(learnedNote))+" | Layer "+juce::String("ABCD").substring(learnedLayer,learnedLayer+1),int(r.getX()),int(r.getY()-15),int(w),14,juce::Justification::centredLeft);
  }else if(dragLayer>=0&&editable(dragLayer))g.drawText("Layer "+juce::String("ABCD").substring(dragLayer,dragLayer+1)+"   "+juce::String(noteName(low(dragLayer)))+" - "+juce::String(noteName(high(dragLayer))),int(r.getX()),int(r.getY()-15),int(w),14,juce::Justification::centredLeft);
  else {
   auto header=audioKeySource?"Key mapping | Drag handles / double-click, then click a key":"Key mapping | Drag handles / double-click to learn";
   g.drawText(header,int(r.getX()),int(r.getY()-15),int(w),14,juce::Justification::centredLeft);
   if(audioKeySource&&w>650)g.drawText("Physical MIDI only by default",int(r.getX()),int(r.getY()-15),int(w),14,juce::Justification::centredRight);
  }
 }
 void visibilityChanged()override{if(!isVisible())cancelDrag();}
 void mouseMove(const juce::MouseEvent& e)override{
  int l=layerAt(e.position);
  if(editable(l)){
   auto a=x(low(l)),b=x(high(l)+1);
   setMouseCursor(std::min(std::abs(e.position.x-a),std::abs(e.position.x-b))<=9?juce::MouseCursor::LeftRightResizeCursor:e.position.x>a&&e.position.x<b?juce::MouseCursor::DraggingHandCursor:juce::MouseCursor::NormalCursor);
   setTooltip("Layer "+juce::String("ABCD").substring(l,l+1)+"  "+juce::String(noteName(low(l)))+" - "+juce::String(noteName(high(l)))+" | Drag handle or band; double-click handle for MIDI Learn.");
  }
  else if(keyboard().contains(e.position)){setMouseCursor(juce::MouseCursor::PointingHandCursor);setTooltip(juce::String(noteName(rangeNote(e.position.x-lanes().getX(),lanes().getWidth())))+(audioKeySource?" | Click to audition or learn. The physical SY85 keyboard is monitored; DAW notes are not routed here by default.":" | Click to audition"));}
  else {setMouseCursor(juce::MouseCursor::NormalCursor);setTooltip("Drag either handle or the entire band; double-click handle to learn; Ctrl-double-click to reset.");}
 }
 void mouseDown(const juce::MouseEvent& e)override{
  dragLayer=-1;if(busy)return;
  if(keyboard().contains(e.position)){
   int n=rangeNote(e.position.x-lanes().getX(),lanes().getWidth());
   if(black(n)&&e.position.y>keyboard().getY()+keyboard().getHeight()*.67f){if(e.position.x<x(n)+lanes().getWidth()/256.f)--n;else ++n;n=std::clamp(n,0,127);}
   if(learnLayer>=0)finishLearn(n);
   else if(onAudition)onAudition(n);
   repaint();return;
  }
  int l=layerAt(e.position);if(!editable(l))return;
  const float a=x(low(l)),b=x(high(l)+1),da=std::abs(e.position.x-a),db=std::abs(e.position.x-b);
  bool edge=std::min(da,db)<=9;
  if(!edge&&(e.position.x<a||e.position.x>b))return;
  if(e.getNumberOfClicks()>1){dragLayer=-1;learnLayer=-1;if(e.mods.isCtrlDown())apply(l,0,127);else if(edge){learnLayer=l;learnLow=da<=db;}repaint();return;}
  learnLayer=-1;dragLayer=l;if(onHistoryGesture)onHistoryGesture(true);dragLow=da<=db;moveBand=!edge;dragStart=e.position.x;fineDrag=e.mods.isShiftDown();initialLow=low(l);initialHigh=high(l);
 }
 void mouseDrag(const juce::MouseEvent& e)override{
  if(!editable(dragLayer))return;
  auto w=lanes().getWidth();if(w<=0)return;
  int delta=int(std::lround(rangeDragMotion(e.position.x-dragStart,w,128,fineDrag)*128.f/w));
  if(moveBand){delta=std::clamp(delta,-initialLow,127-initialHigh);apply(dragLayer,initialLow+delta,initialHigh+delta);}
  else if(dragLow)apply(dragLayer,rangeEndpoint(initialLow+delta,high(dragLayer),true),high(dragLayer));
  else apply(dragLayer,low(dragLayer),rangeEndpoint(initialHigh+delta,low(dragLayer),false));
 }
 void mouseUp(const juce::MouseEvent&)override{if(dragLayer>=0&&onHistoryGesture)onHistoryGesture(false);dragLayer=-1;repaint();}
};
}
