#pragma once
#include "FactoryDirectory.h"
#include "StudioLook.h"
#include "PickerIntent.h"
namespace sy85::ui {
class SlotPicker final:public juce::Component,private juce::ListBoxModel,private juce::Timer{
 juce::TextEditor search;
 juce::Label help;
 juce::TextButton use{"Assign"},cancel{"Cancel"};
 struct Item{int bank,slot;juce::String text;};
 std::vector<Item> all,filtered;
 bool automatic=false,filtering=false,committing=false;
 PickerIntent intent;
 std::optional<PickerChoice> auditioned;
 juce::ListBox list{"Internal patches",this};
 std::function<bool(int,int,bool)> select;
 std::function<void()> restore;
 int getNumRows()override{return int(filtered.size());}
 void paintListBoxItem(int i,juce::Graphics& g,int w,int h,bool sel)override{
  if(i<0||i>=getNumRows())return;
  StudioLook::paintListRow(g,w,h,sel,i%2!=0);
  g.setColour(StudioLook::ink());g.setFont(StudioLook::panelFont(15.f));
  g.drawText(filtered[i].text,8,0,w-16,h,juce::Justification::centredLeft);
 }
 static uint64_t now(){return uint64_t(juce::Time::getMillisecondCounterHiRes());}
 void selectedRowsChanged(int i) override {if(!filtering&&!committing&&automatic)queuePreview(i);}
 void listBoxItemClicked(int i,const juce::MouseEvent&) override{if(!committing&&automatic)queuePreview(i);}
 void queuePreview(int i){
  if(i<0||i>=getNumRows()){intent.cancel();stopTimer();return;}
  const auto& x=filtered[i];
  if(auditioned&&auditioned->bank==x.bank&&auditioned->slot==x.slot){intent.cancel();stopTimer();help.setText("Preview active | Assign or Cancel",juce::dontSendNotification);return;}
  intent.queue(x.bank,x.slot,true,now());startTimer(30);
  help.setText("Preview queued | Assign or Cancel",juce::dontSendNotification);
 }
 void close(){intent.cancel();stopTimer();if(auto* box=findParentComponentOfClass<juce::CallOutBox>())box->dismiss();}
 void perform(PickerChoice x){
  if(!select(x.bank,x.slot,x.preview)){
   committing=false;search.setEnabled(true);list.setEnabled(true);use.setEnabled(true);
   help.setText("Unavailable | Check sync or retry selection",juce::dontSendNotification);return;
  }
  if(!x.preview){close();return;}
  auditioned=x;help.setText("Preview active | Play keys, Assign or Cancel",juce::dontSendNotification);
 }
 void timerCallback()override{
  if(!isShowing()){intent.cancel();stopTimer();return;}
  if(auto x=intent.take(now())){stopTimer();perform(*x);}
 }
 void assign(){
  auto i=list.getSelectedRow();if(i<0||i>=getNumRows()||committing)return;
  auto x=filtered[i];intent.cancel();stopTimer();
  if(!automatic){perform({x.bank,x.slot,false});return;}
  committing=true;search.setEnabled(false);list.setEnabled(false);use.setEnabled(false);
  intent.queue(x.bank,x.slot,false,now());startTimer(30);
  help.setText("Assigning selected voice...",juce::dontSendNotification);
 }
public:
 SlotPicker(bool performance,bool layer,bool canHear,std::function<juce::String(int,int)> name,
            std::function<bool(int,int,bool)> choose,std::function<void()> stop)
  :automatic(layer&&canHear),select(std::move(choose)),restore(std::move(stop)){
  for(int b=0;b<(performance?2:4);++b)for(int s=0;s<(layer?63:64);++s){
   auto label=juce::String(performance?performanceBankLabel(b):voiceBankLabel(b))+"   "+name(b,s);
   all.push_back({b,s,label});
  }
  addAndMakeVisible(search);addAndMakeVisible(list);addAndMakeVisible(help);
  addAndMakeVisible(use);addAndMakeVisible(cancel);
  help.setText(layer?(canHear?"Click a voice to preview | Cancel restores the original.":"Preview requires a live layer."):"[B] backup   [F] factory reference   |   Assign to channel",juce::dontSendNotification);
  search.setTextToShowWhenEmpty("Search across internal banks",StudioLook::muted());
  search.onTextChange=[this]{
   juce::ScopedValueSetter<bool> guard(filtering,true);
   intent.cancel();stopTimer();list.deselectAllRows();filtered.clear();
   for(auto& x:all)if(x.text.containsIgnoreCase(search.getText().trim()))filtered.push_back(x);
   list.updateContent();if(!filtered.empty())list.selectRow(0);
   if(automatic)help.setText(auditioned?"Previous preview active | Click a result to hear it":"Click a result to preview",juce::dontSendNotification);
  };
  search.onTextChange();search.onEscapeKey=[this]{close();};
  use.onClick=[this]{assign();};cancel.onClick=[this]{close();};
  setSize(410,382);
 }
 ~SlotPicker()override{stopTimer();intent.cancel();list.setModel(nullptr);if(restore)restore();}
 void resized()override{
  auto r=getLocalBounds().reduced(6);search.setBounds(r.removeFromTop(32));auto buttons=r.removeFromBottom(36);
  help.setBounds(r.removeFromBottom(28));list.setBounds(r.reduced(0,4));
  cancel.setBounds(buttons.removeFromRight(buttons.getWidth()/2).reduced(2));use.setBounds(buttons.reduced(2));
 }
};
}
