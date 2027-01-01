#pragma once
#include "HierarchyCard.h"
#include "StudioCore/SoundParameters.h"
#include <functional>

// Contextual editor in the graph or its modeless Sound popup. The component has
// no MIDI/Processor access; its owner supplies guarded edit callbacks.
class SoundInspector final : public juce::Component {
public:
 struct Context {
  juce::String name,scope,detail;
  sy85::studio::Bytes raw;
  bool writable=false,draft=false,canDraft=false,canCopy=false,canAudition=false,canUndo=false,canRedo=false,canSave=false;
  bool canModeProbe=false,live=false,canBackup=false,canReadStored=false,readStoredEnabled=false,readingStored=false;
 };
private:
 Context context;
 juce::Label title,scope,detail,groupLabel;
 HierarchyAction back{"Close"}, makeDraft{"Edit local draft"}, independent{"Independent copy"},
  readStored{"Read from SY85"},backup{"Attach patch backup..."}, audition{"Audition on SY85"}, undo{"Undo"}, redo{"Redo"}, save{"Save draft"};
 juce::ComboBox page;
 std::array<juce::Label,8> labels;
 std::array<juce::Slider,8> sliders;
 std::array<int,8> indices{};
 bool updating=false,dragging=false,liveDrag=false,liveDragStarted=false,popup=false;
 static void label(juce::Label& l,float size,bool bold=false){
  l.setFont(juce::Font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain)));
  l.setColour(juce::Label::textColourId,StudioLook::ink());
  l.setBorderSize(juce::BorderSize<int>(0));
  l.setJustificationType(juce::Justification::centredLeft);
 }
 void refreshPage(){
  juce::ScopedValueSetter<bool> guard(updating,true);
  const auto chosen=std::clamp(page.getSelectedId()-1,0,int(std::size(sy85::studio::soundPages))-1);
  const auto& numbers=sy85::studio::soundPages[chosen].numbers;
  for(size_t j=0;j<indices.size();++j){
   const auto i=sy85::studio::soundParameterIndex(numbers[j]);
   indices[j]=i;auto& slider=sliders[j];auto& l=labels[j];
   const bool available=context.raw.size()==239;
   l.setVisible(i>=0&&available);slider.setVisible(i>=0&&available);
   if(i<0||!available)continue;
   const auto& parameter=sy85::parameters[i];
   const int raw=context.raw[size_t(parameter.offset)];
   const bool mapped=available&&raw>=parameter.minimum&&raw<=parameter.maximum;
   l.setText(juce::String(parameter.name),juce::dontSendNotification);
   l.setTooltip(juce::String(parameter.name));
   slider.setRange(parameter.minimum,parameter.maximum,1);
   slider.setValue(std::clamp(raw,parameter.minimum,parameter.maximum),juce::dontSendNotification);
   slider.setEnabled(context.writable&&mapped);
   slider.setChangeNotificationOnlyOnRelease(!context.live);
   slider.setTooltip(!available?"No normal Voice data available":!mapped?
       "Preserved raw value "+juce::String(raw)+" is outside this parameter's supported range":
       context.writable?juce::String(parameter.name)+(context.live?" — live parameter edit":" — change is committed when released"):"Read-only source; start a local draft to edit");
   if(available&&!mapped)l.setText(juce::String(parameter.name)+" ["+juce::String(raw)+"]",juce::dontSendNotification);
  }
  resized();
 }
