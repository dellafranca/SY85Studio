#pragma once
#include "Monitor.h"
#include "Performance.h"
#include "BankLabels.h"
#include "PerformanceVoiceNames.h"
#include "StudioLook.h"
#include "EffectsPanel.h"
#include "EditorLayout.h"
#include "MusicalValues.h"
#include "PerformanceRangeView.h"
#include "LayerRangeSlider.h"
#include <functional>
#include <cmath>
namespace sy85::ui {
class PerformancePanel final : public juce::Component {
 static constexpr size_t fieldCount=std::size(pf::fields),commonCount=std::size(pf::common);
 class MusicalSlider : public FineSlider {
 public:
  MusicalValue kind=MusicalValue::number;
  bool centreDetent=false;
  juce::String getTextFromValue(double v)override{return juce::String(formatValue(kind,int(std::lround(v))));}
  double getValueFromText(const juce::String& input)override{
   auto value=parseValue(kind,input.toStdString(),int(getMinimum()),int(getMaximum()));
   return value?double(*value):getValue(); // invalid text never changes a patch
  }
  double snapValue(double attempted,DragMode mode)override{
   const double radius=kind==MusicalValue::fineSteps?.49:1.0;
   if(centreDetent&&!fineAdjustmentActive()&&mode==juce::Slider::absoluteDrag&&std::abs(attempted)<=radius)return 0.0;
   return attempted;
  }
 };
 // Real vector lamp, not a TextButton or font glyph. Button owns keyboard focus,
 // hover and hit-testing; no automatic toggle before model acceptance.
 class LayerLamp final : public juce::Button {
 public:
  juce::Colour tint=juce::Colour(0xff989898);
  LayerLamp():juce::Button("Layer enable"){
   setClickingTogglesState(false);setToggleable(true);setMouseCursor(juce::MouseCursor::PointingHandCursor);
   setWantsKeyboardFocus(true);
  }
  void paintButton(juce::Graphics& g,bool over,bool down)override{
   auto centre=getLocalBounds().toFloat().getCentre();
   const bool lit=getToggleState();
   auto rim=juce::Rectangle<float>(13,13).withCentre(centre);
   auto lens=rim.reduced(2.0f);
   if(lit){g.setColour(tint.withAlpha(.17f));g.fillEllipse(rim.expanded(3.0f));}
   g.setColour(StudioLook::colour(theme::keyWell));g.fillEllipse(rim);
   g.setColour((over&&isEnabled())||hasKeyboardFocus(false)?StudioLook::accent():StudioLook::edge());g.drawEllipse(rim,1.0f);
   auto top=lit?tint.brighter(.40f):StudioLook::colour(theme::tabSurface).brighter(.22f);
   auto bottom=lit?tint.darker(.45f):StudioLook::colour(theme::keyWell);
   if(down){top=top.darker(.2f);bottom=bottom.darker(.2f);}
   if(!isEnabled()){top=top.withMultipliedAlpha(.65f);bottom=bottom.withMultipliedAlpha(.65f);}
   g.setGradientFill(juce::ColourGradient(top,lens.getCentreX(),lens.getY(),bottom,lens.getCentreX(),lens.getBottom(),false));g.fillEllipse(lens);
  }
 };
 static constexpr size_t enabledRow=2;
 std::array<juce::TextButton,4> mute,solo,findVoice;
 juce::TextButton clearSolo{"Clear solo"},resetMix{"Reset M/S"};
 std::array<LayerLamp,4> layerLamps;
 std::array<juce::ComboBox,4> banks,programs;
 std::array<juce::Label,4> headings,voiceNames;
 std::array<juce::Rectangle<int>,4> layerStrips;
 juce::Rectangle<int> commonStrip;
 static constexpr size_t keyRow=8,velocityRow=10;
 static_assert(pf::fields[keyRow].field==pf::Field::noteLow&&pf::fields[velocityRow].field==pf::Field::velLow);
 static bool visibleRow(size_t k){return k!=enabledRow&&k!=keyRow&&k!=keyRow+1&&k!=velocityRow+1;}
 std::array<LayerRangeSlider,4> velocities;
 void cancelRanges(){
  keyRanges.cancelDrag();
  for(auto& x:velocities)x.cancelDrag();
 }
 std::array<juce::Label,fieldCount> rowLabels;
 std::array<std::array<MusicalSlider,keyRow>,4> sliders;
 std::array<juce::Label,commonCount> commonLabels;
 std::array<FineSlider,commonCount> commonSliders;
 juce::ComboBox fxRouting;
 std::array<juce::TextButton,2> fxSummary;
 PerformanceRangeView keyRanges;
 std::array<int,4> menuBank{{-2,-2,-2,-2}};
 std::array<std::string,4> bankDescription;

