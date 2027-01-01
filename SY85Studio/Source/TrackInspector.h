#pragma once
#include "HierarchyCard.h"
#include "FineSlider.h"
#include "MusicalValues.h"
#include "StudioCore/TrackParameters.h"
#include <functional>

// Arrangement summary or the selected native Multi part. No MIDI authority
// lives here; the editor owns the exact-snapshot lease and transport.
class TrackInspector final:public juce::Component {
 using Key=sy85::studio::TrackParameter;
 using Bytes=sy85::studio::Bytes;
 using Field=sy85::multi::Field;
public:
 struct Context{
  juce::String name,scope,detail,summary;
  Bytes raw;
  int track=-1;
  bool writable=false,live=false,draft=false,canDraft=false,canSave=false,canUndo=false,canRedo=false,canSwitch=false,canPreview=false;
 };
private:
 Context context;
 juce::Label title,scope,detail,summary;
 HierarchyAction back{"Details"},preview{"Preview"},enabled{"Track on"},panMode{"Patch pan"},fxSource{"Patch FX"},dry1{"Dry 1"},dry2{"Dry 2"},
  makeDraft{"Edit local draft"},save{"Save draft"},undo{"Undo"},redo{"Redo"};
 std::array<juce::Label,5> labels;
 std::array<sy85::ui::FineSlider,5> sliders;
 bool updating=false,dragging=false,liveDrag=false,started=false;
 static void style(juce::Label& l,float size,bool bold=false){
  l.setFont(juce::Font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain)));
  l.setColour(juce::Label::textColourId,StudioLook::ink());l.setBorderSize(juce::BorderSize<int>(0));
  l.setJustificationType(juce::Justification::centredLeft);
 }
 void click(Field field,int value){
  if(context.writable&&context.track>=0&&onParameter){auto raw=context.raw;onParameter(raw,{context.track,field},value);}
 }
 int value(Field f)const{return sy85::multi::value(context.raw,context.track,f);}
