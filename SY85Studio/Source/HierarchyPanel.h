#pragma once
#include "StudioLook.h"
#include "StudioCore/HierarchyView.h"

// Read-only snapshot workspace shared by standalone and VST3. The navigator
// owns the graph; neither the panel nor its callbacks have a Processor, MIDI
// connection or writable patch state.
class HierarchyPanel final : public juce::Component {
 using Focus=sy85::studio::Focus;
 sy85::studio::HierarchyView view;
 juce::TextButton root, instrument, sound, waveform, sample;
 std::array<juce::TextButton,16> tracks;
 std::array<juce::TextButton,4> layers;
 juce::Label trackLegend;
 juce::ComboBox zones;
 juce::TextEditor inspector;
 static void style(juce::TextButton& b){
  b.getProperties().set("sy85KeyKind",4);
  b.setWantsKeyboardFocus(true);
 }
 static void show(juce::TextButton& b,const std::string& label,const std::string& details,bool selected,bool enabled){
  b.setButtonText(juce::String(label));b.setTooltip(juce::String(details));
  b.setToggleState(selected,juce::dontSendNotification);b.setEnabled(enabled);
 }
 template<size_t N> static void row(std::array<juce::TextButton,N>& buttons,juce::Rectangle<int> r){
  for(size_t i=0;i<N;++i)buttons[i].setBounds(r.removeFromLeft(r.getWidth()/int(N-i)).reduced(1,0));
 }
 void focus(Focus f){view.focus(f);refresh();}
 void refresh(){
  const auto b=view.branch();const auto pick=view.selection();
  show(root,view.caption(b.root,"No selected asset"),view.caption(b.root),pick.focus==Focus::root||(b.root==b.instrument&&pick.focus==Focus::instrument),b.root!=0);
  const auto* a=view.tracks();trackLegend.setVisible(a!=nullptr);
  for(int i=0;i<int(tracks.size());++i){
   tracks[i].setVisible(a!=nullptr);
   if(a)show(tracks[i],std::to_string(i+1)+(a->tracks[i].enabled?"+":"-"),view.trackText(i),pick.track==i,true);
  }
  show(instrument,view.caption(b.instrument,"Instrument | unassigned"),view.caption(b.instrument),pick.focus==Focus::instrument,b.instrument!=0);
  instrument.setVisible(a!=nullptr);
  const auto* inst=view.layers();
  for(int i=0;i<int(layers.size());++i){
   std::string label(1,char('A'+i));
   if(inst)label+=std::string(inst->layers[i].enabled?" ON | ":" OFF | ")+view.name(inst->layers[i].sound);
   else label+=" | unavailable";
   show(layers[i],label,view.layerText(i),inst&&pick.layer==i,inst!=nullptr);
  }
  show(sound,view.caption(b.sound,"Sound | unavailable"),view.caption(b.sound),pick.focus==Focus::sound,b.layer.has_value());
  show(waveform,view.caption(b.waveform,"Waveform | unavailable"),view.caption(b.waveform),pick.focus==Focus::waveform,b.sound!=0);
  show(sample,view.caption(b.sample,"Sample | unavailable"),view.caption(b.sample),pick.focus==Focus::sample,b.zone.has_value());
  zones.clear(juce::dontSendNotification);
  const auto* w=view.zones();
  if(w)for(int i=0;i<int(w->zones.size());++i)zones.addItem(juce::String(view.zoneText(i)),i+1);
  zones.setEnabled(w&&!w->zones.empty());
  zones.setTextWhenNothingSelected("No mapped sample zones");
  if(pick.zone>=0)zones.setSelectedId(pick.zone+1,juce::dontSendNotification);
  inspector.setText(juce::String(view.inspectorText()),false);
  repaint();
 }
 static void vertical(juce::Graphics& g,const juce::Component& a,const juce::Component& b){
  const auto x=a.getBounds().getCentreX(),y=a.getBottom(),endX=b.getBounds().getCentreX(),endY=b.getY();
  if(endY<=y)return;
  const float centre=(float(y)+float(endY))*.5f;
  juce::Path p;p.startNewSubPath(float(x),float(y));p.lineTo(float(x),centre);p.lineTo(float(endX),centre);p.lineTo(float(endX),float(endY));
  g.strokePath(p,juce::PathStrokeType(1.5f));
 }
 static void horizontal(juce::Graphics& g,const juce::Component& a,const juce::Component& b){
  g.drawLine(float(a.getRight()),float(a.getBounds().getCentreY()),float(b.getX()),float(b.getBounds().getCentreY()),1.5f);
 }
public:
 explicit HierarchyPanel(sy85::studio::Project project,sy85::studio::HierarchySelection selection={}):view(std::move(project),selection){
  for(auto* button:{&root,&instrument,&sound,&waveform,&sample}){
   style(*button);addAndMakeVisible(*button);
  }
  root.onClick=[this]{focus(Focus::root);};instrument.onClick=[this]{focus(Focus::instrument);};
  sound.onClick=[this]{focus(Focus::sound);};waveform.onClick=[this]{focus(Focus::waveform);};sample.onClick=[this]{focus(Focus::sample);};
  trackLegend.setText("Tracks | + enabled, - disabled | select any channel",juce::dontSendNotification);
  trackLegend.setColour(juce::Label::textColourId,StudioLook::ink());
  addAndMakeVisible(trackLegend);
  for(int i=0;i<int(tracks.size());++i){
   auto& t=tracks[i];style(t);addAndMakeVisible(t);
   t.onClick=[this,i]{if(view.selectTrack(i))refresh();};
  }
  for(int i=0;i<int(layers.size());++i){
   auto& l=layers[i];style(l);addAndMakeVisible(l);
   l.onClick=[this,i]{if(view.selectLayer(i))refresh();};
  }
  zones.onChange=[this]{if(view.selectZone(zones.getSelectedId()-1))refresh();};
  addAndMakeVisible(zones);
  inspector.setMultiLine(true,true);inspector.setReadOnly(true);
  inspector.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
  inspector.setColour(juce::TextEditor::textColourId,StudioLook::ink());
  addAndMakeVisible(inspector);refresh();
 }
 sy85::studio::HierarchySelection selection()const{return view.selection();}
 sy85::studio::Kind rootKind()const{
  if(auto* n=view.node(view.branch().root))return n->kind();
  return sy85::studio::Kind::instrument;
 }
 juce::String report()const{return juce::String(view.inspectorText());}
 void paint(juce::Graphics& g)override{
  g.setColour(StudioLook::accent().withAlpha(.85f));
  const auto b=view.branch();const auto s=view.selection();
  if(view.tracks()&&s.track>=0&&b.instrument)vertical(g,tracks[s.track],instrument);
  if(b.layer&&s.layer>=0)vertical(g,view.tracks()?instrument:root,layers[s.layer]);
  if(b.sound&&s.layer>=0)vertical(g,layers[s.layer],sound);
  if(b.waveform)horizontal(g,sound,waveform);
  if(b.sample)horizontal(g,waveform,sample);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(2);
  const auto top=[&](int h){auto result=r.removeFromTop(h);r.removeFromTop(8);return result;};
  root.setBounds(top(30));
  if(view.tracks()){
   trackLegend.setBounds(r.removeFromTop(22));row(tracks,top(32));
  }
  // A Voice/Performance root is already the Instrument, not a fabricated track.
  if(view.tracks())instrument.setBounds(top(32));
  row(layers,top(34));
  auto resources=top(34);
  constexpr int gap=12;
  const int third=std::max(0,(resources.getWidth()-2*gap)/3);
  sound.setBounds(resources.removeFromLeft(third));resources.removeFromLeft(gap);
  waveform.setBounds(resources.removeFromLeft(third));resources.removeFromLeft(gap);
  sample.setBounds(resources);
  zones.setBounds(top(28));inspector.setBounds(r);
 }
};
