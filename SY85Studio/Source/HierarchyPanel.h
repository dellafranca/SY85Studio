#pragma once
#include "StudioLook.h"
#include "StudioCore/HierarchyView.h"
#include "StudioCore/GraphDraft.h"
#include <functional>

// Local snapshot and draft workspace. No Processor, MIDI or writable native patch state.
class HierarchyPanel final : public juce::Component {
 using Focus=sy85::studio::Focus;
 using Id=sy85::studio::Id;
 using Kind=sy85::studio::Kind;
 using Project=sy85::studio::Project;
 std::optional<sy85::studio::GraphDraft> draft;
 sy85::library::Collection librarySnapshot;
 std::optional<Project> source;
 std::optional<sy85::studio::HierarchySelection> sourceSelection;
 std::unique_ptr<juce::FileChooser> fileChooser;
 bool fileBusy=false,confirmDiscard=false;
 juce::TextButton edit{"Edit local draft"}, open{"Open draft"}, save{"Save draft"}, discard{"Discard draft"}, undo{"Undo"}, redo{"Redo"};
 juce::TextButton assign{"Assign"}, detach{"Independent copy"}, enable{"Enable"}, importLibrary{"Import bank"}, importSyx{"Import SYX"};
 juce::TextEditor searchAssets;
 juce::ComboBox targets;
 juce::Label draftStatus;
 std::vector<Id> targetIds;
 bool trackChosen()const{return view.selection().focus==Focus::instrument&&view.branch().track.has_value();}
 bool layerChosen()const{return view.selection().focus==Focus::sound&&view.branch().layer.has_value();}
 void startDraft(Project p){
  if(draft||fileBusy)return;
  source=view.project();sourceSelection=view.selection();
  draft.emplace(std::move(p));
  searchAssets.setText({},false);
  view=sy85::studio::HierarchyView(draft->project(),source->active==draft->project().active?*sourceSelection:sy85::studio::HierarchySelection{});
  refresh();resized();changed();
 }
 void changed(){if(onDraftChanged)onDraftChanged(view.project(),draft.has_value());}
 void finishEdit(bool success){
  if(success){auto selected=view.selection();view=sy85::studio::HierarchyView(draft->project(),selected);}
  refresh();if(success){resized();changed();}
 }
 void editAction(int action){
  if(!draft||fileBusy)return;
  const auto p=view.selection();const auto b=view.branch();const auto gen=draft->generation();
  const int choice=targets.getSelectedId()-1;
  const auto target=choice>=0&&size_t(choice)<targetIds.size()?targetIds[size_t(choice)]:Id(0);
  if(action==0&&(choice<0||size_t(choice)>=targetIds.size()))return;
  bool success=false;
  if(trackChosen()){
   if(action==0)success=draft->assignTrack(size_t(p.track),target,gen);
   else if(action==1)success=draft->detachInstrument(size_t(p.track),gen);
   else success=draft->enableTrack(size_t(p.track),!b.track->enabled,gen);
  }else if(layerChosen()){
   if(action==0)success=draft->assignLayer(b.instrument,size_t(p.layer),target,gen);
   else if(action==1)success=draft->detachSound(b.instrument,size_t(p.layer),gen);
   else success=draft->enableLayer(b.instrument,size_t(p.layer),!b.layer->enabled,gen);
  }else return;
  finishEdit(success);
 }
 void saveDraft(){
  if(!draft||fileBusy)return;
  auto bytes=sy85::studio::project::encode(draft->project());
  if(!bytes){draftStatus.setText("Could not encode draft.",juce::dontSendNotification);return;}
  fileBusy=true;refresh();
  fileChooser=std::make_unique<juce::FileChooser>("Save offline graph draft",juce::File{},"*.sy85graph");
  fileChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,
   [safe=juce::Component::SafePointer<HierarchyPanel>(this),bytes=std::move(*bytes)](const juce::FileChooser& fc){
    if(!safe)return;
    auto f=fc.getResult();safe->fileBusy=false;safe->refresh();
    if(f==juce::File{})return;
    if(!f.hasFileExtension("sy85graph")){safe->draftStatus.setText("Use the .sy85graph extension. Nothing saved.",juce::dontSendNotification);return;}
    juce::TemporaryFile temporary(f);
    const bool ok=temporary.getFile().replaceWithData(bytes.data(),bytes.size())&&temporary.overwriteTargetFileWithTemporary();
    safe->draftStatus.setText(ok?"Draft saved: "+f.getFileName():"Draft save failed.",juce::dontSendNotification);
   });
 }
 void openDraft(){
  if(draft||fileBusy)return;
  fileBusy=true;refresh();
  fileChooser=std::make_unique<juce::FileChooser>("Open offline graph draft",juce::File{},"*.sy85graph");
  fileChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
   [safe=juce::Component::SafePointer<HierarchyPanel>(this)](const juce::FileChooser& fc){
    if(!safe)return;
    const auto f=fc.getResult();safe->fileBusy=false;safe->refresh();
    if(f==juce::File{})return;
    juce::MemoryBlock data;
    auto stream=f.createInputStream();
    if(!f.hasFileExtension("sy85graph")||!stream||f.getSize()<=0||f.getSize()>juce::int64(sy85::studio::project::maxFile)||
       stream->readIntoMemoryBlock(data,sy85::studio::project::maxFile+1)>sy85::studio::project::maxFile||data.getSize()>sy85::studio::project::maxFile){
     safe->draftStatus.setText("Invalid or oversized .sy85graph file.",juce::dontSendNotification);return;
    }
    auto p=sy85::studio::project::decode({static_cast<const uint8_t*>(data.getData()),data.getSize()});
    if(!p||!p->active){safe->draftStatus.setText("Invalid graph or no selected asset.",juce::dontSendNotification);return;}
    safe->startDraft(std::move(*p));
   });
 }
 void chooseLibraryBank(){
  if(!draft||fileBusy)return;
  juce::PopupMenu menu;
  menu.addSectionHeader("Import local Librarian bank into draft");
  const auto& banks=librarySnapshot.banks();
  for(size_t i=0;i<banks.size();++i){
   const auto& bank=banks[i];
   menu.addItem(int(i+1),juce::String(bank.name+" ("+std::to_string(bank.entries.size())+" records)"),!bank.entries.empty());
  }
  fileBusy=true;refresh();
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&importLibrary),
   [safe=juce::Component::SafePointer<HierarchyPanel>(this)](int id){
    if(!safe)return;
    safe->fileBusy=false;
    const auto& current=safe->librarySnapshot.banks();
    if(id>0&&size_t(id)<=current.size()&&safe->draft){
     safe->searchAssets.setText({},false);
     safe->finishEdit(safe->draft->importBank(current[size_t(id)-1],safe->draft->generation()));
    }else safe->refresh();
   });
 }
 void chooseSyx(){
  if(!draft||fileBusy)return;
  fileBusy=true;refresh();
  fileChooser=std::make_unique<juce::FileChooser>("Import user-owned SYX bank into offline draft",juce::File{},"*.syx");
  fileChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
   [safe=juce::Component::SafePointer<HierarchyPanel>(this)](const juce::FileChooser& fc){
    if(!safe)return;
    auto f=fc.getResult();safe->fileBusy=false;safe->refresh();
    if(f==juce::File{}||!safe->draft)return;
    try{
     juce::MemoryBlock data;auto stream=f.createInputStream();
     if(!f.hasFileExtension("syx")||!stream||f.getSize()<=0||f.getSize()>juce::int64(sy85::library::maxBytes)||
        stream->readIntoMemoryBlock(data,sy85::library::maxBytes+1)>sy85::library::maxBytes||data.getSize()>sy85::library::maxBytes)
      throw std::runtime_error("Invalid or oversized SYX file");
     auto entries=sy85::library::parseBank({static_cast<const uint8_t*>(data.getData()),data.getSize()});
     // The file name is a provenance label, not a path or hardware identity.
     auto name=f.getFileNameWithoutExtension().toStdString();
     if(name.size()>sy85::library::maxName)throw std::runtime_error("File name too long; rename the bank");
     sy85::library::Bank bank{std::move(name),std::move(entries)};
     safe->searchAssets.setText({},false);
     safe->finishEdit(safe->draft->importBank(bank,safe->draft->generation()));
    }catch(const std::exception& e){
     safe->draftStatus.setText("Import failed: "+juce::String(e.what()),juce::dontSendNotification);
     safe->draftStatus.setTooltip(safe->draftStatus.getText());
    }
   });
 }
 void discardDraft(){
  if(!draft||fileBusy)return;
  if(!confirmDiscard){
   confirmDiscard=true;discard.setButtonText("Confirm discard");
   draftStatus.setText("Discard all draft edits? Save first, or click Confirm discard.",juce::dontSendNotification);return;
  }
  view=sy85::studio::HierarchyView(std::move(*source),*sourceSelection);
  draft.reset();source.reset();sourceSelection.reset();refresh();resized();changed();
 }
 void refreshTargets(){
  const auto branch=view.branch();
  bool track=trackChosen(),layer=layerChosen();
  bool shared=layer&&view.project().graph.usedBy(branch.instrument).size()>1;
  bool editable=draft&&!fileBusy&&(track||layer)&&!shared;
  targets.clear(juce::dontSendNotification);targetIds.clear();
  targets.setTooltip("Select a matching project asset, then Assign. No hardware access.");
  targets.setTextWhenNothingSelected(track?"Choose Instrument":layer?"Choose Sound":"Select a track or layer above");
  if(draft&&(track||layer)){
   auto kind=track?Kind::instrument:Kind::sound;
   auto current=track?branch.instrument:branch.sound;
   auto query=searchAssets.getText().toStdString();
   auto matches=sy85::studio::searchLibraryAssets(view.project().graph,kind,query);
   int selected=0;
   if(query.empty()){
    targetIds.push_back(0);targets.addItem("Unassigned (disabled only)",1);
    if(!current)selected=1;
   }
   for(auto id:matches){
    const auto& n=*view.node(id);targetIds.push_back(id);
    auto label="#"+std::to_string(id)+" | "+n.name+(n.origin.unresolved?" [incomplete]":"");
    if(n.origin.locator.starts_with("Library bank: "))label+=" | "+n.origin.locator;
    targets.addItem(juce::String(label),int(targetIds.size()));
    if(id==current)selected=int(targetIds.size());
   }
   targets.setSelectedId(selected,juce::dontSendNotification);
   targets.setTextWhenNothingSelected(juce::String(std::to_string(matches.size())+" "+(track?"Instruments":"Sounds")+" - choose assignment"));
  }
  searchAssets.setEnabled(editable);targets.setEnabled(editable&&!targetIds.empty());assign.setEnabled(editable&&targets.getSelectedId()>0);
 }
 void refreshDraft(){
  const bool editing=draft.has_value();
  confirmDiscard=false;discard.setButtonText("Discard draft");
  edit.setVisible(!editing);open.setVisible(!editing);
  for(auto* b:{&save,&discard,&undo,&redo,&importLibrary,&importSyx})b->setVisible(editing);
  importLibrary.setEnabled(!fileBusy&&librarySnapshot.entryCount()>0);importSyx.setEnabled(!fileBusy);
  edit.setEnabled(!fileBusy&&view.branch().root!=0);open.setEnabled(!fileBusy);
  save.setEnabled(!fileBusy);discard.setEnabled(!fileBusy);
  undo.setEnabled(editing&&!fileBusy&&draft->canUndo());redo.setEnabled(editing&&!fileBusy&&draft->canRedo());
  for(auto* b:{&assign,&detach,&enable})b->setVisible(editing);
  targets.setVisible(editing);searchAssets.setVisible(editing);
  auto branch=view.branch();auto pick=view.selection();
  bool track=trackChosen(),layer=layerChosen();
  bool shared=layer&&view.project().graph.usedBy(branch.instrument).size()>1;
  bool editable=editing&&!fileBusy&&(track||layer)&&!shared;
  refreshTargets();
  detach.setEnabled(editable&&(track?branch.instrument!=0:branch.sound!=0));
  const bool on=track?branch.track->enabled:layer?branch.layer->enabled:false;
  enable.setButtonText(on?"Disable":"Enable");enable.setEnabled(editable);
  if(editing){
   auto where=track?"Track "+std::to_string(pick.track+1):layer?"Layer "+std::string(1,char('A'+pick.layer)):"Select a track or layer";
   draftStatus.setText(juce::String(where+" | "+(shared?"Shared Instrument: select track, then Independent copy.":"Last action: "+draft->message())),juce::dontSendNotification);
  }else draftStatus.setText("Snapshot only. Start or open a local draft to change assignments.",juce::dontSendNotification);
  draftStatus.setTooltip(draftStatus.getText());
 }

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
  inspector.setText(report(),false);
  refreshDraft();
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
 std::function<void(const Project&,bool)> onDraftChanged;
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
  addAndMakeVisible(inspector);
  for(auto* b:{&edit,&open,&save,&discard,&undo,&redo,&assign,&detach,&enable,&importLibrary,&importSyx}){style(*b);addAndMakeVisible(*b);}
  addAndMakeVisible(targets);addAndMakeVisible(draftStatus);addAndMakeVisible(searchAssets);
  searchAssets.setTextToShowWhenEmpty("Search name / bank",StudioLook::muted());
  searchAssets.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
  searchAssets.setColour(juce::TextEditor::textColourId,StudioLook::ink());
  searchAssets.onTextChange=[this]{refreshTargets();};
  targets.onChange=[this]{assign.setEnabled(targets.isEnabled()&&targets.getSelectedId()>0);targets.setTooltip(targets.getText());};
  importLibrary.setTooltip("Copy a bank from the existing Librarian. Reopen the workspace to refresh banks.");
  importSyx.setTooltip("Import a local SYX bank. No MIDI or native slot changes.");
  draftStatus.setColour(juce::Label::textColourId,StudioLook::ink());
  draftStatus.setFont(juce::Font(juce::FontOptions(13.0f)));
  edit.onClick=[this]{startDraft(view.project());};open.onClick=[this]{openDraft();};
  save.onClick=[this]{saveDraft();};discard.onClick=[this]{discardDraft();};
  undo.onClick=[this]{if(draft&&!fileBusy)finishEdit(draft->undo(draft->generation()));};
  redo.onClick=[this]{if(draft&&!fileBusy)finishEdit(draft->redo(draft->generation()));};
  importLibrary.onClick=[this]{chooseLibraryBank();};importSyx.onClick=[this]{chooseSyx();};
  assign.onClick=[this]{editAction(0);};detach.onClick=[this]{editAction(1);};enable.onClick=[this]{editAction(2);};
  refresh();
 }
 ~HierarchyPanel()override{fileChooser.reset();}
 sy85::studio::HierarchySelection selection()const{return view.selection();}
 sy85::studio::Kind rootKind()const{
  if(auto* n=view.node(view.branch().root))return n->kind();
  return sy85::studio::Kind::instrument;
 }
 bool hasDraft()const{return draft.has_value()||fileBusy;}
 void setLibrary(const sy85::library::Collection& library){if(!fileBusy){librarySnapshot=library;refresh();}}
 juce::String report()const{
  auto report=juce::String(view.inspectorText());
  if(draft)report=report.replace("Read-only hierarchy snapshot","OFFLINE graph draft - not hardware state");
  return report;
 }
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
  zones.setBounds(top(28));
  auto toolbar=top(28);
  if(draft){
   std::array<juce::TextButton*,6> buttons{&undo,&redo,&save,&discard,&importLibrary,&importSyx};
   for(size_t i=0;i<buttons.size();++i)buttons[i]->setBounds(toolbar.removeFromLeft(toolbar.getWidth()/int(buttons.size()-i)).reduced(2,0));
   auto controls=top(30);
   enable.setBounds(controls.removeFromRight(std::min(76,controls.getWidth()/6)).reduced(2,0));
   detach.setBounds(controls.removeFromRight(std::min(140,controls.getWidth()/3)).reduced(2,0));
   assign.setBounds(controls.removeFromRight(std::min(72,controls.getWidth()/4)).reduced(2,0));
   searchAssets.setBounds(controls.removeFromLeft(std::min(160,controls.getWidth()/3)).reduced(2,0));
   targets.setBounds(controls.reduced(2,0));
  }else{
   edit.setBounds(toolbar.removeFromLeft(std::min(160,toolbar.getWidth()/2)).reduced(2,0));
   open.setBounds(toolbar.removeFromLeft(std::min(140,toolbar.getWidth())).reduced(2,0));
  }
  draftStatus.setBounds(r.removeFromTop(23));inspector.setBounds(r);
 }
};
