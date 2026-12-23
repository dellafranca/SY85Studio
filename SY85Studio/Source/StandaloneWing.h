#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include "WindowsWingPaint.h"
#include "StudioLook.h"
#if JUCE_WINDOWS
namespace sy85::ui {
// A separate, owned, opaque peer; unlike a child panel it has no reason to
// invalidate the main instrument peer when its visibility changes.
class StandaloneWing final : public juce::Component {
 juce::Label name;
 juce::TextButton close{"X"};
 StandalonePaintBoundary paintBoundary;
 NativeWingCorners corners;
 float borderRadius=0;
 bool cornerWarning=false;
 bool prepared=false;
 double lastScale=0;
 int lastWidth=0,lastHeight=0;
public:
 juce::Component stage;
 static constexpr int header=27;
 StandaloneWing(){
  setOpaque(true);setVisible(false);addAndMakeVisible(stage);
  stage.addAndMakeVisible(name);stage.addAndMakeVisible(close);
  name.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));
  name.setColour(juce::Label::textColourId,StudioLook::ink());
  close.setTooltip("Hide this panel");
 }
 ~StandaloneWing() override{disconnect();setLookAndFeel(nullptr);}
 void configure(const juce::String& title,juce::LookAndFeel& look,std::function<void()> hide){
  setName(title);name.setText(title,juce::dontSendNotification);setLookAndFeel(&look);close.onClick=std::move(hide);
 }
 bool connect(HWND owner){
  if(!ownsMessageThreadWindow(owner))return false;
  if(!isOnDesktop()){setVisible(false);addToDesktop(0);prepared=false;}
  auto* peer=getPeer();
  if(!peer)return false;
  auto hwnd=static_cast<HWND>(peer->getNativeHandle());
  if(!linkOwnedWindow(hwnd,owner))return false;
  if(!prepared){
   const auto engines=peer->getAvailableRenderingEngines();
   for(int i=0;i<engines.size();++i)if(engines[i].containsIgnoreCase("software")||engines[i].containsIgnoreCase("GDI")){
    if(peer->getCurrentRenderingEngine()!=i)peer->setCurrentRenderingEngine(i);
    break;
   }
   // Some renderer changes recreate the underlying native peer. Re-acquire it.
   if(auto* selected=getPeer()){
    const auto selectedHwnd=static_cast<HWND>(selected->getNativeHandle());
    if(!linkOwnedWindow(selectedHwnd,owner))return false;
    paintBoundary.attach(selectedHwnd);
    corners.reset();borderRadius=0;cornerWarning=false;
   }else return false;
   prepared=true;
  }
  return true;
 }
 void disconnect(){
  setVisible(false);paintBoundary.detach();
  if(isOnDesktop())removeFromDesktop();
  prepared=false;corners.reset();borderRadius=0;cornerWarning=false;
 }
 // Seed the hidden peer before creating it, but let the single native
 // placement batch own desktop geometry thereafter.
 void seedGeometry(juce::Rectangle<int> rect){if(!isOnDesktop())setBounds(rect);}
 HWND nativeHandle()const{auto* peer=getPeer();return peer?static_cast<HWND>(peer->getNativeHandle()):nullptr;}
 bool geometry(double scale){
  const int w=std::max(1,int(getWidth()/scale));
  const int h=std::max(1,int(getHeight()/scale));
  const bool reflow=w!=lastWidth||h!=lastHeight||scale!=lastScale;
  if(reflow){
   lastWidth=w;lastHeight=h;lastScale=scale;
   stage.setTransform(juce::AffineTransform::scale(float(scale)));
   stage.setBounds(0,0,w,h);
   auto top=stage.getLocalBounds().removeFromTop(header).reduced(5,2);
   close.setBounds(top.removeFromRight(27));name.setBounds(top.reduced(2,0));
  }
  return reflow;
 }
 // Apply the mask after the single native placement batch and before
 // revealing a new pane. The cache avoids any shape call on pure movement.
 bool updateCorners(HWND owner,int physicalRadius){
  const auto change=corners.update(nativeHandle(),owner,physicalRadius);
  const auto outline=corners.outline();
  const float radius=corners.rounded()&&outline.width>0
    ?float(outline.radius)*float(getWidth())/float(outline.width):0.f;
  if(radius!=borderRadius){borderRadius=radius;repaint();}
  if(change==NativeWingCorners::Change::failed&&!cornerWarning){cornerWarning=true;return false;}
  return true;
 }
 juce::Rectangle<int> body()const{return stage.getLocalBounds().withTrimmedTop(header);}
 void reveal(bool visible){
  if(isVisible()==visible)return;
  setVisible(visible);
  if(visible)if(auto* peer=getPeer())peer->performAnyPendingRepaintsNow();
 }
 void userTriedToCloseWindow()override{if(close.onClick)close.onClick();}
 void paint(juce::Graphics& g)override{
  g.fillAll(StudioLook::colour(theme::chassisBottom));
  g.setColour(StudioLook::surface());g.fillRect(getLocalBounds().removeFromTop(int(header*lastScale)));
  g.setColour(StudioLook::edge());
  if(borderRadius>0){
   const auto r=getLocalBounds().toFloat().reduced(.7f);
   const float radius=std::max(0.f,borderRadius-.7f);
   juce::Path rim;
   rim.addRoundedRectangle(r.getX(),r.getY(),r.getWidth(),r.getHeight(),radius,radius,
                           true,true,true,true);
   g.strokePath(rim,juce::PathStrokeType(1.f));
  }else g.drawRect(getLocalBounds(),1);
  // Match the centre's title-bar separator while keeping the background
  // opaque, including the entire area inside the native corner mask.
  const int y=int(header*lastScale)-1;
  if(y>0&&y<getHeight())g.drawHorizontalLine(y,1.f,float(getWidth()-1));
 }
};
}
#endif