 juce::Label status;
 EffectsPanel fxPanel;juce::TextButton fxPage{"FX parameters"};bool showFx=false;
 juce::TextButton captureButton{"Add to Performances bank"},verifyButton{"Verify hardware format"};
 pf::Bytes snapshot;
 bool syncing=false,busy=false,confirmed=false,live=false;
 void caption(const juce::String& text){status.setText(text,juce::dontSendNotification);}
 void configure(juce::Slider& slider,int low,int high){
  slider.setRange(low,high,1);slider.setSliderStyle(juce::Slider::LinearHorizontal);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,62,23);
 }
 void configureSelectors(int l,bool ok){
  const bool internal=ok&&pf::internalBank(snapshot,l);
  const bool assignable=ok&&pf::assignableBank(snapshot,l);
  const int bank=pf::directoryBank(snapshot,l);
  const std::string raw=ok?pf::layerBankBytes(snapshot,l):std::string{};
  if(bankDescription[l]!=raw||banks[l].getNumItems()==0){
   bankDescription[l]=raw;banks[l].clear(juce::dontSendNotification);
   for(int n=1;n<=4;++n)banks[l].addItem(voiceBankLabel(n-1),n);
   if(ok&&bank<0)banks[l].addItem("Unmapped "+juce::String(raw),100);
   banks[l].setTextWhenNothingSelected("No bank");
  }
  if(menuBank[l]!=bank){
   menuBank[l]=bank;programs[l].clear(juce::dontSendNotification);
   for(int n=0;n<=62;++n){
    auto name=pf::slotLabel(n);
    if(auto* f=pf::factoryVoiceAt(bank,n))name+="  -  "+std::string(f->name);
    programs[l].addItem(juce::String(name),n+1);
   }
   programs[l].setTextWhenNothingSelected("No voice");
  }
  banks[l].setEnabled(assignable&&pf::layerUiEditable(snapshot,l,busy));programs[l].setEnabled(assignable&&pf::layerUiEditable(snapshot,l,busy));
  banks[l].setSelectedId(pf::displayedBankId(snapshot,l),juce::dontSendNotification);
  programs[l].setSelectedId(ok?pf::value(snapshot,l,pf::Field::program)+1:0,juce::dontSendNotification);
  const auto details=ok?juce::String(pf::layerReferenceDiagnostic(snapshot,l)):juce::String("Receive a Performance first");
  banks[l].setTooltip(assignable&&!internal?details+" | Displayed bank number follows the factory directory; hardware mapping is unverified. Reselecting this bank preserves its bytes. Live edits use the verified Performance edit buffer.":details);
  programs[l].setTooltip(internal?details+" | Factory names, not live voice names":assignable?details+" | Slot choice preserves the exact bank bytes. Live edits use the verified Performance edit buffer.":details);
 }
 void showEffects(bool visible){
  showFx=visible;cancelRanges();fxPage.setButtonText(showFx?"Layer mixer":"FX parameters");
  fxPage.setToggleState(showFx,juce::dontSendNotification);fxPanel.setVisible(showFx);
  for(auto& x:headings)x.setVisible(!showFx);
  for(auto& x:voiceNames)x.setVisible(!showFx);
  for(size_t k=0;k<fieldCount;++k)rowLabels[k].setVisible(!showFx&&visibleRow(k));
  for(auto& x:velocities)x.setVisible(!showFx);
  for(auto& group:sliders)for(size_t k=0;k<keyRow;++k)group[k].setVisible(!showFx&&k>enabledRow);
  for(auto& x:layerLamps)x.setVisible(!showFx);for(int l=0;l<4;++l)for(auto* b:{&mute[l],&solo[l],&findVoice[l]})b->setVisible(!showFx);
  for(auto& x:banks)x.setVisible(!showFx);
  for(auto& x:programs)x.setVisible(!showFx);
  keyRanges.setVisible(!showFx);resized();
 }
 void update(){
  juce::ScopedValueSetter<bool> guard(syncing,true);
  bool ok=pf::layout(snapshot);
  for(int l=0;l<4;++l){
   auto* ref=pf::layerFactoryVoice(snapshot,l);
   auto text=ref?juce::String(ref->name):ok?juce::String("Unmapped voice ") + juce::String(pf::slotLabel(pf::value(snapshot,l,pf::Field::program))):juce::String("No voice data");
   const bool enabled=ok&&pf::value(snapshot,l,pf::Field::enabled)!=0;
   layerLamps[l].setToggleState(enabled,juce::dontSendNotification);
   layerLamps[l].setEnabled(ok&&!busy);
   layerLamps[l].setTooltip(juce::String(enabled?"Disable layer ":"Enable layer ")+juce::String("ABCD").substring(l,l+1));
   layerLamps[l].setTitle(layerLamps[l].getTooltip());
   headings[l].setColour(juce::Label::textColourId,enabled?PerformanceRangeView::laneColour(l):juce::Colour(0xff989898));
   velocities[l].sync(ok?pf::value(snapshot,l,pf::Field::velLow):1,ok?pf::value(snapshot,l,pf::Field::velHigh):127,ok,busy,enabled);
   configureSelectors(l,ok);
   voiceNames[l].setText(text,juce::dontSendNotification);voiceNames[l].setColour(juce::Label::textColourId,enabled?StudioLook::ink():StudioLook::muted().withAlpha(.48f));
   voiceNames[l].setTooltip(ok?juce::String(pf::layerReferenceDiagnostic(snapshot,l))+(ref?" | Factory reference only":" | Save received Performance SYX for bank analysis."):"Receive a Performance first");
  }
  for(int l=0;l<4;++l)for(size_t k=0;k<keyRow;++k){
   auto f=pf::fields[k].field;auto& slider=sliders[l][k];
   slider.setEnabled(pf::layerUiEditable(snapshot,l,busy)&&((f!=pf::Field::bank&&f!=pf::Field::program)||pf::internalBank(snapshot,l)));
   if(ok)slider.setValue(pf::value(snapshot,l,f),juce::dontSendNotification);
  }
  for(size_t k=0;k<commonCount;++k){auto& s=commonSliders[k];s.setEnabled(ok&&!busy&&k!=1&&k!=2&&k!=3);if(ok)s.setValue(snapshot[pf::common[k].offset],juce::dontSendNotification);}
  fxRouting.setEnabled(ok&&!busy);fxRouting.setSelectedId(ok?snapshot[pf::common[1].offset]+1:0,juce::dontSendNotification);
  for(int k=0;k<2;++k){fxSummary[k].setEnabled(ok&&!busy);fxSummary[k].setButtonText(ok?juce::String(fx::name(snapshot[pf::common[k+2].offset]).data()):"Choose algorithm");}
  keyRanges.setSnapshot(snapshot,busy);
  fxPanel.setSnapshot(snapshot,live&&!busy,busy);
  captureButton.setEnabled(!busy&&pf::validRaw(snapshot));verifyButton.setEnabled(ok&&!busy&&!confirmed);
  if(snapshot.empty())caption("Select PERFORMANCE on the SY85, then Receive Performance.");
  else if(!ok)caption("Captured "+juce::String(int(snapshot.size()))+" bytes; layout unverified. Save patch SYX for analysis; editing disabled.");
  else caption(busy?"Waiting for MIDI transfer":live?"Live editing | Names: factory reference":confirmed?"Local edits | Names: factory reference":"Local edits only | Verify hardware format before sending");
  repaint();
 }
 void accept(pf::Bytes b){
  const bool referenceEdit=pf::aliasAssignmentEdit(snapshot,b);
  if(onEdit&&onEdit(snapshot,b)){
   
   snapshot=std::move(b);update();
   if(referenceEdit)caption("Voice assignment updated | See MIDI status for live or local state");
  }else {cancelRanges();update();}
 }
public:
 void addPatchActions(juce::PopupMenu& menu,bool onlyAvailable=false) const {if(!onlyAvailable||captureButton.isEnabled())menu.addItem(28,captureButton.getButtonText(),captureButton.isEnabled());if(!onlyAvailable||verifyButton.isEnabled())menu.addItem(29,verifyButton.getButtonText(),verifyButton.isEnabled());}
 void patchAction(int id){auto* b=id==28?&captureButton:id==29?&verifyButton:nullptr;if(b&&b->isEnabled()&&b->onClick)b->onClick();}

