#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "FineDrag.h"
namespace sy85::ui {
// Use JUCE's own relative drag mechanism. This retains the original callbacks,
// quantisation, automation gestures, editable text and double-click defaults.
class FineSlider : public juce::Slider {
 bool fine=false;
 void restoreNormal(){
  if(!fine)return;
  fine=false;
  setSliderSnapsToMousePosition(true);
  setMouseDragSensitivity(250);
  setVelocityModeParameters(1.0,1,0.0,true);
 }
public:
 bool fineAdjustmentActive() const {return fine;}
 void mouseDown(const juce::MouseEvent& e) override {
  restoreNormal();
  if(e.mods.isShiftDown()&&e.mods.isLeftButtonDown()&&!e.mods.isPopupMenu()){
   fine=true;
   auto track=getLookAndFeel().getSliderLayout(*this).sliderBounds;
   auto pixels=getSliderStyle()==LinearVertical?track.getHeight():track.getWidth();
   setSliderSnapsToMousePosition(false);
   setMouseDragSensitivity(fineDragExtent(pixels,getMaximum()-getMinimum(),getInterval()));
   setVelocityModeParameters(1.0,1,0.0,false);
  }
  juce::Slider::mouseDown(e);
 }
 void mouseUp(const juce::MouseEvent& e) override {
  juce::Slider::mouseUp(e);
  restoreNormal();
 }
};
}
