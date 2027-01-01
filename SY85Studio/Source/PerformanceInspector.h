#pragma once
#include "HierarchyCard.h"
#include "FineSlider.h"
#include "PerformanceRangeView.h"
#include "MusicalValues.h"
#include "StudioCore/PerformanceParameters.h"
#include <functional>

class PerformanceInspector final:public juce::Component {
 using Key=sy85::studio::PerformanceParameter;
 using Bytes=sy85::studio::Bytes;
public:
 struct Context{
  juce::String name,scope,detail;
  Bytes raw;
  int layer=-1;
  bool canModeProbe=false,ranges=false,showKeyMap=true,canPreview=false,enabled=false,writable=false,live=false,draft=false,canDraft=false,canSave=false,canUndo=false,canRedo=false,canSwitch=false,canBackup=false,canReadStored=false,readStoredEnabled=false,readingStored=false;
 };
private:
 Context context;
 juce::Label title,scope,detail;
 HierarchyAction back{"Details"},enable{"Layer on"},makeDraft{"Edit local draft"},modeProbe{"Edit live on SY85"},readStored{"Read from SY85"},backup{"Attach patch backup..."},save{"Save draft"},undo{"Undo"},redo{"Redo"};
 std::array<juce::Label,7> labels;
 std::array<sy85::ui::FineSlider,7> sliders;
 std::array<Key,7> keys{};
 sy85::ui::PerformanceRangeView keyMap;
 bool updating=false,dragging=false,liveDrag=false,started=false;
 static void style(juce::Label& l,float size,bool bold=false){
  l.setFont(juce::Font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain)));
  l.setColour(juce::Label::textColourId,StudioLook::ink());l.setBorderSize(juce::BorderSize<int>(0));
  l.setJustificationType(juce::Justification::centredLeft);
 }