 std::function<void(int,int)> onMonitor;
 std::function<void(int,juce::Component&)> onFind;
 void monitoring(Monitor m,bool ready){
  clearSolo.setEnabled(ready&&m.solo!=0);resetMix.setEnabled(ready&&m.active());
  fxPanel.setMonitoring(m.active());
  for(int p=0;p<4;++p){
   auto enabled=pf::layerUiEditable(snapshot,p,false);
   mute[p].setEnabled(ready&&enabled);solo[p].setEnabled(ready&&enabled);
   mute[p].setToggleState((m.mute>>p)&1,juce::dontSendNotification);
   solo[p].setToggleState((m.solo>>p)&1,juce::dontSendNotification);
   findVoice[p].setEnabled(enabled&&!busy&&pf::assignableBank(snapshot,p));
  }
 }
 std::function<void(bool)> onHistoryGesture;
 std::function<bool(const pf::Bytes&,const pf::Bytes&)> onEdit;
 std::function<void()> onCapture,onVerify;
 std::function<bool(int,int)> onEffectType;
 std::function<bool(int)> onEffectRouting;
 std::function<bool()> onEffectRead;
 std::function<std::optional<uint64_t>(const pf::Bytes&)> onEffectBeginAuto;
 std::function<void(const pf::Bytes&,uint64_t)> onEffectAutoApply;
 void cancelEffectAutoApply(){fxPanel.cancelAutoApply();}
 void setAudioKeySource(bool audio){keyRanges.setAudioKeySource(audio);}
 void finishEffectRead(bool ok){fxPanel.finishRead(ok);}
 void invalidateEffectCapture(){fxPanel.invalidateCapture();}
 void resetEffectCapture(){fxPanel.resetCapture();}
 PerformancePanel(){
  addAndMakeVisible(fxPage);addChildComponent(fxPanel);
  fxPage.onClick=[this]{showEffects(!showFx);};
  addAndMakeVisible(clearSolo);addAndMakeVisible(resetMix);
  clearSolo.onClick=[this]{if(onMonitor)onMonitor(0,2);};
  resetMix.onClick=[this]{if(onMonitor)onMonitor(0,3);};
  for(int l=0;l<4;++l){
   for(auto* b:{&mute[l],&solo[l],&findVoice[l]})addAndMakeVisible(b);
   mute[l].setButtonText("M");solo[l].setButtonText("S");findVoice[l].setButtonText("Find");
   mute[l].setTooltip("Temporary mute");solo[l].setTooltip("Solo this layer or add it to the solo group");
   findVoice[l].setTooltip("Search and preview internal voices");
   mute[l].onClick=[this,l]{if(onMonitor)onMonitor(l,0);};
   solo[l].onClick=[this,l]{if(onMonitor)onMonitor(l,1);};
   findVoice[l].onClick=[this,l]{if(onFind)onFind(l,findVoice[l]);};
  }
  addAndMakeVisible(keyRanges);
  keyRanges.onRange=[this](int l,int low,int high){
   if(syncing||!pf::layerUiEditable(snapshot,l,busy))return;
   try{auto next=snapshot;
    if(low>pf::value(next,l,pf::Field::noteHigh))next=pf::change(next,l,pf::Field::noteHigh,high);
    next=pf::change(next,l,pf::Field::noteLow,low);next=pf::change(next,l,pf::Field::noteHigh,high);
    accept(std::move(next));
   }catch(const std::exception& e){update();caption(e.what());}
  };
  fxPanel.onHistoryGesture=[this](bool begin){if(onHistoryGesture)onHistoryGesture(begin);};
  keyRanges.onHistoryGesture=[this](bool begin){if(onHistoryGesture)onHistoryGesture(begin);};
  fxPanel.onType=[this](int u,int a){return onEffectType&&onEffectType(u,a);};
  fxPanel.onRouting=[this](int value){return onEffectRouting&&onEffectRouting(value);};
  fxPanel.onRead=[this]{return onEffectRead&&onEffectRead();};
  fxPanel.onBeginAuto=[this](const pf::Bytes& b)->std::optional<uint64_t>{return onEffectBeginAuto?onEffectBeginAuto(b):std::nullopt;};
  fxPanel.onAutoApply=[this](const pf::Bytes& b,uint64_t epoch){if(onEffectAutoApply)onEffectAutoApply(b,epoch);};
  fxPanel.onStage=[this](const pf::Bytes& expected,const pf::Bytes& b){if(!fx::candidateEdit(expected,b)||!onEdit||!onEdit(expected,b))return false;snapshot=b;live=false;caption("Local FX edits | Send to Edit Buffer to audition");return true;};
  addAndMakeVisible(status);status.setColour(juce::Label::textColourId,StudioLook::muted());status.setFont(StudioLook::panelFont(13.0f));
  addAndMakeVisible(captureButton);captureButton.onClick=[this]{if(onCapture)onCapture();};addAndMakeVisible(verifyButton);verifyButton.onClick=[this]{if(onVerify)onVerify();};
  for(size_t k=0;k<fieldCount;++k){addAndMakeVisible(rowLabels[k]);rowLabels[k].setFont(StudioLook::panelFont(15.0f,juce::Font::bold));rowLabels[k].setText(k==keyRow?"Key range":k==velocityRow?"Velocity range":k==0?"Voice bank":k==4?"Fine tune (steps)":pf::fields[k].name,juce::dontSendNotification);}
  for(int l=0;l<4;++l){addAndMakeVisible(headings[l]);headings[l].setText(juce::String("LAYER ")+juce::String("ABCD").substring(l,l+1),juce::dontSendNotification);
   headings[l].setJustificationType(juce::Justification::centred);headings[l].setFont(StudioLook::panelFont(16.0f,juce::Font::bold));headings[l].setColour(juce::Label::textColourId,StudioLook::accent());
   addAndMakeVisible(voiceNames[l]);voiceNames[l].setJustificationType(juce::Justification::centred);voiceNames[l].setFont(StudioLook::panelFont(15.0f,juce::Font::bold));voiceNames[l].setColour(juce::Label::textColourId,StudioLook::ink());
   const auto prefix=headings[l].getText();
   addAndMakeVisible(velocities[l]);
   velocities[l].setup(MusicalValue::number,prefix+" velocity range");
   
   velocities[l].onHistoryGesture=[this](bool begin){if(onHistoryGesture)onHistoryGesture(begin);};
   velocities[l].onEndpoint=[this,l](bool lo,int n){
    if(syncing||!pf::layerUiEditable(snapshot,l,busy))return;
    try{accept(pf::change(snapshot,l,lo?pf::Field::velLow:pf::Field::velHigh,n));}
    catch(const std::exception& e){update();caption(e.what());}
   };
   for(size_t k=0;k<keyRow;++k){
    auto& slider=sliders[l][k];addAndMakeVisible(slider);auto s=pf::fields[k];
    if(s.field==pf::Field::pan)slider.kind=MusicalValue::pan;
    else if(s.field==pf::Field::shift)slider.kind=MusicalValue::semitones;
    else if(s.field==pf::Field::detune)slider.kind=MusicalValue::fineSteps;
    configure(slider,s.min,s.max);slider.updateText();
    if(s.field==pf::Field::pan||s.field==pf::Field::detune||s.field==pf::Field::shift){slider.centreDetent=true;slider.setDoubleClickReturnValue(true,0);}
    if(s.field==pf::Field::pan)slider.setTooltip("L31 to R31; C is centre. Double-click to centre; type L/R/C for exact entry.");
    if(s.field==pf::Field::shift)slider.setTooltip("Semitone shift (-63 to +63). Double-click to reset.");
    if(s.field==pf::Field::detune)slider.setTooltip("SY85 fine tune steps (-7 to +7); full range is about +/-2 cents. Double-click to reset.");
    slider.onDragStart=[this]{if(onHistoryGesture)onHistoryGesture(true);};slider.onDragEnd=[this]{if(onHistoryGesture)onHistoryGesture(false);};
    slider.onValueChange=[this,l,k]{if(syncing||!pf::layerUiEditable(snapshot,l,busy))return;try{accept(pf::change(snapshot,l,pf::fields[k].field,int(sliders[l][k].getValue())));}catch(const std::exception& e){update();caption(e.what());}};
   }
  }
  for(size_t k=0;k<commonCount;++k){addAndMakeVisible(commonLabels[k]);commonLabels[k].setFont(StudioLook::panelFont(14.0f));commonLabels[k].setText(juce::String(pf::common[k].name)+(k>=1&&k<=3?" *":""),juce::dontSendNotification);addAndMakeVisible(commonSliders[k]);configure(commonSliders[k],pf::common[k].min,pf::common[k].max);
   if(k==1)commonSliders[k].setTooltip("Live routing with readback; offline routing is staged locally.");
   if(k==2||k==3){commonSliders[k].setTooltip("Use FX parameters to choose a named hardware algorithm.");}
   commonSliders[k].onDragStart=[this]{if(onHistoryGesture)onHistoryGesture(true);};commonSliders[k].onDragEnd=[this]{if(onHistoryGesture)onHistoryGesture(false);};
   commonSliders[k].onValueChange=[this,k]{if(syncing||busy)return;try{accept(pf::changeCommon(snapshot,k,int(commonSliders[k].getValue())));}catch(const std::exception& e){update();caption(e.what());}};
  }
  addAndMakeVisible(fxRouting);
  fxRouting.addItem("Off",1);fxRouting.addItem("Serial",2);fxRouting.addItem("Parallel",3);
  fxRouting.setTooltip("Select effect routing. Live changes request a fresh edit buffer; local changes require Send.");
  fxRouting.onChange=[this]{if(syncing||busy||fxRouting.getSelectedId()<1)return;try{const int value=fxRouting.getSelectedId()-1;if(live){if(onEffectRouting)onEffectRouting(value);update();}else accept(pf::changeCommon(snapshot,1,value));}catch(const std::exception& e){update();caption(e.what());}};
  for(int k=0;k<2;++k){addAndMakeVisible(fxSummary[k]);fxSummary[k].setTooltip("Open named FX algorithm and parameter editor");fxSummary[k].onClick=[this]{showEffects(true);};}
  for(size_t k=1;k<=3;++k)commonSliders[k].setVisible(false);
  for(int l=0;l<4;++l){
   auto& lamp=layerLamps[l];lamp.tint=PerformanceRangeView::laneColour(l);addAndMakeVisible(lamp);lamp.setButtonText(juce::String("Layer ")+juce::String("ABCD").substring(l,l+1)+" enabled");
   lamp.onClick=[this,l]{if(syncing||busy||!pf::layout(snapshot))return;try{accept(pf::change(snapshot,l,pf::Field::enabled,1-pf::value(snapshot,l,pf::Field::enabled)));}catch(const std::exception& e){update();caption(e.what());}};
   addAndMakeVisible(banks[l]);addAndMakeVisible(programs[l]);
   banks[l].onChange=[this,l]{if(syncing||!pf::layerUiEditable(snapshot,l,busy)||!pf::assignableBank(snapshot,l))return;const int id=banks[l].getSelectedId();if(id<1||id>4){update();return;}try{auto selected=pf::selectDisplayedBank(snapshot,l,id);if(selected!=snapshot)accept(std::move(selected));}catch(const std::exception& e){update();caption(e.what());}};
   programs[l].onChange=[this,l]{if(syncing||!pf::layerUiEditable(snapshot,l,busy)||!pf::assignableBank(snapshot,l))return;try{accept(pf::selectReferencedSlot(snapshot,l,programs[l].getSelectedId()-1));}catch(const std::exception& e){update();caption(e.what());}};
   for(size_t k=0;k<=enabledRow;++k)sliders[l][k].setVisible(false);
  }
  for(size_t k=0;k<fieldCount;++k)rowLabels[k].setVisible(visibleRow(k));
  update();
 }
 void setSnapshot(const pf::Bytes& b,bool isBusy,bool verified,bool isLive){if(snapshot==b&&busy==isBusy&&confirmed==verified&&live==isLive)return;if(snapshot!=b||isBusy)cancelRanges();snapshot=b;busy=isBusy;confirmed=verified;live=isLive;update();}
 void updateKeys(const std::array<bool,128>& a,const std::array<uint32_t,3>& e){keyRanges.updateKeys(a,e);}
 void setKeyAudition(std::function<void(int)> f){keyRanges.onAudition=std::move(f);}
 void notify(const juce::String& text){caption(text);}
 void paint(juce::Graphics& g)override{
  StudioLook::paintRecess(g,getLocalBounds().toFloat());
  StudioLook::paintRecess(g,commonStrip.toFloat());
  if(!showFx){
   const bool valid=pf::layout(snapshot);
   for(int l=0;l<4;++l){
    auto strip=layerStrips[l].toFloat();
    const bool enabled=valid&&pf::value(snapshot,l,pf::Field::enabled)!=0;
    StudioLook::paintRecess(g,strip);
    // The lamp indicates only the actual received/staged layer-enable bit.
    // It is not an audio or MIDI-activity meter.
    auto header=strip.withHeight(float(performanceHeaderHeight)).reduced(float(performanceHeaderInset));
    g.setColour(StudioLook::colour(theme::tabSurface));g.fillRoundedRectangle(header,3.0f);
    if(enabled){
     const auto tint=PerformanceRangeView::laneColour(l);
     g.setColour(tint.withAlpha(.13f));g.fillRoundedRectangle(header,3.f);
     g.setColour(tint);g.fillRoundedRectangle(header.removeFromBottom(float(performanceHeaderRuleHeight)),1.f);
    }

   }
   for(size_t k=1;k<fieldCount;++k){
    if(!visibleRow(k))continue;auto y=rowLabels[k].getY()-1;
    g.setColour(StudioLook::edge().withAlpha(k==3||k==6||k==8?.55f:.16f));
    g.drawHorizontalLine(y,float(rowLabels[k].getX()+3),float(layerStrips.back().getRight()-4));
   }
  }
 }
 void resized()override{
  auto r=getLocalBounds().reduced(performanceInset);auto bottom=r.removeFromBottom(32);captureButton.setVisible(false);verifyButton.setVisible(false);clearSolo.setBounds(bottom.removeFromLeft(98).reduced(2));resetMix.setBounds(bottom.removeFromLeft(100).reduced(2));status.setBounds(bottom.reduced(2));
  commonStrip=r.removeFromBottom(110).reduced(0,2);
  auto commonArea=commonStrip.reduced(5,1);
  for(size_t k=0;k<commonCount;++k){int row=int(k/5),col=int(k%5);auto cell=juce::Rectangle<int>(commonArea.getX()+col*commonArea.getWidth()/5,commonArea.getY()+row*52,commonArea.getWidth()/5,52).reduced(3,1);commonLabels[k].setBounds(cell.removeFromTop(20));if(k==1)fxRouting.setBounds(cell);else if(k==2||k==3)fxSummary[k-2].setBounds(cell);else commonSliders[k].setBounds(cell);}
  r.removeFromBottom(4);
  if(!showFx)keyRanges.setBounds(r.removeFromBottom(performanceRangeHeight).reduced(0,2));
  // Common x coordinates used for headings, lane backgrounds and every row.
  auto table=r;
  auto title=r.removeFromTop(performanceHeaderHeight);
  fxPage.setBounds(title.withWidth(performanceLabelWidth).withTrimmedTop(performanceHeaderControlTop).withHeight(performanceHeaderControlHeight).reduced(2,1));
  if(showFx){fxPanel.setBounds(r.reduced(1));repaint();return;}
  auto column=[&](juce::Rectangle<int> row,int l){
   int a=performanceColumnEdge(row.getWidth(),l),b=performanceColumnEdge(row.getWidth(),l+1);
   return juce::Rectangle<int>(row.getX()+a,row.getY(),b-a,row.getHeight());
  };
  auto names=r.removeFromTop(23);
  for(int l=0;l<4;++l){layerStrips[l]=column(table,l).reduced(2,0);auto h=column(title,l).reduced(5,0).withTrimmedTop(performanceHeaderControlTop).withHeight(performanceHeaderControlHeight);layerLamps[l].setBounds(h.removeFromLeft(26).reduced(1));findVoice[l].setBounds(h.removeFromRight(50).reduced(1));solo[l].setBounds(h.removeFromRight(30).reduced(1));mute[l].setBounds(h.removeFromRight(30).reduced(1));headings[l].setBounds(h);voiceNames[l].setBounds(column(names,l).reduced(5,1));}

  int remaining=int(fieldCount)-4;
  for(size_t k=0;k<fieldCount;++k){
   if(!visibleRow(k))continue;
   auto row=r.removeFromTop(r.getHeight()/remaining--);
   rowLabels[k].setBounds(row.withWidth(performanceLabelWidth).reduced(3,1));
   for(int l=0;l<4;++l){
    auto cell=column(row,l).reduced(7,2);
    if(k==0)banks[l].setBounds(cell);
    else if(k==1)programs[l].setBounds(cell);
    else if(k==velocityRow)velocities[l].setBounds(cell);
    else sliders[l][k].setBounds(cell);
   }
  }
  repaint();
 }
};
}
