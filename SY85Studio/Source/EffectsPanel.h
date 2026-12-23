#pragma once
#include "EffectsWire.h"
#include "StudioLook.h"
#include "FxCaptureState.h"
#include "FxAutoGesture.h"
#include <functional>
namespace sy85::ui {
class EffectsPanel final : public juce::Component {
 struct Unit {
  juce::Label title;
  juce::ComboBox algorithm;
  std::array<juce::Label,8> labels,notes;
  std::array<FineSlider,8> sliders;
 };
 std::array<Unit,2> units;
 juce::Label hint,routeLabel;
 juce::ComboBox route;
 juce::TextButton mark{"Mark baseline"},receive{"Read synth"},copy{"Copy FX report"};
 juce::ToggleButton sharedMappings{"Shared FX"},autoApply{"Auto apply"};
 fx::AutoGesture autoGesture;
 bool dragging=false;
 void beginAuto(int u,int p){
  autoGesture.cancel();
  if(autoApply.getToggleState()&&synced&&!blocked&&!monitoring&&!captureState.pending&&onBeginAuto)
   if(auto epoch=onBeginAuto(snapshot))autoGesture.begin(snapshot,u,p,*epoch);
 }
 void finishAuto(){
  if(auto epoch=autoGesture.finish(snapshot);epoch&&onAutoApply&&autoApply.getToggleState()&&!blocked&&!monitoring&&!captureState.pending)
   onAutoApply(snapshot,*epoch);
 }
 pf::Bytes snapshot,baseline;
 bool synced=false,blocked=true,updating=false,monitoring=false;
 fx::CaptureState captureState;
 void refresh(){
  juce::ScopedValueSetter<bool> guard(updating,true);
  bool mapped=false;
  auto r=fx::routing(snapshot);
  route.setSelectedId(r?*r+1:0,juce::dontSendNotification);
  route.setEnabled(r.has_value()&&synced&&!blocked&&!captureState.pending);
  mark.setEnabled(r.has_value()&&synced&&!blocked&&!monitoring&&!captureState.pending);
  receive.setEnabled(r.has_value()&&!blocked&&!monitoring&&!captureState.pending);
  copy.setEnabled(r.has_value()&&!monitoring&&captureState.canCopy(blocked));
  for(int u=0;u<2;++u){
   auto& w=units[u];auto type=fx::type(snapshot,u);
   w.algorithm.setSelectedId(type?*type+1:0,juce::dontSendNotification);
   w.algorithm.setEnabled(type.has_value()&&synced&&!blocked&&!captureState.pending);
   for(int p=0;p<8;++p){
    auto label=type?fx::algorithms[*type].parameters[p]:std::string_view{};
    w.labels[p].setText(label.empty()?"":juce::String(p+1)+". "+juce::String(label.data()),juce::dontSendNotification);
    auto value=fx::value(snapshot,u,p);
    auto c=type?fx::candidate(*type,p):nullptr;
    if(c&&c->shared&&!sharedMappings.getToggleState())value.reset();
    if(c&&c->shared&&value)w.labels[p].setText(juce::String(p+1)+". "+juce::String(label.data())+" ~",juce::dontSendNotification);
    w.sliders[p].setVisible(value.has_value());w.notes[p].setVisible(!label.empty()&&!value.has_value());
    w.sliders[p].setEnabled(!blocked&&!monitoring&&!captureState.pending&&value.has_value());
    w.notes[p].setText(juce::String(fx::readOnlyText(snapshot,u,p)),juce::dontSendNotification);
    if(value){w.sliders[p].setTooltip(c->shared?"Shared-range mapping; hardware verification pending. Staged only.":c->format==fx::Format::milliseconds?"Staged 0-127 ms only; higher packed values protected. Explicit Send required.":"Mapped FX value; hold Shift before dragging for fine adjustment. Drag to stage locally. Explicit Send to Edit Buffer required.");w.sliders[p].setRange(0,c->maximum,1);w.sliders[p].setValue(*value,juce::dontSendNotification);w.sliders[p].updateText();mapped=true;}
   }
  }
  hint.setText(captureState.pending?"Receiving FX data | Wait for completed readback":
   blocked?"MIDI transfer / patch unsynchronised":
   monitoring?"Mute/Solo active | Reset M/S before staged edits or diagnostic read":
   captureState.failed?"Readback not verified | Read synth again":
   captureState.ready?"Fresh readback | Copy FX report":
   !baseline.empty()?"Baseline marked | Change one hardware parameter, then Read synth":
   mapped?(autoApply.getToggleState()?"Auto apply: mapped fields on release | ~ shared, staged only":"Staged sliders | Send to Edit Buffer | ~ shared, ? read only"):
   "Protected fields | ? = inferred | Read synth to capture",juce::dontSendNotification);
 }
public:
 std::function<void(bool)> onHistoryGesture;
 std::function<bool(int,int)> onType;
 std::function<bool(int)> onRouting;
 std::function<bool()> onRead;
 std::function<bool(const pf::Bytes&,const pf::Bytes&)> onStage;
 std::function<std::optional<uint64_t>(const pf::Bytes&)> onBeginAuto;
 std::function<void(const pf::Bytes&,uint64_t)> onAutoApply;
 EffectsPanel(){
  for(auto* widget:std::initializer_list<juce::Component*>{&routeLabel,&route,&mark,&receive,&copy,&sharedMappings,&autoApply})addAndMakeVisible(widget);
  sharedMappings.setTooltip("Opt in to common documented FX ranges and inferred packed positions. Hardware verification is pending; these edits always require explicit Send.");
  autoApply.setTooltip("When a verified patch is live, send one edit buffer on slider release for verified mapped fields. Never automatically send recalled offline patches or shared mappings.");
  sharedMappings.onClick=[this]{autoGesture.cancel();refresh();};
  autoApply.onClick=[this]{autoGesture.cancel();refresh();};
  routeLabel.setText("Routing",juce::dontSendNotification);routeLabel.setFont(StudioLook::panelFont(15.f));
  for(int i=0;i<3;++i)route.addItem(juce::String(fx::routingNames[i].data()),i+1);
  route.onChange=[this]{if(updating)return;auto old=fx::routing(snapshot);int n=route.getSelectedId()-1;if(!blocked&&synced&&old&&n>=0&&n!=*old&&onRouting&&onRouting(n)){blocked=true;synced=false;captureState.changed();}refresh();};
  mark.onClick=[this]{if(synced&&!blocked&&!monitoring&&!captureState.pending){baseline=snapshot;captureState.mark();refresh();}};
  receive.setTooltip("Explicitly receive the current edit buffer. Unsaved local edits may be replaced. Stop Mute/Solo first.");
  receive.onClick=[this]{
   if(!onRead||blocked||monitoring||captureState.pending)return;
   captureState.begin();refresh();
   if(!onRead()){captureState.finish(false);refresh();}
  };
  copy.onClick=[this]{if(!captureState.canCopy(blocked)||monitoring)return;juce::SystemClipboard::copyTextToClipboard(juce::String(fx::captureReport(snapshot,baseline)));captureState.changed();refresh();};
  addAndMakeVisible(hint);hint.setColour(juce::Label::textColourId,StudioLook::muted());hint.setFont(StudioLook::panelFont(13.5f));
  for(int u=0;u<2;++u){auto& w=units[u];
   addAndMakeVisible(w.title);w.title.setText("FX "+juce::String(u+1),juce::dontSendNotification);w.title.setFont(StudioLook::panelFont(17.0f,juce::Font::bold));w.title.setColour(juce::Label::textColourId,StudioLook::accent());
   addAndMakeVisible(w.algorithm);w.algorithm.setTextWhenNothingSelected("No effect loaded");w.algorithm.setTooltip("Choose an algorithm on connected hardware; automatically receive the new effect data.");
   for(int a=0;a<int(fx::algorithms.size());++a)w.algorithm.addItem(juce::String(a).paddedLeft('0',2)+"  "+juce::String(fx::name(a).data()),a+1);
   w.algorithm.onChange=[this,u]{if(updating)return;int a=units[u].algorithm.getSelectedId()-1;auto old=fx::type(snapshot,u);if(!blocked&&synced&&old&&a>=0&&a!=*old&&onType&&onType(u,a)){blocked=true;synced=false;captureState.changed();}refresh();};
   for(int p=0;p<8;++p){
    addAndMakeVisible(w.labels[p]);w.labels[p].setFont(StudioLook::panelFont(15.0f));
    addAndMakeVisible(w.notes[p]);w.notes[p].setText("Not mapped",juce::dontSendNotification);w.notes[p].setFont(StudioLook::panelFont(13.5f));w.notes[p].setColour(juce::Label::textColourId,StudioLook::muted());
    auto& sl=w.sliders[p];addAndMakeVisible(sl);sl.setSliderStyle(juce::Slider::LinearHorizontal);sl.setTextBoxStyle(juce::Slider::TextBoxRight,true,84,24);sl.setTooltip("Mapped FX value; hold Shift before dragging for fine adjustment. Drag to stage locally. Explicit Send to Edit Buffer required.");
    sl.textFromValueFunction=[this,u,p](double raw){auto a=fx::type(snapshot,u);auto c=a?fx::candidate(*a,p):nullptr;return c?juce::String(fx::formatted(c->format,int(raw))):juce::String(int(raw));};
    sl.setScrollWheelEnabled(false);
    sl.onDragStart=[this,u,p]{dragging=true;if(onHistoryGesture)onHistoryGesture(true);beginAuto(u,p);};
    sl.onDragEnd=[this]{dragging=false;if(onHistoryGesture)onHistoryGesture(false);finishAuto();};
    sl.onValueChange=[this,u,p]{
     if(updating||blocked||monitoring||captureState.pending)return;
     auto a=fx::type(snapshot,u);auto c=a?fx::candidate(*a,p):nullptr;
     if(!c||(c->shared&&!sharedMappings.getToggleState()))return;
     if(!dragging)beginAuto(u,p);
     auto change=fx::stage(snapshot,u,p,int(units[u].sliders[p].getValue()));
     if(change&&*change!=snapshot&&onStage&&onStage(snapshot,*change)){
      autoGesture.changed(snapshot,*change);snapshot=std::move(*change);synced=false;captureState.changed();
     }else autoGesture.cancel();
     refresh();if(!dragging)finishAuto();
    };
   }
  }
  refresh();
 }
 void setSnapshot(std::span<const uint8_t> raw,bool isSynced,bool busy){
  if(synced==isSynced&&blocked==busy&&raw.size()==snapshot.size()&&std::equal(raw.begin(),raw.end(),snapshot.begin()))return;
  if(raw.size()!=snapshot.size()||!std::equal(raw.begin(),raw.end(),snapshot.begin())){captureState.changed();autoGesture.cancel();}
  if(busy)autoGesture.cancel();
  snapshot.assign(raw.begin(),raw.end());synced=isSynced;blocked=busy;refresh();
 }
 void finishRead(bool ok){if(captureState.pending){captureState.finish(ok);refresh();}}
 void cancelAutoApply(){autoGesture.cancel();}
 void invalidateCapture(){autoGesture.cancel();captureState.invalidate();refresh();}
 void resetCapture(){autoGesture.cancel();baseline.clear();captureState.mark();refresh();}
 void setMonitoring(bool active){if(monitoring!=active){monitoring=active;if(active){autoGesture.cancel();captureState.changed();}refresh();}}
 void visibilityChanged()override{if(!isVisible()){autoGesture.cancel();if(dragging&&onHistoryGesture)onHistoryGesture(false);dragging=false;}}
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().toFloat();StudioLook::paintRecess(g,r);
  for(const auto& u:units){
   auto card=u.title.getBounds().getUnion(u.algorithm.getBounds()).getUnion(u.labels.back().getBounds()).getUnion(u.notes.back().getBounds()).expanded(4,2).toFloat();
   StudioLook::paintRecess(g,card);
   g.setColour(StudioLook::accent().withAlpha(.65f));g.fillRoundedRectangle(juce::Rectangle<float>(card.getX()+8.0f,card.getY()+1.0f,28.0f,2.0f),1.0f);
  }
 }
 void resized()override{
  auto r=getLocalBounds().reduced(9);hint.setBounds(r.removeFromBottom(23));
  auto tools=r.removeFromTop(32);
  routeLabel.setBounds(tools.removeFromLeft(66));route.setBounds(tools.removeFromLeft(140).reduced(1,2));
  // Reserve space for switches before laying out diagnostics.
  const int toggleWidth=std::min(112,std::max(72,tools.getWidth()/5));
  sharedMappings.setBounds(tools.removeFromLeft(toggleWidth).reduced(1,2));autoApply.setBounds(tools.removeFromLeft(toggleWidth).reduced(1,2));
  for(auto* b:{&copy,&receive,&mark})b->setBounds(tools.removeFromRight(std::min(138,tools.getWidth()/(b==&copy?3:b==&receive?2:1))).reduced(2,2));
  for(int u=0;u<2;++u){auto area=r.removeFromLeft(r.getWidth()/(2-u)).reduced(6,0);auto& w=units[u];auto heading=area.removeFromTop(33);w.title.setBounds(heading.removeFromLeft(48));w.algorithm.setBounds(heading.reduced(1,2));
   for(int p=0;p<8;++p){auto row=area.removeFromTop(area.getHeight()/(8-p));w.labels[p].setBounds(row.removeFromLeft(row.getWidth()/2));w.sliders[p].setBounds(row.reduced(1,1));w.notes[p].setBounds(row);}
  }
 }
};
}
