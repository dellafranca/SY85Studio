#pragma once
#include "SlotPicker.h"
#include "Monitor.h"
#include "MidiActivity.h"
#include "Multi.h"
#include "MultiColumns.h"
#include "MultiDependencies.h"
#include "FactoryDirectory.h"
#include "StudioLook.h"
#include <juce_gui_basics/juce_gui_basics.h>
namespace sy85::ui {
class MultiPanel final:public juce::Component{
 using Field=multi::Field;
 struct Channel{
  juce::Label number;
  juce::TextButton enabled,mute{"M"},solo{"S"},play{">"},find{"Find"},patchPan{"VCE"},dry1{"1"},dry2{"2"};
  juce::ComboBox kind,bank,patch,fxSource;
  FineSlider volume,pan,shift,tune,send;
  int lastBank=-1,lastKind=-1,lastMemory=-1;
 };
 std::array<Channel,16> rows;
 std::array<juce::Rectangle<int>,16> activityRects{};
 MidiActivityHold activityHold;
 uint32_t activityMask=0;
 void showActivityMask(uint32_t next){
  const auto changed=activityMask^next;
  activityMask=next;
  for(int p=0;p<16;++p)if(changed&midiActivityBit(p+1))repaint(activityRects[p]);
 }
 juce::Label heading,status,guide,syncStatus;
 juce::TextButton clearSolo{"Clear solo"},resetMix{"Clear M/S"};
 Monitor monitor;
 bool canPlay=false;
 bool modified=false;
 juce::ComboBox song;juce::ToggleButton songMatches{"Song mode + number confirmed"};
 juce::TextButton receive{"Refresh from Synth"},apply{"Apply saved mixer"},disconnect{"Go offline"},verify{"Verify mixer"},dependencies{"Dependencies"},enterSong{"Enter SONG mode"};
 multi::Bytes snapshot;
 std::map<multi::dependencies::Slot,std::string> backupNames;
 bool updating=false;
 bool busy=false;
 static void label(juce::Label& l,const juce::String& s){
  l.setText(s,juce::dontSendNotification);l.setColour(juce::Label::textColourId,StudioLook::muted());
  l.setFont(StudioLook::panelFont(14.0f,juce::Font::bold));l.setJustificationType(juce::Justification::centredLeft);
 }
 void changed(int p,Field f,int v){if(updating||busy||!multi::valid(snapshot)||!onEdit)return;auto next=multi::change(snapshot,p,f,v);if(!next.empty()&&onEdit(snapshot,next))setSnapshot(next,busy,live,connected);else{auto old=snapshot;snapshot.clear();setSnapshot(old,busy,live,connected);}}
 bool live=false,connected=false;
 juce::String patchName(bool performance,int bank,int program)const{
  juce::String s=juce::String(std::string(1,char('A'+program/8)))+juce::String(program%8+1);
  using namespace multi::dependencies;
  const Slot slot{performance?Kind::performance:program==63?Kind::drum:Kind::voice,bank,program};
  if(auto it=backupNames.find(slot);it!=backupNames.end())return s+"  "+juce::String(it->second);
  for(const auto& x:patches::factory)if(x.performance==performance&&x.bank==bank&&x.program==program)return s+"  "+x.name+" [F]";
  return s;
 }
 void populate(Channel& c,int kind,int bank,int memory){
  if(c.lastBank==bank&&c.lastKind==kind&&c.lastMemory==memory)return;
  c.lastBank=bank;c.lastKind=kind;c.lastMemory=memory;
  c.bank.clear(juce::dontSendNotification);
  for(int i=0;i<(kind?2:4);++i)c.bank.addItem(kind?juce::String("INT ")+juce::String(i+1):juce::String(compactVoiceBankLabel(i)),i+1);
  if(memory!=0)c.bank.addItem("External "+juce::String(bank+1),9);
  c.patch.clear(juce::dontSendNotification);
  for(int i=0;i<64;++i)c.patch.addItem(memory==0?patchName(kind!=0,bank,i):juce::String(i+1),i+1);
 }
 static constexpr auto weights=multiColumnWeights;
 static juce::Rectangle<int> column(juce::Rectangle<int> area,int i){
  int total=0;for(int j=0;j<i;++j)total+=weights[j];
  const int x=area.getX()+area.getWidth()*total/100;
  return {x,area.getY(),area.getX()+area.getWidth()*(total+weights[i])/100-x,area.getHeight()};
 }
public:
 static constexpr int bodyHeight=638;
 std::function<void(bool)> onHistoryGesture;
 std::function<bool(const multi::Bytes&,const multi::Bytes&)> onEdit;
 std::function<void(int,bool)> onReceive;
 std::function<void(int,int)> onMonitor;
 std::function<void(int)> onPlay;
 void updateActivity(uint32_t notes,uint64_t now){showActivityMask(activityHold.update(notes,now));}
 void clearActivity(){activityHold.reset();showActivityMask(0);}
 void monitoring(Monitor m,bool playable,bool changed){monitor=m;canPlay=playable;modified=changed;}
 void picker(int p){
  auto before=snapshot;
  bool perf=multi::value(before,p,Field::performance)!=0;
  auto box=std::make_unique<SlotPicker>(perf,false,false,[this,perf](int b,int i){return patchName(perf,b,i);},
   [safe=juce::Component::SafePointer<MultiPanel>(this),before,p](int b,int i,bool){
    if(!safe||!safe->isShowing()||safe->busy||before!=safe->snapshot||!safe->onEdit)return false;
    auto next=multi::change(multi::change(before,p,Field::bank,b),p,Field::program,i);
    return !next.empty()&&safe->onEdit(before,next);
   },nullptr);
  juce::CallOutBox::launchAsynchronously(std::move(box),rows[p].find.getScreenBounds(),nullptr);
 }
 std::function<void()> onDisconnect,onVerify,onDependencies,onEnterSong,onConfirm;
 int selectedSong()const{return song.getSelectedId()-1;}
 bool confirmedSong()const{return songMatches.getToggleState();}
 void confirmReadback(){songMatches.setToggleState(true,juce::dontSendNotification);}
 void clearConfirmation(){songMatches.setToggleState(false,juce::dontSendNotification);}
 void selectSong(int index){song.setSelectedId(index+1,juce::dontSendNotification);clearConfirmation();}
 MultiPanel(){
  label(syncStatus,"");addAndMakeVisible(syncStatus);label(guide,"");addAndMakeVisible(guide);addAndMakeVisible(clearSolo);addAndMakeVisible(resetMix);
  clearSolo.onClick=[this]{if(onMonitor)onMonitor(0,2);};
  resetMix.onClick=[this]{if(onMonitor)onMonitor(0,3);};
  label(heading,"MULTI MIXER");heading.setFont(StudioLook::panelFont(21.0f,juce::Font::bold));heading.setColour(juce::Label::textColourId,StudioLook::ink());
  label(status,"Select SONG on the SY85, then receive that Song number.");
  for(auto* c:std::initializer_list<juce::Component*>{&heading,&status,&song,&songMatches,&receive,&apply,&disconnect,&verify,&dependencies,&enterSong})addAndMakeVisible(c);
  for(int i=1;i<=10;++i)song.addItem("Song "+juce::String(i),i);selectSong(0);
  song.onChange=[this]{clearConfirmation();if(onDisconnect)onDisconnect();};
  songMatches.setTooltip("Confirm the physical SY85 LCD is in Song mode with the displayed Song number. Reading a dump does not select a Song.");
  enterSong.setTooltip("Press the SY85 SONG key remotely. Save unsaved hardware edits first. Does not select a number or write any Song data.");
  enterSong.onClick=[this]{if(onEnterSong)onEnterSong();};
  songMatches.onClick=[this]{if(confirmedSong()){if(onConfirm)onConfirm();}else if(onDisconnect)onDisconnect();};
  receive.onClick=[this]{if(onReceive)onReceive(selectedSong(),false);};
  apply.onClick=[this]{if(onReceive)onReceive(selectedSong(),true);};
  disconnect.onClick=[this]{if(onDisconnect)onDisconnect();};
  verify.onClick=[this]{if(onVerify)onVerify();};
  verify.setTooltip("Read the selected Song and compare mixer values with the local snapshot. Never sends mixer changes.");
  dependencies.onClick=[this]{if(onDependencies)onDependencies();};
  dependencies.setTooltip("Manage a user-supplied addressed patch backup and export a dependency report. No MIDI transmitted.");
  for(int p=0;p<16;++p){
   auto& c=rows[p];label(c.number,juce::String(p+1));c.number.setFont(StudioLook::numberFont(16.f));c.number.setJustificationType(juce::Justification::centred);c.number.setTooltip("MIDI note-on activity observed by Studio (not audio level).");
   c.enabled.setClickingTogglesState(true);c.enabled.setButtonText("OFF");c.enabled.getProperties().set("sy85PanelKey",true);
   c.kind.addItem("Voice",1);c.kind.addItem("Perf",2);c.fxSource.addItem("Multi",1);c.fxSource.addItem("Patch",2);
   for(auto* x:std::initializer_list<juce::Component*>{&c.number,&c.enabled,&c.kind,&c.bank,&c.patch,&c.volume,&c.pan,&c.shift,&c.tune,&c.fxSource,&c.send})addAndMakeVisible(x);
   for(auto* b:{&c.mute,&c.solo,&c.play,&c.find,&c.patchPan,&c.dry1,&c.dry2})addAndMakeVisible(b);
   c.mute.onClick=[this,p]{if(onMonitor)onMonitor(p,0);};c.solo.onClick=[this,p]{if(onMonitor)onMonitor(p,1);};
   c.play.onClick=[this,p]{if(onPlay)onPlay(p);};c.find.onClick=[this,p]{picker(p);};
   c.mute.setTooltip("Temporary mute");c.solo.setTooltip("Solo one or more channels");
   c.play.setTooltip("Play a short note on MIDI channel "+juce::String(p+1)+" (hardware audition)");
   c.find.setTooltip("Search all internal banks");
   c.enabled.onClick=[this,p]{changed(p,Field::enabled,rows[p].enabled.getToggleState());};
   c.kind.onChange=[this,p]{changed(p,Field::performance,rows[p].kind.getSelectedId()==2);};
   c.bank.onChange=[this,p]{int i=rows[p].bank.getSelectedId();if(i>=1&&i<=4)changed(p,Field::bank,i-1);};
   c.dry1.setClickingTogglesState(true);c.dry2.setClickingTogglesState(true);
   c.dry1.setTooltip("Dry1 output switch | Multi FX only");c.dry2.setTooltip("Dry2 output switch | Multi FX only");
   c.dry1.onClick=[this,p]{changed(p,Field::dry1,rows[p].dry1.getToggleState());};
   c.dry2.onClick=[this,p]{changed(p,Field::dry2,rows[p].dry2.getToggleState());};
   c.fxSource.onChange=[this,p]{changed(p,Field::sendSource,rows[p].fxSource.getSelectedId()==2);};
   c.patch.onChange=[this,p]{int i=rows[p].patch.getSelectedId();if(i>0)changed(p,Field::program,i-1);};
   auto slider=[&](juce::Slider& s,Field f,int lo,int hi){
    s.setRange(lo,hi,1);s.setSliderStyle(juce::Slider::LinearHorizontal);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,22);
    s.onDragStart=[this]{if(onHistoryGesture)onHistoryGesture(true);};s.onDragEnd=[this]{if(onHistoryGesture)onHistoryGesture(false);};
    s.onValueChange=[this,p,f,&s]{changed(p,f,int(s.getValue()));};
   };
   slider(c.volume,Field::volume,0,127);slider(c.pan,Field::pan,-31,31);
   c.pan.setTextBoxStyle(juce::Slider::TextBoxRight,false,28,22);
   c.pan.setDoubleClickReturnValue(true,0);
   c.pan.textFromValueFunction=[](double v){return v==0?juce::String("C"):juce::String(v<0?"L":"R")+juce::String(std::abs(int(v)));};
   c.pan.valueFromTextFunction=[](const juce::String& s){auto t=s.trim().toUpperCase();if(t=="C")return 0.0;if(t.startsWith("L"))return -double(t.substring(1).getIntValue());if(t.startsWith("R"))return double(t.substring(1).getIntValue());return double(t.getIntValue());};
   c.patchPan.setTooltip("Inherit Voice/Performance pan. Off: explicit Multi pan (-31 to +31).");
   c.patchPan.onClick=[this,p]{if(multi::valid(snapshot))changed(p,Field::pan,multi::value(snapshot,p,Field::pan)==32?std::max(-31,(multi::wire(snapshot,p,5)&63)-32):32);};
   slider(c.shift,Field::shift,-63,63);slider(c.tune,Field::tune,-63,63);slider(c.send,Field::send,0,127);
   c.pan.setTooltip("Multi pan, or VCE to inherit patch pan. Stereo effects can affect audible panning. Verify mixer, then Copy Multi pan report for raw comparison.");c.send.setTooltip("FX send level (0–127). Hold Shift before dragging for fine adjustment, or type a value. Available when the part uses Multi FX send.");
   c.patch.setTooltip("[B] = embedded backup candidate; [F] = factory reference. Neither proves actual hardware contents.");
  }
  setSnapshot({},false,false,false);
 }
 void setBackup(std::span<const uint8_t> backup){
  backupNames.clear();
  if(auto idx=multi::dependencies::index(backup))
   for(const auto& [slot,records]:idx->records)
    backupNames[slot]=records.size()==1?multi::dependencies::patchName(records.front())+" [B]":"[conflicting backups]";
  for(auto& c:rows)c.lastBank=c.lastKind=c.lastMemory=-1;
 }
 bool canGoOffline()const{return disconnect.isEnabled();}
 bool canConfirmMatchingSong()const{return songMatches.isEnabled()&&!confirmedSong()&&selectedSong()>=0;}
 void addRecoveryActions(juce::PopupMenu& menu,bool onlyAvailable=false,bool graphContext=false) const {
  auto add=[&](int id,const juce::String& text,bool ready){if(ready||!onlyAvailable)menu.addItem(id,text,ready);};
  if(!graphContext){
   add(20,"Confirm matching Song on physical synth",canConfirmMatchingSong());
   add(21,receive.getButtonText(),receive.isEnabled());
  }
  add(22,apply.getButtonText(),apply.isEnabled());
  add(23,disconnect.getButtonText(),disconnect.isEnabled());
  add(24,verify.getButtonText(),verify.isEnabled());
  if(!graphContext)add(25,dependencies.getButtonText(),dependencies.isEnabled());
  add(26,enterSong.getButtonText(),enterSong.isEnabled());
 }
 void recoveryAction(int id){
  if(id==20&&songMatches.isEnabled()&&!confirmedSong()){confirmReadback();if(onConfirm)onConfirm();return;}
  auto* b=id==21?&receive:id==22?&apply:id==23?&disconnect:id==24?&verify:id==25?&dependencies:id==26?&enterSong:nullptr;
  if(b&&b->isEnabled()&&b->onClick)b->onClick();
 }
 void notify(const juce::String& s){status.setText(s,juce::dontSendNotification);status.setTooltip(s);}
 void setSnapshot(const multi::Bytes& b,bool working,bool armed,bool ready){
  busy=working;live=armed;connected=ready;const bool valid=multi::valid(b);
  const bool different=b!=snapshot; snapshot=b;
  juce::ScopedValueSetter<bool> guard(updating,true);
  auto state=monitor.active()?"Temporary levels | Edits and M/S retained":working?"Reading Song...":!ready?"Offline | Check MIDI input and output":!confirmedSong()?"Click Song in browser | Select matching number on synth | Confirm to go live":armed?"Live | Keep matching Song on synth | CH=MIDI  M=mute  S=solo  >=play":"Offline   |   Receive replaces local data. Apply reads first, then sends mixer changes.";
  syncStatus.setText(juce::String(working?"Synchronising":armed?"Synchronised":ready?"Offline mixer":"MIDI offline")+(modified?" | Modified":""),juce::dontSendNotification);
  syncStatus.setColour(juce::Label::textColourId,armed?StudioLook::ready():StudioLook::accent());
  guide.setText(juce::String(state)+(modified?"    |    Modified since read":""),juce::dontSendNotification);
  guide.setColour(juce::Label::textColourId,armed?StudioLook::ready():StudioLook::accent());
  clearSolo.setEnabled(monitor.solo!=0);resetMix.setEnabled(monitor.active());
  receive.setEnabled(!monitor.active()&&ready&&!working&&confirmedSong());apply.setEnabled(!monitor.active()&&ready&&!working&&confirmedSong()&&valid&&b[31]==selectedSong());
  verify.setEnabled(!monitor.active()&&ready&&!working&&confirmedSong()&&valid&&b[31]==selectedSong());dependencies.setEnabled(!working);
  enterSong.setEnabled(ready&&!working&&!armed&&!monitor.active()&&!confirmedSong());
  disconnect.setEnabled(armed||working||confirmedSong());song.setEnabled(!monitor.active()&&!working);songMatches.setEnabled(!monitor.active()&&!working&&(ready||confirmedSong()));
  for(int p=0;p<16;++p){auto& c=rows[p];bool editable=valid&&!working;
   bool audible=armed&&valid&&!working&&multi::value(b,p,Field::enabled);
   c.mute.setEnabled(audible);c.solo.setEnabled(audible);c.play.setEnabled(audible&&canPlay&&!monitor.silent(p));
   c.find.setEnabled(editable&&multi::isInternal(b,p));
   c.mute.setToggleState((monitor.mute>>p)&1,juce::dontSendNotification);
   c.solo.setToggleState((monitor.solo>>p)&1,juce::dontSendNotification);
   c.number.setColour(juce::Label::textColourId,monitor.silent(p)?StudioLook::muted():StudioLook::ink());
   for(auto* x:std::initializer_list<juce::Component*>{&c.enabled,&c.volume,&c.pan,&c.shift,&c.tune,&c.fxSource})x->setEnabled(editable);
   c.send.setEnabled(editable&&!multi::value(b,p,Field::sendSource));
   c.dry1.setEnabled(editable&&!multi::value(b,p,Field::sendSource));c.dry2.setEnabled(editable&&!multi::value(b,p,Field::sendSource));
   c.dry1.setToggleState(valid&&multi::value(b,p,Field::dry1),juce::dontSendNotification);c.dry2.setToggleState(valid&&multi::value(b,p,Field::dry2),juce::dontSendNotification);
   if(valid)c.fxSource.setTooltip(juce::String(multi::routeDescription(multi::wire(b,p,0),multi::wire(b,p,6)))+" | FX stages and individual outs are read-only.");
   c.patchPan.setEnabled(editable);
   c.patchPan.setToggleState(valid&&multi::value(b,p,Field::pan)==32,juce::dontSendNotification);
   c.pan.setEnabled(editable&&multi::value(b,p,Field::pan)!=32);
   if(valid&&!c.pan.isMouseButtonDown())c.pan.setValue(std::max(-31,(multi::wire(b,p,5)&63)-32),juce::dontSendNotification);
   c.shift.setEnabled(editable&&!multi::drum(b,p));c.tune.setEnabled(editable&&!multi::drum(b,p));
   for(auto* x:{&c.kind,&c.patch})x->setEnabled(editable&&multi::isInternal(b,p));
   c.bank.setEnabled(editable&&multi::isInternal(b,p));
   if(!valid){if(different){c.lastBank=c.lastKind=c.lastMemory=-1;c.patch.clear(juce::dontSendNotification);c.bank.clear(juce::dontSendNotification);c.kind.setSelectedId(0,juce::dontSendNotification);c.fxSource.setSelectedId(0,juce::dontSendNotification);c.enabled.setToggleState(false,juce::dontSendNotification);c.enabled.setButtonText("—");}continue;}
   if(!different&&c.lastBank!=-1){auto set=[&](juce::Slider& s,Field f){if(!s.isMouseButtonDown())s.setValue(multi::value(b,p,f),juce::dontSendNotification);};set(c.volume,Field::volume);set(c.shift,Field::shift);set(c.tune,Field::tune);set(c.send,Field::send);continue;}
   const auto v=[&](Field f){return multi::value(b,p,f);};
   const int kind=v(Field::performance),bank=v(Field::bank),memory=(multi::wire(b,p,0)&12)>>2;
   populate(c,kind,bank,memory);c.kind.setSelectedId(kind+1,juce::dontSendNotification);c.bank.setSelectedId(memory?9:bank+1,juce::dontSendNotification);
   c.patch.setSelectedId(v(Field::program)+1,juce::dontSendNotification);c.fxSource.setSelectedId(v(Field::sendSource)+1,juce::dontSendNotification);
   c.enabled.setToggleState(v(Field::enabled),juce::dontSendNotification);c.enabled.setButtonText(v(Field::enabled)?"ON":"OFF");
   auto set=[&](juce::Slider& s,Field f){if(!s.isMouseButtonDown())s.setValue(v(f),juce::dontSendNotification);};
   set(c.volume,Field::volume);set(c.shift,Field::shift);set(c.tune,Field::tune);set(c.send,Field::send);
  }
  if(different)repaint();
 }
 void resized()override{
  auto r=getLocalBounds().reduced(8);
  auto top=r.removeFromTop(36);heading.setBounds(top.removeFromLeft(195));
  for(auto* c:std::initializer_list<juce::Component*>{&song,&songMatches,&receive,&apply,&disconnect,&verify,&dependencies,&enterSong,&guide})c->setVisible(false);
  syncStatus.setBounds(top.removeFromLeft(205));auto strip=top;
  clearSolo.setBounds(strip.removeFromRight(96).reduced(1));resetMix.setBounds(strip.removeFromRight(100).reduced(1));status.setBounds(strip);r.removeFromTop(27);
  for(int p=0;p<16;++p){auto row=r.removeFromTop(34);auto& c=rows[p];
   std::array<juce::Component*,15> controls{&c.number,&c.enabled,&c.mute,&c.solo,&c.play,&c.kind,&c.bank,&c.patch,&c.volume,&c.pan,&c.shift,&c.tune,&c.fxSource,&c.dry1,&c.send};
   for(int i=0;i<15;++i){auto cell=column(row,i).reduced(1,3);if(i==0){auto lamp=cell.removeFromRight(8);activityRects[p]={lamp.getCentreX()-3,lamp.getCentreY()-3,6,6};}if(i==7)c.find.setBounds(cell.removeFromRight(46));if(i==9)c.patchPan.setBounds(cell.removeFromRight(31).reduced(1,0));if(i==13)c.dry2.setBounds(cell.removeFromRight(cell.getWidth()/2).reduced(1,0));controls[i]->setBounds(cell);}
  }
 }
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().reduced(8);r.removeFromTop(36);
  auto header=r.removeFromTop(27);g.setColour(StudioLook::muted());g.setFont(StudioLook::panelFont(13.f,juce::Font::bold));
  const char* labels[]={"CH","ON","M","S",">","TYPE","BANK","PATCH","VOLUME","PAN","SHIFT","TUNE","FX SRC","DRY 1/2","SEND"};
  for(int i=0;i<15;++i)g.drawText(labels[i],column(header,i),juce::Justification::centred);
  for(int p=0;p<16;++p){
   auto line=r.removeFromTop(34);g.setColour(juce::Colour(p%2?0xff282d2e:0xff303536));g.fillRoundedRectangle(line.toFloat().reduced(1.f,1.f),3.f);
   const auto lamp=activityRects[p].toFloat().reduced(.5f);
   g.setColour((activityMask&midiActivityBit(p+1))?StudioLook::ready():StudioLook::bg());g.fillEllipse(lamp);
   g.setColour(StudioLook::edge());g.drawEllipse(lamp,.8f);
  }
 }
};
}