public:
 std::function<void()> onBack,onDraft,onSave;
 std::function<void(bool)> onHistory;
 std::function<void(const Bytes&,int)> onPreview;
 std::function<void(const Bytes&,Key,int)> onParameter;
 std::function<bool(const Bytes&,Key)> onLiveBegin;
 std::function<void(Key,int,bool)> onLiveValue;
 TrackInspector(){
  setWantsKeyboardFocus(true);
  style(title,20,true);style(scope,14,true);style(detail,13);style(summary,13);
  detail.setJustificationType(juce::Justification::topLeft);summary.setJustificationType(juce::Justification::topLeft);
  for(auto* l:{&title,&scope,&detail,&summary})addAndMakeVisible(*l);
  for(auto* b:{&back,&preview,&enabled,&panMode,&fxSource,&dry1,&dry2,&makeDraft,&save,&undo,&redo}){b->setWantsKeyboardFocus(true);addAndMakeVisible(*b);}
  makeDraft.setEmphasis(true);save.setEmphasis(true);enabled.setEmphasis(true);
  back.onClick=[this]{if(onBack)onBack();};makeDraft.onClick=[this]{if(onDraft)onDraft();};save.onClick=[this]{if(onSave)onSave();};
  undo.onClick=[this]{if(onHistory)onHistory(false);};redo.onClick=[this]{if(onHistory)onHistory(true);};
  preview.setTooltip("Play a short note on this track's MIDI channel. No patch changes.");
  preview.onClick=[this]{if(context.canPreview&&onPreview)onPreview(context.raw,context.track);};
  enabled.onClick=[this]{click(Field::enabled,!value(Field::enabled));};
  panMode.onClick=[this]{click(Field::pan,value(Field::pan)==32?std::max(-31,(sy85::multi::wire(context.raw,context.track,5)&63)-32):32);};
  fxSource.onClick=[this]{click(Field::sendSource,!value(Field::sendSource));};
  dry1.onClick=[this]{click(Field::dry1,!value(Field::dry1));};dry2.onClick=[this]{click(Field::dry2,!value(Field::dry2));};
  panMode.setTooltip("Inherit pan from the assigned patch, or use explicit track pan.");
  fxSource.setTooltip("Patch FX inherits effects send and routing; Multi FX allows per-track dry switches and send.");
  for(auto* b:{&dry1,&dry2})b->setTooltip("Multi FX dry output. Dry routing and FX send affect audible stereo pan.");
  for(size_t i=0;i<sliders.size();++i){
   auto& s=sliders[i];style(labels[i],13);addAndMakeVisible(labels[i]);addAndMakeVisible(s);
   s.setSliderStyle(juce::Slider::LinearHorizontal);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,52,24);
   s.setScrollWheelEnabled(false);
   s.onDragStart=[this,i]{dragging=true;liveDrag=context.live;started=false;
    if(liveDrag&&context.writable&&onLiveBegin)started=onLiveBegin(context.raw,{context.track,sy85::studio::trackFaders[i]});
   };
   s.onDragEnd=[this,i]{const bool finish=liveDrag&&started;dragging=liveDrag=started=false;
    if(finish&&onLiveValue)onLiveValue({context.track,sy85::studio::trackFaders[i]},int(sliders[i].getValue()),true);
   };
   s.onValueChange=[this,i]{
    if(updating)return;
    const Key key{context.track,sy85::studio::trackFaders[i]};auto val=int(sliders[i].getValue());
    if(dragging&&liveDrag){if(started&&onLiveValue)onLiveValue(key,val,false);return;}
    if(context.writable&&onParameter){auto raw=context.raw;onParameter(raw,key,val);}
   };
  }
  setContext({});
 }
 bool interacting()const{
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  return dragging||(focused&&isParentOf(focused)&&dynamic_cast<juce::TextEditor*>(focused));
 }
 void notice(juce::String message){detail.setText(message,juce::dontSendNotification);detail.setTooltip(message);}
 void setContext(Context c){
  using namespace sy85::studio;
  juce::ScopedValueSetter<bool> guard(updating,true);context=std::move(c);
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  if(context.live&&focused&&isParentOf(focused)&&!dynamic_cast<juce::TextEditor*>(focused)&&
     (!context.writable||(focused==&undo&&!context.canUndo)||(focused==&redo&&!context.canRedo)))grabKeyboardFocus();
  title.setText(context.name,juce::dontSendNotification);title.setTooltip(context.name);
  scope.setText(context.scope,juce::dontSendNotification);
  scope.setColour(juce::Label::textColourId,context.live?StudioLook::ready():context.draft?StudioLook::accent():StudioLook::muted());
  notice(context.detail);summary.setText(context.summary,juce::dontSendNotification);
  const bool track=context.track>=0&&context.track<mu::parts&&mu::valid(context.raw);
  summary.setVisible(!track);preview.setVisible(track);preview.setEnabled(context.canPreview);
  for(auto* b:{&enabled,&panMode,&fxSource,&dry1,&dry2})b->setVisible(track);
  undo.setVisible(context.live||context.draft);redo.setVisible(context.live||context.draft);undo.setEnabled(context.canUndo);redo.setEnabled(context.canRedo);
  makeDraft.setVisible(!context.draft);makeDraft.setEnabled(context.canDraft);save.setVisible(context.draft);save.setEnabled(context.canSave);
  if(track){
   const bool on=value(Field::enabled)!=0,patch=value(Field::sendSource)!=0,vce=value(Field::pan)==32;
   auto ready=[&](Field f){return context.writable&&trackMixEditable(context.raw,{context.track,f});};
   enabled.setButtonText(on?"Track ON - disable":"Track OFF - enable");enabled.setEnabled(context.canSwitch);
   panMode.setButtonText(vce?"Pan: Patch (VCE)":"Pan: Track");panMode.setEnabled(ready(Field::pan));
   fxSource.setButtonText(patch?"FX: Patch":"FX: Multi");fxSource.setEnabled(ready(Field::sendSource));
   dry1.setButtonText(value(Field::dry1)?"Dry 1 ON":"Dry 1 OFF");dry1.setEnabled(ready(Field::dry1));
   dry2.setButtonText(value(Field::dry2)?"Dry 2 ON":"Dry 2 OFF");dry2.setEnabled(ready(Field::dry2));
   for(size_t i=0;i<sliders.size();++i){
    const auto f=trackFaders[i];const auto spec=trackMixSpec({context.track,f});
    auto& s=sliders[i];labels[i].setText(spec->name,juce::dontSendNotification);
    const bool pan=f==Field::pan;const auto low=spec->min,high=pan?31:spec->max;
    s.setRange(low,high,1);s.setDoubleClickReturnValue(pan,0);
    s.textFromValueFunction=[pan](double v){return juce::String(sy85::ui::formatValue(pan?sy85::ui::MusicalValue::pan:sy85::ui::MusicalValue::number,int(v)));};
    s.valueFromTextFunction=[pan,low,high,&s](const juce::String& text){auto n=sy85::ui::parseValue(pan?sy85::ui::MusicalValue::pan:sy85::ui::MusicalValue::number,text.toStdString(),low,high);return n?double(*n):s.getValue();};
    s.setValue(pan&&vce?std::max(-31,(mu::wire(context.raw,context.track,5)&63)-32):value(f),juce::dontSendNotification);
    s.updateText();s.setChangeNotificationOnlyOnRelease(!context.live);s.setEnabled(ready(f)&&!(pan&&vce));
    s.setTooltip(pan?"FX send and dry output routing affect audible pan.":f==Field::send&&patch?"Patch FX inherited; select Multi FX to edit send.":spec->name);
   }
  }
  for(size_t i=0;i<sliders.size();++i){labels[i].setVisible(track);sliders[i].setVisible(track);}
  resized();
 }
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().toFloat();g.setColour(juce::Colour(0xff20282f));g.fillRoundedRectangle(r,8);
  g.setColour(juce::Colour(context.track>=0?0xff82bdca:0xffb6b8e6).withAlpha(.75f));g.drawRoundedRectangle(r.reduced(.6f),8,1);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(12,10);auto top=r.removeFromTop(30);
  back.setVisible(false);if(preview.isVisible())preview.setBounds(top.removeFromRight(86).reduced(2));title.setBounds(top.reduced(0,2));scope.setBounds(r.removeFromTop(22));
  detail.setBounds(r.removeFromTop(context.track>=0?56:42));
  auto bottom=r.removeFromBottom(34);(context.draft?save:makeDraft).setBounds(bottom.reduced(2));
  auto h=r.removeFromBottom(29);undo.setBounds(h.removeFromLeft(h.getWidth()/2).reduced(2));redo.setBounds(h.reduced(2));
  if(context.track<0){summary.setBounds(r.reduced(2));return;}
  enabled.setBounds(r.removeFromTop(30).reduced(2));
  auto modes=r.removeFromTop(30);panMode.setBounds(modes.removeFromLeft(modes.getWidth()/2).reduced(2));fxSource.setBounds(modes.reduced(2));
  auto dry=r.removeFromTop(30);dry1.setBounds(dry.removeFromLeft(dry.getWidth()/2).reduced(2));dry2.setBounds(dry.reduced(2));
  const int height=std::clamp(r.getHeight()/5,24,38);
  for(size_t i=0;i<sliders.size();++i){auto row=r.removeFromTop(height);labels[i].setBounds(row.removeFromLeft(std::min(138,row.getWidth()*43/100)).reduced(1,2));sliders[i].setBounds(row.reduced(2));}
 }
};