public:
 std::function<void()> onBack,onDraft,onSave,onModeProbe;
 std::function<void(juce::Component&)> onBackup;
 std::function<void()> onReadStored;
 std::function<void(bool)> onHistory;
 std::function<void(const Bytes&,Key,int)> onParameter;
 std::function<bool(const Bytes&,Key)> onLiveBegin;
 std::function<void(Key,int,bool)> onLiveValue;
 std::function<void(const Bytes&,int,int,int)> onKeyRange;
 std::function<bool(const Bytes&,int)> onPreview;
 PerformanceInspector(){
  setWantsKeyboardFocus(true);
  style(title,20,true);style(scope,14,true);style(detail,13);detail.setJustificationType(juce::Justification::topLeft);
  for(auto* l:{&title,&scope,&detail})addAndMakeVisible(*l);
  for(auto* b:{&back,&enable,&makeDraft,&modeProbe,&readStored,&backup,&save,&undo,&redo}){b->setWantsKeyboardFocus(true);addAndMakeVisible(*b);}
  addChildComponent(keyMap);keyMap.setDeferredRange(true);
  keyMap.onRange=[this](int layer,int low,int high){
   if(context.writable&&onKeyRange){auto b=context.raw;onKeyRange(b,layer,low,high);}
  };
  keyMap.onAudition=[this](int note){if(context.canPreview&&onPreview&&onPreview(context.raw,note))keyMap.showPreview(note);};
  enable.setEmphasis(true);makeDraft.setEmphasis(true);backup.setEmphasis(true);
  backup.setTooltip("Attach a user-provided, memory-addressed SY85 backup. No MIDI writes.");
  modeProbe.onClick=[this]{if(context.canModeProbe&&onModeProbe)onModeProbe();};
  readStored.setEmphasis(true);
  readStored.setTooltip("Read the selected internal patch address. No mode switch or memory write.");
  readStored.onClick=[this]{if(context.readStoredEnabled&&onReadStored)onReadStored();};
  backup.onClick=[this]{if(context.canBackup&&onBackup)onBackup(backup);};save.setEmphasis(true);
  back.onClick=[this]{if(onBack)onBack();};makeDraft.onClick=[this]{if(onDraft)onDraft();};save.onClick=[this]{if(onSave)onSave();};
  undo.onClick=[this]{if(onHistory)onHistory(false);};redo.onClick=[this]{if(onHistory)onHistory(true);};
  undo.setTooltip("Undo edit (Ctrl+Z)");redo.setTooltip("Redo edit (Ctrl+Y)");
  enable.onClick=[this]{if(context.canSwitch&&onParameter){auto raw=context.raw;onParameter(raw,{context.layer,int(sy85::pf::Field::enabled)},context.enabled?0:1);}};
  for(size_t j=0;j<sliders.size();++j){
   auto& slider=sliders[j];style(labels[j],13);addAndMakeVisible(labels[j]);addAndMakeVisible(slider);
   slider.setSliderStyle(juce::Slider::LinearHorizontal);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,56,24);
   slider.setScrollWheelEnabled(false);
   slider.onDragStart=[this,j]{
    dragging=true;liveDrag=context.live;started=false;
    if(liveDrag&&context.writable&&onLiveBegin)started=onLiveBegin(context.raw,keys[j]);
   };
   slider.onDragEnd=[this,j]{
    const bool finish=liveDrag&&started;dragging=liveDrag=started=false;
    if(finish&&onLiveValue)onLiveValue(keys[j],int(sliders[j].getValue()),true);
   };
   slider.onValueChange=[this,j]{
    if(updating)return;
    const auto key=keys[j];const int value=int(sliders[j].getValue());
    if(dragging&&liveDrag){if(started&&onLiveValue)onLiveValue(key,value,false);return;}
    if(context.writable&&onParameter){auto raw=context.raw;onParameter(raw,key,value);}
   };
  }
  setContext({});
 }
 bool interacting()const{
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  return keyMap.interacting()||dragging||(focused&&isParentOf(focused)&&dynamic_cast<juce::TextEditor*>(focused));
 }
 void updateKeys(const std::array<bool,128>& keys,const std::array<uint32_t,3>& events){if(keyMap.isShowing())keyMap.updateKeys(keys,events);}
 void notice(juce::String message){detail.setText(message,juce::dontSendNotification);detail.setTooltip(message);}
 void setContext(Context c){
  using namespace sy85::studio;
  juce::ScopedValueSetter<bool> guard(updating,true);context=std::move(c);
  // Preserve a keyboard target when the last edited control or history
  // button becomes disabled during MIDI settling. Text-entry shortcuts
  // still belong to an actively editing TextEditor.
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  if(context.live&&focused&&isParentOf(focused)&&!dynamic_cast<juce::TextEditor*>(focused)&&
     (!context.writable||(focused==&undo&&!context.canUndo)||(focused==&redo&&!context.canRedo)))
   grabKeyboardFocus();
  title.setText(context.name,juce::dontSendNotification);title.setTooltip(context.name);
  scope.setText(context.scope,juce::dontSendNotification);
  scope.setColour(juce::Label::textColourId,context.live?StudioLook::ready():context.draft?StudioLook::accent():StudioLook::muted());notice(context.detail);
  const bool layer=context.layer>=0,valid=sy85::pf::layout(context.raw);
  keyMap.setVisible(context.showKeyMap&&context.ranges&&valid);
  keyMap.setAuditionEnabled(context.canPreview);keyMap.setSnapshot(context.raw,!context.writable);
  enable.setVisible(layer&&valid);enable.setButtonText(context.enabled?"Layer ON - disable":"Layer OFF - enable");enable.setEnabled(context.canSwitch);
  readStored.setVisible(context.canReadStored);readStored.setEnabled(context.readStoredEnabled);
  readStored.setButtonText(context.readingStored?"Reading from SY85...":"Read from SY85");
  backup.setVisible(context.canBackup);backup.setEnabled(context.canBackup&&!context.readingStored);
  modeProbe.setVisible(context.canModeProbe);modeProbe.setEnabled(context.canModeProbe);
  makeDraft.setVisible(!context.draft&&context.canDraft);makeDraft.setEnabled(context.canDraft);save.setVisible(context.draft);save.setEnabled(context.canSave);
  undo.setVisible(context.live||context.draft);redo.setVisible(context.live||context.draft);undo.setEnabled(context.canUndo);redo.setEnabled(context.canRedo);
  for(size_t j=0;j<sliders.size();++j){
   const bool visible=valid&&(!layer||j<(context.ranges?std::size(performanceRangeControls):std::size(performanceLayerControls)));
   labels[j].setVisible(visible);sliders[j].setVisible(visible);if(!visible)continue;
   const Key key{context.layer,layer?int(context.ranges?performanceRangeControls[j]:performanceLayerControls[j]):performanceCommonControls[j]};
   keys[j]=key;auto spec=performanceMixBounds(context.raw,key);if(!spec)continue;
   const int value=performanceMixValue(context.raw,key);
   auto& s=sliders[j];labels[j].setText(spec->name,juce::dontSendNotification);s.setRange(spec->min,std::max(spec->min+1,spec->max),1);
   const bool pan=layer&&key.index==int(sy85::pf::Field::pan);
   const auto kind=pan?sy85::ui::MusicalValue::pan:
    performanceRange(key)&&(key.index==int(sy85::pf::Field::noteLow)||key.index==int(sy85::pf::Field::noteHigh))?sy85::ui::MusicalValue::note:sy85::ui::MusicalValue::number;
   s.textFromValueFunction=[kind](double v){return juce::String(sy85::ui::formatValue(kind,int(v)));};
   s.valueFromTextFunction=[kind,min=spec->min,max=spec->max,&s](const juce::String& text){
    auto n=sy85::ui::parseValue(kind,text.toStdString(),min,max);
    return n?double(*n):s.getValue();
   };
   s.setDoubleClickReturnValue(pan,0);
   s.setValue(value,juce::dontSendNotification);s.updateText();s.setChangeNotificationOnlyOnRelease(!context.live);
   const int probe=value==spec->max?spec->min:spec->max;
   const bool mapped=spec->min<spec->max&&value>=spec->min&&value<=spec->max&&performanceMixEdit(context.raw,key,probe).has_value();
   s.setEnabled(context.writable&&(!layer||context.enabled)&&mapped);
   s.setTooltip(juce::String(spec->name)+(!mapped?" - preserved native encoding is not live-editable":
    pan?" - L31 to R31, C centre. Stereo FX and other layers may mask audible pan.":
    context.live?" - live Performance edit":" - local draft on release"));
  }
  resized();
 }
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().toFloat();g.setColour(juce::Colour(0xff20282f));g.fillRoundedRectangle(r,8);
  g.setColour(juce::Colour(context.layer>=0?0xff9dd19e:0xffe9c18c).withAlpha(.65f));g.drawRoundedRectangle(r.reduced(.6f),8,1);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(12,10);auto top=r.removeFromTop(30);
  back.setVisible(false);title.setBounds(top.reduced(0,2));
  scope.setBounds(r.removeFromTop(22));detail.setBounds(r.removeFromTop(54));r.removeFromTop(4);
  if(readStored.isVisible()){readStored.setBounds(r.removeFromTop(34).reduced(1,2));r.removeFromTop(4);}
  if(backup.isVisible()){backup.setBounds(r.removeFromTop(34).reduced(1,2));r.removeFromTop(4);}
  if(enable.isVisible()){enable.setBounds(r.removeFromTop(32).reduced(2));r.removeFromTop(5);}
  if(modeProbe.isVisible()||makeDraft.isVisible()||save.isVisible()){
   auto bottom=r.removeFromBottom(34);if(modeProbe.isVisible())modeProbe.setBounds((makeDraft.isVisible()||save.isVisible()?bottom.removeFromLeft(bottom.getWidth()/2):bottom).reduced(2));(context.draft?save:makeDraft).setBounds(bottom.reduced(2));
  }
  auto history=r.removeFromBottom(29);undo.setBounds(history.removeFromLeft(history.getWidth()/2).reduced(2));redo.setBounds(history.reduced(2));r.removeFromBottom(5);
  if(keyMap.isVisible()){
   const int h=std::clamp(r.getHeight()-4*26,100,150);
   keyMap.setBounds(r.removeFromBottom(std::min(h,r.getHeight())).reduced(0,2));
  }
  const int count=context.layer>=0?(context.ranges?4:5):7,rowHeight=std::clamp(r.getHeight()/count,26,38);
  for(size_t j=0;j<sliders.size();++j)if(sliders[j].isVisible()){
   auto row=r.removeFromTop(rowHeight);labels[j].setBounds(row.removeFromLeft(std::min(151,row.getWidth()*46/100)).reduced(1,2));
   sliders[j].setBounds(row.reduced(2));
  }
 }
};
