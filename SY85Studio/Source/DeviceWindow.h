#pragma once
#include "DeviceInfo.h"
#include "StudioLook.h"

class DeviceWindow final : public juce::DocumentWindow {
 struct Panel final : juce::Component {
  juce::TextButton refresh{"Refresh"},copy{"Copy Diagnostic Report"},raw{"Raw SysEx"};
  juce::TextEditor view;
  juce::String report,wire;
  Panel(){
   addAndMakeVisible(refresh);addAndMakeVisible(copy);addAndMakeVisible(raw);addAndMakeVisible(view);
   view.setMultiLine(true,true);view.setReadOnly(true);view.setScrollbarsShown(true);
   view.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
   view.setColour(juce::TextEditor::textColourId,StudioLook::ink());
   view.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),14,juce::Font::plain)));
   raw.setClickingTogglesState(true);raw.onClick=[this]{show();};
   copy.onClick=[this]{juce::SystemClipboard::copyTextToClipboard(report+"\nRAW SYSEX\n"+wire);};
   setSize(680,540);
  }
  void show(){view.setText(raw.getToggleState()?wire:report,false);view.setCaretPosition(0);}
  void resized() override{
   auto r=getLocalBounds().reduced(12);auto bar=r.removeFromTop(36);
   refresh.setBounds(bar.removeFromLeft(110).reduced(2));raw.setBounds(bar.removeFromLeft(130).reduced(2));
   copy.setBounds(bar.removeFromRight(215).reduced(2));r.removeFromTop(8);view.setBounds(r);
  }
 };
 Panel panel;
public:
 DeviceWindow(std::function<void()> onRefresh)
 :DocumentWindow("SY85 Studio  |  Device Information",StudioLook::bg(),closeButton,false){
  panel.refresh.onClick=std::move(onRefresh);
  setContentNonOwned(&panel,true);setResizable(true,true);setResizeLimits(510,300,1400,1200);
 }
 ~DeviceWindow() override{clearContentComponent();}
 void closeButtonPressed() override{setVisible(false);}
 void update(juce::String report,juce::String wire,bool busy){
  panel.refresh.setEnabled(!busy);panel.report=report;panel.wire=wire;panel.show();
 }
};
class ConnectionLabel final : public juce::Label {
public:
 std::function<void()> open;
 void mouseUp(const juce::MouseEvent& e) override{if(e.mouseWasClicked()&&open)open();}
 bool keyPressed(const juce::KeyPress& k)override{
  if((k==juce::KeyPress::returnKey||k==juce::KeyPress::spaceKey)&&open){open();return true;}
  return false;
 }
};
