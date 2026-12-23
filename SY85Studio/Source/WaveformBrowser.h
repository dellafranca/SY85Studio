#pragma once
#include "WaveformCatalog.h"
#include "StudioLook.h"
#include <functional>
namespace sy85::ui {
class WaveformBrowser final : public juce::Component, private juce::ListBoxModel {
 juce::Label current, hint;
 juce::TextEditor filter;
 juce::ListBox results{"Preset waveform results",nullptr};
 juce::TextButton stageButton{"Stage waveform"};
 std::vector<int> rows=waves::search("");
 bool compatible=false;
 int currentNumber=-1;
 static juce::String str(std::string_view s){return juce::String::fromUTF8(s.data(),int(s.size()));}
 void updateButton(){int row=results.getSelectedRow();stageButton.setEnabled(compatible&&row>=0&&size_t(row)<rows.size()&&rows[size_t(row)]!=currentNumber);}
 int getNumRows() override{return int(rows.size());}
 void paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool selected) override{
  if(row<0||size_t(row)>=rows.size())return;int n=rows[size_t(row)];
  StudioLook::paintListRow(g,width,height,selected,row%2!=0);
  if(!selected&&n==currentNumber){g.setColour(StudioLook::greenPanel());g.fillAll();}
  g.setColour(StudioLook::muted());g.setFont(StudioLook::numberFont(12.0f));g.drawText("P"+juce::String(waves::number(n)),8,0,64,height,juce::Justification::centredLeft);
  g.setFont(StudioLook::panelFont(15.5f,juce::Font::bold));g.setColour(StudioLook::ink());g.drawText(str(waves::names[n]),76,0,width/2-76,height,juce::Justification::centredLeft);
  g.setFont(StudioLook::panelFont(15.0f));g.setColour(StudioLook::muted());g.drawText(str(waves::category(n)),width/2,0,width/2-8,height,juce::Justification::centredLeft);
 }
 void selectedRowsChanged(int) override{updateButton();}
public:
 std::function<void(int)> onStage;
 WaveformBrowser(){
  addAndMakeVisible(current);addAndMakeVisible(hint);addAndMakeVisible(filter);addAndMakeVisible(results);addAndMakeVisible(stageButton);
  current.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));hint.setFont(StudioLook::panelFont(13.0f));hint.setColour(juce::Label::textColourId,StudioLook::muted());
  current.setText("No normal voice loaded",juce::dontSendNotification);
  hint.setText("Choose a factory waveform. Stage changes locally, then Send to Edit Buffer.",juce::dontSendNotification);
  filter.setFont(StudioLook::panelFont(15.0f));filter.setTextToShowWhenEmpty("Search name, number or category",StudioLook::muted());
  filter.onTextChange=[this]{results.deselectAllRows();rows=waves::search(filter.getText().toStdString());results.updateContent();if(!rows.empty())results.scrollToEnsureRowIsOnscreen(0);results.repaint();updateButton();};
  results.setModel(this);results.setRowHeight(25);results.setColour(juce::ListBox::backgroundColourId,StudioLook::bg());results.setColour(juce::ListBox::outlineColourId,StudioLook::edge());results.setOutlineThickness(1);
  stageButton.setEnabled(false);stageButton.onClick=[this]{auto i=results.getSelectedRow();if(compatible&&i>=0&&size_t(i)<rows.size()&&rows[size_t(i)]!=currentNumber&&onStage)onStage(rows[size_t(i)]);};
 }
 ~WaveformBrowser() override{results.setModel(nullptr);}
 void setVoice(std::span<const uint8_t> voice,bool busy,bool hardwareLive){
  auto previous=currentNumber;currentNumber=-1;compatible=false;juce::String caption="No normal voice loaded";
  if(!voice.empty())try{
   auto ref=waves::reference(voice);currentNumber=ref.preset()?ref.number:-1;
   if(ref.preset()&&ref.number>=1&&ref.number<=244)caption="Current: P"+juce::String(waves::number(ref.number))+"  "+str(waves::names[ref.number]);
   else if(ref.preset())caption="Current: preset raw number "+juce::String(ref.number)+" (unlisted)";
   else caption="Current: non-preset bank (raw "+juce::String(ref.bankFlags)+"), wave "+juce::String(ref.number)+" - read only";
   if(ref.reverse())caption+="  |  Reverse";
   compatible=ref.preset()&&ref.number<=244&&!busy;
  }catch(...){caption="Invalid normal voice";}
  if(busy)caption+="  |  Transfer busy";
  else if(!voice.empty()&&!hardwareLive)caption+="  |  Local patch - Send to Edit Buffer to apply";
  current.setText(caption,juce::dontSendNotification);
  if(previous!=currentNumber)results.repaint();
  updateButton();
 }
 void paint(juce::Graphics& g)override{StudioLook::paintRecess(g,getLocalBounds().toFloat());}
 void resized() override{
  auto r=getLocalBounds().reduced(10);current.setBounds(r.removeFromTop(25));auto top=r.removeFromTop(32);stageButton.setBounds(top.removeFromRight(156).reduced(2));filter.setBounds(top.reduced(2));hint.setBounds(r.removeFromBottom(24));results.setBounds(r.reduced(2,3));
 }
};
}