public:
 std::function<void()> onBack,onDraft,onCopy,onAudition,onSave;
 std::function<void(juce::Component&)> onBackup;
 std::function<void()> onReadStored;
 std::function<void(bool)> onHistory;
 std::function<void(const sy85::studio::Bytes&,int,int)> onParameter;
 std::function<bool(const sy85::studio::Bytes&,int)> onLiveBegin;
 std::function<void(int,int,bool)> onLiveValue;
 SoundInspector(){
  setWantsKeyboardFocus(true);
  back.setTooltip("Close Sound parameters and return to the selected graph object (Esc)");
  label(title,20.f,true);label(scope,14.f,true);label(detail,13.f);label(groupLabel,12.f,true);
  groupLabel.setText("Voice parameter group",juce::dontSendNotification);groupLabel.setColour(juce::Label::textColourId,StudioLook::muted());
  detail.setJustificationType(juce::Justification::topLeft);
  for(auto* l:{&title,&scope,&detail,&groupLabel})addAndMakeVisible(*l);
  for(auto* b:{&back,&makeDraft,&independent,&readStored,&backup,&audition,&undo,&redo,&save}){
   b->setWantsKeyboardFocus(true);addAndMakeVisible(*b);
  }
  makeDraft.setEmphasis(true);backup.setEmphasis(true);audition.setEmphasis(true);
  backup.setTooltip("Attach a user-provided, memory-addressed SY85 backup. No MIDI writes.");
  readStored.setEmphasis(true);
  readStored.setTooltip("Read the selected internal patch address. No mode switch or memory write.");
  readStored.onClick=[this]{if(context.readStoredEnabled&&onReadStored)onReadStored();};
  backup.onClick=[this]{if(context.canBackup&&onBackup)onBackup(backup);};save.setEmphasis(true);
  back.onClick=[this]{if(onBack)onBack();};makeDraft.onClick=[this]{if(onDraft)onDraft();};
  independent.onClick=[this]{if(onCopy)onCopy();};audition.onClick=[this]{if(onAudition)onAudition();};
  save.onClick=[this]{if(onSave)onSave();};
  undo.onClick=[this]{if(onHistory)onHistory(false);};redo.onClick=[this]{if(onHistory)onHistory(true);};
  undo.setTooltip("Undo edit (Ctrl+Z)");redo.setTooltip("Redo edit (Ctrl+Y / Ctrl+Shift+Z)");
  for(size_t i=0;i<std::size(sy85::studio::soundPages);++i)page.addItem(sy85::studio::soundPages[i].name,int(i+1));
  page.setSelectedId(1,juce::dontSendNotification);
  page.setTooltip("Choose a group of Voice synthesis parameters");page.onChange=[this]{refreshPage();};addAndMakeVisible(page);
  for(size_t j=0;j<sliders.size();++j){
   auto& slider=sliders[j];label(labels[j],13.f);
   addAndMakeVisible(labels[j]);addAndMakeVisible(slider);
   slider.setSliderStyle(juce::Slider::LinearHorizontal);
   slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,56,24);
   slider.setScrollWheelEnabled(false);
   slider.setChangeNotificationOnlyOnRelease(true);
   slider.onDragStart=[this,j]{
    dragging=true;liveDrag=context.live;liveDragStarted=false;
    if(liveDrag&&context.writable&&onLiveBegin)liveDragStarted=onLiveBegin(context.raw,indices[j]);
   };
   slider.onDragEnd=[this,j]{
    const bool finish=liveDrag&&liveDragStarted;dragging=liveDrag=liveDragStarted=false;
    if(finish&&onLiveValue)onLiveValue(indices[j],int(sliders[j].getValue()),true);
   };
   slider.onValueChange=[this,j]{
    const int index=indices[j];
    if(updating||index<0)return;
    if(dragging&&liveDrag){
     if(liveDragStarted&&onLiveValue)onLiveValue(index,int(sliders[j].getValue()),false);
     return;
    }
    if(!context.writable||!onParameter)return;
    // Copy the source before invoking the owner: a successful commit can
    // synchronously refresh the inspector and replace its Context.
    auto expected=context.raw;
    const int value=int(sliders[j].getValue());
    onParameter(expected,index,value);
   };
  }
  setContext({});
 }
 void setPopup(bool open){if(popup!=open){popup=open;resized();repaint();}}
 bool hasParameters()const{return context.raw.size()==239;}
 bool keyPressed(const juce::KeyPress& key)override{
  if(popup&&key.getKeyCode()==juce::KeyPress::escapeKey&&!dragging&&onBack){onBack();return true;}
  return false;
 }
 bool interacting()const{
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  return dragging||page.isPopupActive()||(focused&&isParentOf(focused)&&dynamic_cast<juce::TextEditor*>(focused));
 }
 void setContext(Context c){
  context=std::move(c);
  title.setText(context.name,juce::dontSendNotification);title.setTooltip(context.name);
  scope.setText(context.scope,juce::dontSendNotification);
  scope.setColour(juce::Label::textColourId,context.live?StudioLook::ready():context.draft?StudioLook::accent():StudioLook::muted());
  detail.setText(context.detail,juce::dontSendNotification);detail.setTooltip(context.detail);
  makeDraft.setVisible(!context.draft&&context.canDraft);makeDraft.setEnabled(context.canDraft);
  independent.setVisible(context.draft&&context.canCopy);independent.setEnabled(context.canCopy);
  save.setVisible(context.draft);save.setEnabled(context.canSave);
  undo.setVisible(context.draft||context.live);redo.setVisible(context.draft||context.live);
  undo.setEnabled(context.canUndo);redo.setEnabled(context.canRedo);
  readStored.setVisible(context.canReadStored);readStored.setEnabled(context.readStoredEnabled);
  readStored.setButtonText(context.readingStored?"Reading from SY85...":"Read from SY85");
  backup.setVisible(context.canBackup);backup.setEnabled(context.canBackup&&!context.readingStored);
  audition.setButtonText(context.canModeProbe?"Edit live on SY85":context.live?"Preview":"Audition on SY85");
  audition.setVisible(context.canAudition||context.canModeProbe);audition.setEnabled(context.canAudition||context.canModeProbe);
  groupLabel.setVisible(context.raw.size()==239);page.setVisible(context.raw.size()==239);page.setEnabled(context.raw.size()==239);refreshPage();
 }
 void notice(juce::String message){detail.setText(message,juce::dontSendNotification);detail.setTooltip(message);}
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().toFloat();
  g.setColour(juce::Colour(0xff20282f));g.fillRoundedRectangle(r,8.f);
  g.setColour(juce::Colour(0xffc5a9e9).withAlpha(popup?1.f:.65f));g.drawRoundedRectangle(r.reduced(1.f),8.f,popup?2.f:1.f);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(12,10);
  auto top=r.removeFromTop(30);back.setVisible(popup);
  if(popup)back.setBounds(top.removeFromRight(66).reduced(1,2));
  title.setBounds(top.reduced(0,2));
  scope.setBounds(r.removeFromTop(22));detail.setBounds(r.removeFromTop(46));r.removeFromTop(4);
  if(readStored.isVisible()){readStored.setBounds(r.removeFromTop(34).reduced(1,2));r.removeFromTop(4);}
  if(backup.isVisible()){backup.setBounds(r.removeFromTop(34).reduced(1,2));r.removeFromTop(4);}
  if(page.isVisible()){groupLabel.setBounds(r.removeFromTop(18));page.setBounds(r.removeFromTop(30));r.removeFromTop(6);}
  if(audition.isVisible()||makeDraft.isVisible()||save.isVisible()){
   auto bottom=r.removeFromBottom(34);
   if(audition.isVisible())audition.setBounds((makeDraft.isVisible()||save.isVisible()?bottom.removeFromLeft(bottom.getWidth()/2):bottom).reduced(2));
   if(context.draft)save.setBounds(bottom.reduced(2));else makeDraft.setBounds(bottom.reduced(2));
  }
  auto history=r.removeFromBottom(29);
  if(independent.isVisible())independent.setBounds(history.removeFromLeft(history.getWidth()/2).reduced(2));
  undo.setBounds(history.removeFromLeft(history.getWidth()/2).reduced(2));redo.setBounds(history.reduced(2));
  r.removeFromBottom(5);
  const int count=int(std::count_if(indices.begin(),indices.end(),[](int i){return i>=0;}));
  const int rowHeight=count?std::clamp(r.getHeight()/count,16,38):26;
  for(size_t j=0;j<sliders.size();++j){
   if(indices[j]<0)continue;
   auto row=r.removeFromTop(rowHeight);
   labels[j].setBounds(row.removeFromLeft(std::min(151,row.getWidth()*46/100)).reduced(1,2));
   sliders[j].setBounds(row.reduced(2));
  }
 }
};
