#pragma once
#include "StudioLook.h"
#include "HierarchyCard.h"
#include "SoundInspector.h"
#include "PerformanceInspector.h"
#include "TrackInspector.h"
#include "WaveformBrowser.h"
#include "StudioCore/GraphInspectorNavigation.h"
#include "StudioCore/GraphStoredPatch.h"
#include "StudioCore/GraphEditSession.h"
#include "StudioCore/HierarchyView.h"
#include "StudioCore/WorkspaceNavigation.h"
#include "StudioCore/GraphDraft.h"
#include "StudioCore/VoiceAudition.h"
#include <functional>

// Local snapshot and draft workspace. No Processor, MIDI or writable native patch state.
class HierarchyPanel final : public juce::Component {
 using Focus=sy85::studio::Focus;
 using Id=sy85::studio::Id;
 using Kind=sy85::studio::Kind;
 using Project=sy85::studio::Project;
 using Tier=sy85::studio::presentation::Tier;
 using Layout=sy85::studio::presentation::WorkspaceLayout;
 std::optional<sy85::studio::GraphDraft> draft;
 sy85::library::Collection librarySnapshot;
 sy85::multi::SongSnapshots songSnapshots;
 mutable std::optional<sy85::studio::Bytes> browserArchive;
 mutable std::vector<sy85::library::Bank> browserBankCache;
 mutable bool browserBanksValid=false;
 const auto& contextualBanks()const{
  if(!browserBanksValid||browserArchive!=view.project().originalV1){
   browserArchive=view.project().originalV1;
   browserBankCache=sy85::studio::browserBanks(view.project(),librarySnapshot);
   browserBanksValid=true;
  }
  return browserBankCache;
 }
 std::optional<Project> source;
 std::optional<sy85::studio::HierarchySelection> sourceSelection;
 std::unique_ptr<juce::FileChooser> fileChooser;
 bool fileBusy=false,confirmDiscard=false;
 HierarchyAction edit{"Edit local draft"}, open{"Open draft"}, save{"Save draft"}, discard{"Discard draft"}, undo{"Undo"}, redo{"Redo"};
 HierarchyAction audition{"Audition on SY85"}, soundParameters{"Parameters"}, resolveBackup{"Attach patch backup..."};
 std::function<void(juce::Component&)> onBackup;
 std::function<sy85::studio::StoredReadStatus(sy85::studio::dep::Slot)> storedReadStatus;
 std::function<void(sy85::studio::dep::Slot,bool)> readStoredAction;
 template<class Context> void addStoredRead(Context& c,bool instrument){
  if(draft||fileBusy||auditionBusy||!storedReadStatus||!readStoredAction)return;
  if(auto target=sy85::studio::selectedStoredPatch(view,instrument)){
   auto status=storedReadStatus(*target);
   c.canReadStored=status.offered;c.readStoredEnabled=status.enabled;c.readingStored=status.pending;
   if(status.offered)c.detail=juce::String(status.message.empty()?
     "Read the referenced internal patch without changing hardware mode.":status.message);
  }
 }
 void readStored(bool instrument){
  if(!draft&&!fileBusy&&!auditionBusy&&readStoredAction)
   if(auto target=sy85::studio::selectedStoredPatch(view,instrument))readStoredAction(*target,instrument);
 }
 std::function<bool()> auditionAvailable,modeProbeAvailable;
 std::function<void(bool)> modeProbeAction;
 bool canModeProbe(bool instrument)const{
  return !draft&&!fileBusy&&!auditionBusy&&modeProbeAvailable&&modeProbeAvailable()&&
    sy85::studio::graphEditTarget(view,instrument).has_value();
 }
 bool canAuditionNow()const{return bool(onAudition)&&(!auditionAvailable||auditionAvailable());}
 SoundInspector soundInspector;
 PerformanceInspector performanceInspector;
 TrackInspector trackInspector;
 sy85::ui::WaveformBrowser waveInspector;
 std::array<HierarchyAction,4> contextTabs;
 std::vector<sy85::studio::InspectorPage> contextPages;
 bool showWaveInspector=false,showPerformanceRanges=false;
 using InspectorPage=sy85::studio::InspectorPage;
 int mixerTrack=-2; // closed, arrangement overview (-1), or track 0..15
 std::optional<sy85::studio::TrackEditTicket> trackTicket;
 int performanceLayer=-2; // closed=-2, common=-1, layer A-D=0..3
 std::optional<sy85::studio::PerformanceEditTicket> performanceTicket;
 bool showSoundInspector=false,soundPopup=false;
 uint64_t storedReadSelectionVisit=0;
 std::optional<sy85::studio::SoundEditTicket> soundTicket;
 bool auditionBusy=false,previewBrowsing=false;
 HierarchyAction assign{"Assign"}, detach{"Independent copy"}, enable{"Enable"}, importLibrary{"Import bank"}, importSyx{"Import SYX"};
 juce::TextEditor searchAssets;
 juce::ComboBox targets;
 juce::Label draftStatus;
 std::vector<Id> targetIds;
 bool canResolve(Id id)const{const auto* n=view.node(id);return !draft&&!fileBusy&&!auditionBusy&&bool(onBackup)&&n&&n->origin.unresolved;}
 bool trackChosen()const{return view.selection().focus==Focus::track&&view.branch().track.has_value();}
 bool layerChosen()const{return (view.selection().focus==Focus::layer||view.selection().focus==Focus::sound)&&view.branch().layer.has_value();}
 void startDraft(Project p){
  if(draft||fileBusy)return;
  source=view.project();sourceSelection=view.selection();
  draft.emplace(std::move(p));
  searchAssets.setText({},false);
  view=sy85::studio::HierarchyView(draft->project(),source->active==draft->project().active?*sourceSelection:sy85::studio::HierarchySelection{});
  if(source->active!=draft->project().active)selectDefaultInspector();
  refresh();resized();changed();
 }
 void changed(){if(onDraftChanged)onDraftChanged(view.project(),draft.has_value());}
 void finishEdit(bool success){
  if(success){auto selected=view.selection();view=sy85::studio::HierarchyView(draft->project(),selected);}
  refresh();if(success){resized();changed();}
 }
 void editAction(int action){
  if(!draft||fileBusy||auditionBusy)return;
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
 void status(juce::String message){draftStatus.setText(message,juce::dontSendNotification);draftStatus.setTooltip(message);}
 void saveDraft(){
  if(!draft||fileBusy)return;
  auto bytes=sy85::studio::project::encode(draft->project());
  if(!bytes){status("Could not encode draft.");return;}
  fileBusy=true;refresh();
  fileChooser=std::make_unique<juce::FileChooser>("Save offline graph draft",juce::File{},"*.sy85graph");
  fileChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,
   [safe=juce::Component::SafePointer<HierarchyPanel>(this),bytes=std::move(*bytes)](const juce::FileChooser& fc){
    if(!safe)return;
    auto f=fc.getResult();safe->fileBusy=false;safe->refresh();
    if(f==juce::File{})return;
    if(!f.hasFileExtension("sy85graph")){safe->status("Use the .sy85graph extension. Nothing saved.");return;}
    juce::TemporaryFile temporary(f);
    const bool ok=temporary.getFile().replaceWithData(bytes.data(),bytes.size())&&temporary.overwriteTargetFileWithTemporary();
    safe->status(ok?"Draft saved: "+f.getFileName():"Draft save failed.");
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
     safe->status("Invalid or oversized .sy85graph file.");return;
    }
    auto p=sy85::studio::project::decode({static_cast<const uint8_t*>(data.getData()),data.getSize()});
    if(!p||!p->active){safe->status("Invalid graph or no selected asset.");return;}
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
  if(fileBusy||auditionBusy||!view.project().active)return;
  fileBusy=true;refresh();
  fileChooser=std::make_unique<juce::FileChooser>("Import user-owned SYX bank into offline draft",juce::File{},"*.syx");
  fileChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
   [safe=juce::Component::SafePointer<HierarchyPanel>(this)](const juce::FileChooser& fc){
    if(!safe)return;
    auto f=fc.getResult();safe->fileBusy=false;safe->refresh();
    if(f==juce::File{})return;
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
     if(safe->draft)safe->finishEdit(safe->draft->importBank(bank,safe->draft->generation()));
     else{
      sy85::studio::GraphDraft next(safe->view.project());
      if(next.importBank(bank,next.generation())){
       safe->source=safe->view.project();safe->sourceSelection=safe->view.selection();safe->draft.emplace(std::move(next));safe->finishEdit(true);
      }else safe->status(juce::String(next.message()));
     }
    }catch(const std::exception& e){
     safe->status("Import failed: "+juce::String(e.what()));
    }
   });
 }
 void discardDraft(){
  if(!draft||fileBusy)return;
  if(!confirmDiscard){
   confirmDiscard=true;discard.setButtonText("Confirm discard");
   status("Discard all draft edits? Save first, or click Confirm discard.");return;
  }
  view=sy85::studio::HierarchyView(std::move(*source),*sourceSelection);
  draft.reset();source.reset();sourceSelection.reset();selectDefaultInspector();refresh();resized();changed();
 }
 void refreshTargets(){
  const auto branch=view.branch();
  bool track=trackChosen(),layer=layerChosen();
  bool shared=layer&&view.project().graph.usedBy(branch.instrument).size()>1;
  bool editable=draft&&!fileBusy&&!auditionBusy&&(track||layer)&&!shared;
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
  const bool ready=!fileBusy&&!auditionBusy;
  importLibrary.setEnabled(ready&&librarySnapshot.entryCount()>0);importSyx.setEnabled(ready);
  edit.setEnabled(ready&&view.branch().root!=0);open.setEnabled(ready);
  save.setEnabled(ready);discard.setEnabled(ready);
  undo.setEnabled(editing&&ready&&draft->canUndo());redo.setEnabled(editing&&ready&&draft->canRedo());
  for(auto* b:{&assign,&detach,&enable})b->setVisible(editing);
  targets.setVisible(editing);searchAssets.setVisible(editing);assignHeading.setVisible(editing);
  auto branch=view.branch();
  bool track=trackChosen(),layer=layerChosen();
  assignHeading.setText(track?"Assign Instrument":layer?"Assign Sound":"Select a track or layer to assign",juce::dontSendNotification);
  assignHeading.setColour(juce::Label::textColourId,tierColour(track?Tier::instrument:Tier::sound));
  bool shared=layer&&view.project().graph.usedBy(branch.instrument).size()>1;
  bool editable=editing&&!fileBusy&&(track||layer)&&!shared;
  refreshTargets();
  detach.setEnabled(editable&&(track?branch.instrument!=0:branch.sound!=0));
  const bool on=track?branch.track->enabled:layer?branch.layer->enabled:false;
  enable.setButtonText(on?"Disable":"Enable");enable.setEnabled(editable);
  if(editing){
   status(juce::String(shared?"Shared Instrument. Make track independent first.":draft->message()));
  }else status("Start or open a draft to change assignments.");
 }

 sy85::studio::HierarchyView view;
 HierarchyCard root, instrument, sound, waveform, sample;
 std::array<HierarchyCard,16> tracks;
 std::array<HierarchyCard,4> layers;
 juce::Label selectedHeading,selectedTitle,selectedContext,assignHeading,draftHeading;
 Layout layout;
 juce::ComboBox zones;
 juce::TextEditor inspector;
 static void style(juce::TextButton& b){
  b.getProperties().set("sy85KeyKind",4);
  b.setWantsKeyboardFocus(true);
 }
 static juce::Rectangle<int> bounds(sy85::studio::presentation::Rect r){return {r.x,r.y,r.w,r.h};}
 static juce::Colour tierColour(Tier tier){return juce::Colour(sy85::studio::presentation::style(tier).colour);}
 static void labelStyle(juce::Label& label,float size,bool bold=false){
  label.setFont(juce::Font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain)));
  label.setColour(juce::Label::textColourId,StudioLook::ink());
  label.setJustificationType(juce::Justification::centredLeft);
  label.setBorderSize(juce::BorderSize<int>(0));
 }
 void assetCard(HierarchyCard& card,Tier tier,Id id,std::string fallback,bool selected,bool clickable,bool grouped=false){
  using namespace sy85::studio::presentation;
  auto detail=assetStatus(view,id,tier==Tier::sample?"No mapped sample zones":tier==Tier::waveform?"No waveform data":"Unavailable");
  if(tier==Tier::waveform&&id){
   if(const auto* w=view.zones();w&&!w->zones.empty())
    detail=std::to_string(w->zones.size())+(w->zones.size()==1?" sample zone":" sample zones")+" | "+detail;
  }
  if(tier==Tier::arrangement&&id){auto name=view.name(id);if(auto bar=name.find(" | ");bar!=std::string::npos)detail=name.substr(0,bar)+" | "+detail;}
  card.setCard(tier,juce::String(shortName(view,id,std::move(fallback))),juce::String(detail),
   juce::String(view.caption(id,"No asset at this position")),selected,clickable,!id,false,false,grouped?juce::String(sy85::studio::presentation::style(tier).name):juce::String{});
 }
 // Only explicit graph-card selections call this. Refresh, inspector tabs,
 // snapshots, undo/redo, and draft navigation never generate notes.
 void previewSelection(){
  using namespace sy85::studio;
  if(draft||fileBusy||auditionBusy||!automaticPreview||!automaticPreview())return;
  const auto f=view.selection().focus;const auto b=view.branch();
  if(f==Focus::track&&trackContext()&&trackTicket&&b.track&&b.track->enabled&&onTrackPreview){
   if(auto* raw=trackMixSource(view.project().graph,b.root)){auto expected=*raw;onTrackPreview(*trackTicket,expected,view.selection().track);}
  }else if((f==Focus::sound||f==Focus::instrument||f==Focus::layer)&&liveSoundGestureContext()&&onSoundPreview){
   if(auto* raw=soundParameterSource(view.project().graph,b.sound)){auto expected=*raw;onSoundPreview(*soundTicket,expected);}
  }else if(f==Focus::instrument&&performanceContext()&&performanceTicket&&onPerformancePreview){
   if(auto* raw=performanceMixSource(view.project().graph,b.instrument)){
    using F=sy85::pf::Field;
    for(int l=0;l<4;++l)if(sy85::pf::value(*raw,l,F::enabled)){
     auto expected=*raw;
     onPerformancePreview(*performanceTicket,expected,std::clamp(60,sy85::pf::value(expected,l,F::noteLow),sy85::pf::value(expected,l,F::noteHigh)),
      std::clamp(90,sy85::pf::value(expected,l,F::velLow),sy85::pf::value(expected,l,F::velHigh)));break;
    }
   }
  }
 }
 void selectGraphTrack(int i){
  if(previewBrowsing&&onLeavePreview){onLeavePreview([this,i]{selectGraphTrack(i);});return;}
  if(!fileBusy&&!auditionBusy&&view.selectTrack(i)){selectDefaultInspector();refresh();if(soundPopup)soundInspector.grabKeyboardFocus();previewSelection();}
 }
 void selectGraphLayer(int i){
  if(previewBrowsing&&onLeavePreview){onLeavePreview([this,i]{selectGraphLayer(i);});return;}
  if(!fileBusy&&!auditionBusy&&view.selectLayer(i)){selectDefaultInspector();refresh();if(soundPopup)soundInspector.grabKeyboardFocus();previewSelection();}
 }
 void focus(Focus f){
  if(previewBrowsing&&onLeavePreview){onLeavePreview([this,f]{focus(f);});return;}
  if(fileBusy||auditionBusy)return;
  view.focus(f);selectDefaultInspector();refresh();
  if(soundPopup)soundInspector.grabKeyboardFocus();previewSelection();
 }
 bool performanceContext()const{
  if(performanceLayer<-1||performanceLayer>=4||!sy85::studio::performanceInstrument(view))return false;
  const auto selection=view.selection();
  return performanceLayer<0?(selection.focus==Focus::root||selection.focus==Focus::instrument||selection.focus==Focus::track):
   selection.focus==Focus::layer&&selection.layer==performanceLayer;
 }
 bool trackContext()const{
  if(mixerTrack<-1||mixerTrack>=16||!view.tracks()||!sy85::studio::trackMixSource(view.project().graph,view.project().active))return false;
  const auto selection=view.selection();
  return mixerTrack<0?selection.focus==Focus::root:selection.focus==Focus::track&&selection.track==mixerTrack;
 }
 void refreshTrackInspector(){
  using namespace sy85::studio;
  trackTicket.reset();
  if(!trackContext()){trackInspector.setVisible(false);return;}
  const auto id=view.project().active;const auto* a=view.tracks();const auto* raw=trackMixSource(view.project().graph,id);
  TrackInspector::Context c;c.raw=*raw;c.track=mixerTrack;c.draft=draft.has_value();
  const bool busy=fileBusy||auditionBusy;
  if(!draft&&!busy&&nativeMultiRoot(view)&&onTrackBinding)trackTicket=onTrackBinding(*raw);
  c.live=trackTicket.has_value();
  const bool ready=c.live&&onTrackReady&&onTrackReady(),queued=c.live&&onTrackHistoryPending&&onTrackHistoryPending();
  c.writable=!busy&&(ready||draft.has_value());c.canDraft=!draft&&!busy;c.canSave=draft&&!busy;
  c.canUndo=!busy&&(draft?draft->canUndo():c.live&&onTrackHistoryAvailable&&onTrackHistoryAvailable(false));
  c.canRedo=!busy&&(draft?draft->canRedo():c.live&&onTrackHistoryAvailable&&onTrackHistoryAvailable(true));
  c.scope=draft?"LOCAL DRAFT":c.live?"LIVE SONG MIXER":"LOCAL SNAPSHOT";
  const juce::String status=draft?"Local mix only; no MIDI.":c.live?(queued?"History queued; waiting for MIDI.":ready?"Live mixer; no bank write.":"Waiting for MIDI."):"Read-only mixer; confirm the matching Song or edit a draft.";
  if(mixerTrack<0){
   c.name=juce::String(view.name(id));int count=0;
   for(int t=0;t<16;++t)if(a->tracks[t].enabled){
    ++count;c.summary+=juce::String(t+1)+".  "+juce::String(sy85::studio::presentation::shortName(view,a->tracks[t].instrument))+"  |  Vol "+juce::String(int(a->tracks[t].volume))+"\n";
   }
   c.detail=juce::String(count)+" of 16 active tracks | "+status;
   if(!count)c.summary="No active tracks.";
  }else{
   const auto& t=a->tracks[mixerTrack];c.name="Track "+juce::String(mixerTrack+1)+" / CH "+juce::String(int(t.channel));
   c.detail=juce::String(sy85::studio::presentation::shortName(view,t.instrument))+" | "+status;
   c.canSwitch=c.writable&&(t.instrument||t.enabled);
   c.canPreview=ready&&t.enabled&&bool(onTrackPreview);
  }
  trackInspector.setContext(std::move(c));trackInspector.setVisible(true);trackInspector.toFront(false);
 }
 void trackEdited(const sy85::studio::Bytes& expected,sy85::studio::TrackParameter key,int value){
  using namespace sy85::studio;
  if(fileBusy||auditionBusy||!trackContext()||mixerTrack!=key.track)return;
  const auto id=view.project().active;const auto* node=view.node(id);const auto* raw=trackMixSource(view.project().graph,id);
  if(!node||!raw||*raw!=expected){refresh();trackInspector.notice("Arrangement changed. Select again.");return;}
  if(draft){auto ok=draft->editTrackParameter(id,node->revision,key,value,draft->generation());finishEdit(ok);trackInspector.notice(juce::String(draft->message()));}
  else if(trackTicket&&nativeMultiRoot(view)&&onTrackEdit){
   auto ticket=*trackTicket;if(!onTrackEdit(ticket,expected,key,value)){refreshTrackInspector();trackInspector.notice("Song changed or MIDI not ready.");}
  }
 }
 bool beginTrackDrag(const sy85::studio::Bytes& expected,sy85::studio::TrackParameter key){
  using namespace sy85::studio;
  if(!liveTrackGestureContext(key)||!onTrackDragBegin)return false;
  auto* raw=trackMixSource(view.project().graph,view.project().active);
  return raw&&*raw==expected&&onTrackDragBegin(*trackTicket,expected,key);
 }
 void refreshPerformanceInspector(){
  using namespace sy85::studio;
  performanceTicket.reset();
  if(!performanceContext()){performanceInspector.setVisible(false);return;}
  const auto b=view.branch();auto* raw=performanceMixSource(view.project().graph,b.instrument);
  PerformanceInspector::Context c;if(raw)c.raw=*raw;c.layer=performanceLayer;c.ranges=showPerformanceRanges;c.draft=draft.has_value();
  c.enabled=performanceLayer>=0&&b.layer&&b.layer->enabled;
  c.name=performanceLayer<0?juce::String(view.name(b.instrument)):
   juce::String("Layer ")+juce::String("ABCD").substring(performanceLayer,performanceLayer+1);
  const bool busy=fileBusy||auditionBusy,shared=view.project().graph.usedBy(b.instrument).size()>1;
  if(raw&&!draft&&!busy&&nativePerformanceRoot(view)&&onPerformanceBinding)performanceTicket=onPerformanceBinding(*raw);
  c.live=performanceTicket.has_value();
  const bool ready=c.live&&onPerformanceReady&&onPerformanceReady();
  const bool queued=c.live&&onPerformanceHistoryPending&&onPerformanceHistoryPending();
  c.writable=raw&&!busy&&(ready||(draft&&!shared));
  c.canPreview=ready&&bool(onPerformancePreview);
  c.canSwitch=c.writable&&performanceLayer>=0&&b.layer&&(b.layer->sound||b.layer->enabled);
  c.canDraft=raw&&!draft&&!busy;c.canSave=draft&&!busy;
  c.canModeProbe=raw&&canModeProbe(true);
  c.canBackup=!raw&&canResolve(b.instrument);
  c.canUndo=!busy&&(draft?draft->canUndo():c.live&&onPerformanceHistoryAvailable&&onPerformanceHistoryAvailable(false));
  c.canRedo=!busy&&(draft?draft->canRedo():c.live&&onPerformanceHistoryAvailable&&onPerformanceHistoryAvailable(true));
  c.scope=draft?"LOCAL DRAFT":c.live?"LIVE PERFORMANCE EDIT BUFFER":"LOCAL SNAPSHOT";
  juce::String description=performanceLayer<0?"Instrument mix":juce::String(sy85::studio::presentation::shortName(view,b.sound));
  c.detail=description+" | "+(!raw?juce::String("Performance data missing. Attach a memory-addressed patch backup to inspect it.") : draft?(shared?"Shared Instrument. Make track independent in Details.":"Local mix only; no MIDI."):
   c.live?(queued?"History queued; waiting for MIDI.":ready?"Live mix; no bank write.":"Waiting for MIDI; history can be queued."):"Read-only Performance; edit a local draft.");
  if(!raw)addStoredRead(c,true);
  performanceInspector.setContext(std::move(c));performanceInspector.setVisible(true);performanceInspector.toFront(false);
 }
 void performanceEdited(const sy85::studio::Bytes& expected,sy85::studio::PerformanceParameter key,int value){
  using namespace sy85::studio;
  if(fileBusy||auditionBusy||!performanceContext()||performanceLayer!=key.layer)return;
  const auto b=view.branch();auto* node=view.node(b.instrument);auto* raw=performanceMixSource(view.project().graph,b.instrument);
  if(!node||!raw||*raw!=expected){refresh();performanceInspector.notice("Instrument changed. Select again.");return;}
  if(draft){
   const bool ok=draft->editPerformanceParameter(b.instrument,node->revision,key,value,draft->generation());
   finishEdit(ok);performanceInspector.notice(juce::String(draft->message()));
  }else{
   if(!performanceTicket||!nativePerformanceRoot(view)||!onPerformanceEdit)return;
   const auto ticket=*performanceTicket;
   if(!onPerformanceEdit(ticket,expected,key,value)){refreshPerformanceInspector();performanceInspector.notice("Performance changed or MIDI not ready.");}
  }
 }
 bool beginPerformanceDrag(const sy85::studio::Bytes& expected,sy85::studio::PerformanceParameter key){
  using namespace sy85::studio;
  if(!livePerformanceGestureContext(key)||!onPerformanceDragBegin)return false;
  auto* raw=performanceMixSource(view.project().graph,view.branch().instrument);
  return raw&&*raw==expected&&onPerformanceDragBegin(*performanceTicket,expected,key);
 }
 void refreshSoundInspector(){
  using namespace sy85::studio;
  if(!showSoundInspector||!view.branch().sound){
   soundTicket.reset();soundPopup=false;soundInspector.setPopup(false);soundInspector.setVisible(false);return;
  }
  const auto b=view.branch();
  SoundInspector::Context c;
  c.name=juce::String(sy85::studio::presentation::shortName(view,b.sound));
  const auto pick=view.selection();
  if(pick.focus==Focus::sound)c.name="Sound - "+c.name;
  else if(pick.focus==Focus::layer)c.name="Layer "+juce::String(std::string(1,char('A'+pick.layer)))+" - "+c.name;
  else if(pick.focus==Focus::track)c.name="Track "+juce::String(pick.track+1)+" - "+c.name;
  c.draft=draft.has_value();
  auto* raw=soundParameterSource(view.project().graph,b.sound);
  if(raw)c.raw=*raw;
  const bool busy=fileBusy||auditionBusy;
  soundTicket.reset();
  if(!draft&&!busy&&raw&&nativeSoundRoot(view)&&onSoundBinding)soundTicket=onSoundBinding(*raw);
  c.live=soundTicket.has_value();
  const bool shared=soundShared(view.project().graph,b.sound);
  c.writable=raw&&!busy&&(c.live||(draft&&!shared));
  c.canDraft=!draft&&!busy&&raw;
  c.canBackup=!raw&&canResolve(b.sound);
  c.canCopy=draft&&shared&&layerChosen()&&b.layer.has_value()&&!busy&&view.project().graph.usedBy(b.instrument).size()<=1;
  c.canModeProbe=raw&&canModeProbe(false);
  c.canAudition=!busy&&((c.live&&bool(onSoundPreview))||(canAuditionNow()&&!voiceAuditionCandidate(view).empty()));
  c.canUndo=!busy&&(draft?draft->canUndo():c.live&&onSoundHistoryAvailable&&onSoundHistoryAvailable(false));
  c.canRedo=!busy&&(draft?draft->canRedo():c.live&&onSoundHistoryAvailable&&onSoundHistoryAvailable(true));
  c.canSave=draft&&!busy;
  if(draft){
   c.scope="LOCAL DRAFT";
   c.detail=!raw?"No matching normal Voice data. Import and assign a backed-up Sound.":
    shared?c.canCopy?"Shared Sound. Make an independent copy before editing.":"Shared Instrument. Make the track independent first.":
    "Project Sound. Browser selections preview temporarily on the SY85; Song unchanged.";
  }else if(c.live){
   c.scope="LIVE VOICE EDIT BUFFER";
   c.detail="Current verified Voice. Live parameter editing; no bank write.";
  }else{
   c.scope=raw?"LOCAL SNAPSHOT - READ ONLY":"STORED PATCH DATA UNAVAILABLE";
   c.detail=raw?"Read-only data for this Sound. Start a draft to edit without switching hardware modes.":
    c.canBackup?"This Sound is referenced, but its actual Voice data is missing. Attach its patch backup. No other Voice will be opened.":"No matching normal Voice data. Import and assign a backed-up Sound in a draft.";
  }
  if(!raw)addStoredRead(c,false);
  soundInspector.setPopup(soundPopup);
  soundInspector.setContext(std::move(c));
  soundInspector.setVisible(true);soundInspector.toFront(false);
 }
 void parameterEdited(const sy85::studio::Bytes& expected,int index,int value){
  using namespace sy85::studio;
  if(!showSoundInspector||fileBusy||auditionBusy)return;
  const auto b=view.branch();auto* node=view.node(b.sound);
  auto* raw=soundParameterSource(view.project().graph,b.sound);
  if(!node||!raw||*raw!=expected){refresh();soundInspector.notice("Sound changed. Select the parameter again.");return;}
  if(draft){
   const bool ok=draft->editSoundParameter(b.sound,node->revision,index,value,draft->generation());
   finishEdit(ok);soundInspector.notice(juce::String(draft->message()));
  }else{
   if(!soundTicket||!nativeSoundRoot(view)||!onSoundEdit){refresh();soundInspector.notice("Live Voice not verified. No edit sent.");return;}
   auto ticket=*soundTicket;
   if(!onSoundEdit(ticket,expected,index,value)){
    refreshSoundInspector();soundInspector.notice("Voice changed or connection not ready. No further edit sent.");
   }
  }
 }
 bool beginSoundDrag(const sy85::studio::Bytes& expected,int index){
  using namespace sy85::studio;
  if(draft||fileBusy||auditionBusy||!soundInspector.isShowing()||!showSoundInspector||!soundTicket||
     !nativeSoundRoot(view)||!onSoundDragBegin||!soundParameterAllowed(index))return false;
  auto* raw=soundParameterSource(view.project().graph,view.branch().sound);
  if(!raw||*raw!=expected)return false;
  return onSoundDragBegin(*soundTicket,expected,index);
 }
 bool soundHistory(bool redoAction){
  if(fileBusy||auditionBusy)return false;
  if(draft){finishEdit(redoAction?draft->redo(draft->generation()):draft->undo(draft->generation()));return true;}
  if(trackInspector.isShowing()&&trackContext()&&trackTicket&&onTrackHistory){
   auto* raw=sy85::studio::trackMixSource(view.project().graph,view.project().active);
   if(!raw||!sy85::studio::nativeMultiRoot(view))return false;
   auto expected=*raw;auto ticket=*trackTicket;const bool ok=onTrackHistory(ticket,expected,redoAction);
   if(!ok)trackInspector.notice(redoAction?"No redo available for this Song.":"No undo available for this Song.");
   return ok;
  }
  if(performanceInspector.isShowing()&&performanceContext()&&performanceTicket&&onPerformanceHistory){
   auto* raw=sy85::studio::performanceMixSource(view.project().graph,view.branch().instrument);
   if(!raw||!sy85::studio::nativePerformanceRoot(view))return false;
   auto expected=*raw;auto ticket=*performanceTicket;
   const bool ok=onPerformanceHistory(ticket,expected,redoAction);
   if(!ok)performanceInspector.notice(redoAction?"No redo available for this Performance.":"No undo available for this Performance.");
   return ok;
  }
  auto* raw=sy85::studio::soundParameterSource(view.project().graph,view.branch().sound);
  if(!soundInspector.isShowing()||!showSoundInspector||!soundTicket||!raw||!sy85::studio::nativeSoundRoot(view)||!onSoundHistory)return false;
  auto expected=*raw;auto ticket=*soundTicket;
  return onSoundHistory(ticket,expected,redoAction);
 }
 void refreshWaveInspector(){
  using namespace sy85::studio;
  waveInspector.setVisible(showWaveInspector&&view.branch().sound!=0);
  if(!waveInspector.isVisible())return;
  const auto* raw=soundParameterSource(view.project().graph,view.branch().sound);
  const bool ready=raw&&!draft&&!fileBusy&&!auditionBusy&&nativeSoundAssetRoot(view)&&onSoundBinding&&onSoundBinding(*raw).has_value()&&bool(onWaveStage);
  waveInspector.setVoice(raw?std::span<const uint8_t>(*raw):std::span<const uint8_t>{},!ready,ready,
   ready?juce::String{}:juce::String("Read only - verified current Voice required"));
  waveInspector.toFront(false);
 }
 InspectorPage activeInspector()const{
  return showWaveInspector?InspectorPage::waveform:showSoundInspector?InspectorPage::sound:
   mixerTrack>=-1?InspectorPage::track:performanceLayer>=0?(showPerformanceRanges?InspectorPage::ranges:InspectorPage::layer):performanceLayer==-1?InspectorPage::instrument:InspectorPage::details;
 }
 void setInspectorPage(InspectorPage page,bool popup=false){
  ++storedReadSelectionVisit;
  const auto s=view.selection();
  showSoundInspector=page==InspectorPage::sound;showWaveInspector=page==InspectorPage::waveform;
  soundPopup=showSoundInspector&&popup;
  mixerTrack=page==InspectorPage::track?(s.focus==Focus::root?-1:s.track):-2;
  performanceLayer=page==InspectorPage::instrument?-1:page==InspectorPage::layer||page==InspectorPage::ranges?s.layer:-2;
  showPerformanceRanges=page==InspectorPage::ranges;
 }
 void selectDefaultInspector(bool popup=false){setInspectorPage(sy85::studio::inspectorPages(view).front(),popup);}
 void chooseInspector(InspectorPage page){
  if(fileBusy||auditionBusy)return;
  const auto allowed=sy85::studio::inspectorPages(view);
  if(std::find(allowed.begin(),allowed.end(),page)==allowed.end())return;
  setInspectorPage(page);refresh();
  if(soundPopup)soundInspector.grabKeyboardFocus();
 }
 void refreshContextTabs(){
  contextPages=sy85::studio::inspectorPages(view);
  for(size_t i=0;i<contextTabs.size();++i){
   auto& tab=contextTabs[i];
   const bool visible=contextPages.size()>1&&i<contextPages.size();
   tab.setVisible(visible);if(!visible)continue;
   const auto pg=contextPages[i];juce::String name;
   switch(pg){
    case InspectorPage::track:name=view.selection().focus==Focus::root?"Mixer":"Track mix";break;
    case InspectorPage::instrument:name="Instrument";break;
    case InspectorPage::layer:name="Layer mix";break;
    case InspectorPage::ranges:name="Key / vel";break;
    case InspectorPage::sound:name="Synthesis";break;
    case InspectorPage::waveform:name="Waveform";break;
    default:name="Details";break;
   }
   tab.setButtonText(name);tab.setToggleState(pg==activeInspector(),juce::dontSendNotification);
   tab.setEnabled(!fileBusy&&!auditionBusy);tab.toFront(false);
  }
 }
 void refresh(){
  using namespace sy85::studio::presentation;
  const auto allowed=sy85::studio::inspectorPages(view);
  if(std::find(allowed.begin(),allowed.end(),activeInspector())==allowed.end())selectDefaultInspector();
  const auto b=view.branch();const auto pick=view.selection();
  const auto* a=view.tracks();
  root.setVisible(true);
  assetCard(root,a?Tier::arrangement:Tier::instrument,b.root,"No selected asset",pick.focus==Focus::root||(!a&&pick.focus==Focus::instrument),b.root!=0);
  for(int i=0;i<int(tracks.size());++i){
   tracks[i].setVisible(a!=nullptr);
   if(a)tracks[i].setCard(Tier::track,juce::String(i+1),a->tracks[i].enabled?"ON":"OFF",
    juce::String(view.trackText(i)),pick.focus==Focus::track&&pick.track==i,true,!a->tracks[i].enabled,true);
  }
  assetCard(instrument,Tier::instrument,b.instrument,"Unassigned",pick.focus==Focus::instrument,b.instrument!=0);
  instrument.setVisible(a!=nullptr);
  const auto* inst=view.layers();
  for(int i=0;i<int(layers.size());++i){
   std::string heading(1,char('A'+i));
   heading+=inst?(inst->layers[i].enabled?"  ON":"  OFF"):"  -";
   auto detail=inst?shortName(view,inst->layers[i].sound):"Unavailable";
   bool incomplete=inst&&view.node(inst->layers[i].sound)&&view.node(inst->layers[i].sound)->origin.unresolved;
   layers[i].setCard(Tier::layer,juce::String(heading),juce::String(detail),juce::String(view.layerText(i)+(incomplete?" | Incomplete dependencies":"")),inst&&pick.focus==Focus::layer&&pick.layer==i,inst!=nullptr,
    !inst||!inst->layers[i].enabled,false,incomplete);
  }
  assetCard(sound,Tier::sound,b.sound,"Unassigned",pick.focus==Focus::sound,b.layer.has_value(),true);
  assetCard(waveform,Tier::waveform,b.waveform,"Unavailable",pick.focus==Focus::waveform,b.sound!=0,true);
  assetCard(sample,Tier::sample,b.sample,"Unavailable",pick.focus==Focus::sample,b.sound!=0,true);
  zones.clear(juce::dontSendNotification);
  const auto* w=view.zones();const bool hasZones=w&&!w->zones.empty();
  if(w)for(int i=0;i<int(w->zones.size());++i)zones.addItem(juce::String(view.zoneText(i)),i+1);
  zones.setEnabled(hasZones&&!auditionBusy);zones.setVisible(hasZones);
  zones.setTextWhenNothingSelected("Select sample zone");zones.setTooltip("Sample zone: choose the key range and its source sample");
  if(pick.zone>=0)zones.setSelectedId(pick.zone+1,juce::dontSendNotification);
  auto tier=focusTier(view);
  for(auto* c:std::initializer_list<juce::Component*>{&selectedHeading,&selectedTitle,&selectedContext,&inspector,&draftHeading,&draftStatus})c->setVisible(true);
  selectedHeading.setText(juce::String(sy85::studio::presentation::style(tier).name)+" inspector",juce::dontSendNotification);
  selectedHeading.setColour(juce::Label::textColourId,tierColour(tier));
  selectedTitle.setText(juce::String(shortName(view,view.focusedId(),"No selected asset")),juce::dontSendNotification);
  selectedTitle.setTooltip(juce::String(view.caption(view.focusedId())));
  selectedContext.setText(juce::String(contextText(view)),juce::dontSendNotification);
  selectedContext.setTooltip(juce::String(contextText(view)));
  auto details=juce::String(view.selectedDetailsText(false));
  if(pick.focus==Focus::waveform&&!b.waveform)details="No waveform data for this Sound. Attach a memory-addressed patch backup to resolve it.\n\n"+details;
  if(pick.focus==Focus::sample&&!b.sample)details="No mapped sample zone. Preset waveforms do not expose their PCM samples.\n\n"+details;
  inspector.setText(details,false);
  auto candidate=sy85::studio::voiceAuditionCandidate(view);
  audition.setVisible(canAuditionNow()&&pick.focus==Focus::sound&&!candidate.empty());
  const auto unresolvedId=(pick.focus==Focus::waveform&&!b.waveform)?b.sound:
    pick.focus==Focus::instrument||pick.focus==Focus::track?b.instrument:
    pick.focus==Focus::sound||pick.focus==Focus::layer?b.sound:Id(0);
  resolveBackup.setVisible(activeInspector()==InspectorPage::details&&canResolve(unresolvedId)&&
    (unresolvedId==b.sound?!sy85::studio::soundParameterSource(view.project().graph,b.sound):
      sy85::studio::performanceInstrument(view)&&!sy85::studio::performanceMixSource(view.project().graph,b.instrument)));
  soundParameters.setVisible(false);
  audition.setEnabled(!auditionBusy&&!candidate.empty()&&!fileBusy);
  audition.setTooltip(candidate.empty()?"Normal Voice backup and matching preset waveform required. Import a local bank and assign a backed-up Sound.":"Temporary Voice edit-buffer audition; original verified and restored. Main editor must be in Voice mode.");
  refreshDraft();
  refreshSoundInspector();refreshPerformanceInspector();refreshTrackInspector();refreshWaveInspector();refreshContextTabs();
  if(soundInspector.isVisible()||performanceInspector.isVisible()||trackInspector.isVisible()||waveInspector.isVisible()){
   for(auto* c:std::initializer_list<juce::Component*>{&selectedHeading,&selectedTitle,&selectedContext,&inspector,&draftHeading,&draftStatus,
    &audition,&soundParameters,&resolveBackup,&assignHeading,&searchAssets,&targets,&assign,&detach,&enable,&edit,&open,&save,&discard,&undo,&redo,&importLibrary,&importSyx})
    c->setVisible(false);
  }
  resized();if(soundPopup&&soundInspector.isVisible())soundInspector.toFront(false);repaint();if(onBrowserChanged)onBrowserChanged();
 }
 static void wire(juce::Graphics& g,const sy85::studio::presentation::Connector& route,bool selected){
  if(route.size()<2)return;
  juce::Path p;p.startNewSubPath(float(route.front().x),float(route.front().y));
  for(size_t j=1;j<route.size();++j)p.lineTo(float(route[j].x),float(route[j].y));
  const auto colour=selected?juce::Colour(0xffffdda0):juce::Colour(0xff718695);
  if(selected){
   // A dark keyline makes the continuous golden route stand out over all branches.
   g.setColour(juce::Colour(0xff121a20));g.strokePath(p,juce::PathStrokeType(6.0f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
  }
  g.setColour(colour);
  g.strokePath(p,juce::PathStrokeType(selected?3.0f:1.65f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
  if(selected){
   const auto end=route.back(),previous=route[route.size()-2];
   juce::Path tip;
   tip.startNewSubPath(float(end.x),float(end.y));
   if(previous.x==end.x){
    tip.lineTo(float(end.x-4),float(end.y-7));tip.lineTo(float(end.x+4),float(end.y-7));
   }else{
    tip.lineTo(float(end.x-7),float(end.y-4));tip.lineTo(float(end.x-7),float(end.y+4));
   }
   tip.closeSubPath();g.fillPath(tip);
  }
 }
public:
 std::function<void()> onBrowserChanged;
 std::function<void(std::function<void()>)> onLeavePreview;
 bool setSongSnapshots(const sy85::multi::SongSnapshots& next){if(next==songSnapshots)return false;songSnapshots=next;return true;}
 sy85::studio::BrowserContext browserContext(bool includeChoices=true)const{
  using namespace sy85::studio;
  if(browserKind(view,draft.has_value())==BrowserKind::native)return {};
  auto ctx=contextBrowser(view,draft.has_value(),fileBusy||(auditionBusy&&!previewBrowsing),contextualBanks(),songSnapshots,includeChoices);
  ctx.audition=auditionBusy;
  if(previewBrowsing)ctx.notice="Choose more sounds to preview. Click the graph to return to Song.";
  return ctx;
 }
 std::optional<sy85::studio::GraphPreviewCandidate> projectPreviewCandidate()const{
  if(!draft||fileBusy||(auditionBusy&&!previewBrowsing))return {};
  return sy85::studio::graphPreviewCandidate(view);
 }
 juce::String previewProjectSelection(){
  if(!onProjectPreview)return "Hardware preview unavailable.";
  if(auto p=projectPreviewCandidate())return onProjectPreview(*p);
  return "Preview unavailable: unresolved or changed patch reference. Import or read its Voice data.";
 }
 juce::String chooseBrowser(const sy85::studio::BrowserContext& displayed,const sy85::studio::BrowserChoice& choice){
  using namespace sy85::studio;
  if(fileBusy||(auditionBusy&&!previewBrowsing))return "Please wait for the current operation.";
  const auto now=browserContext();
  if(now!=displayed||std::find(now.choices.begin(),now.choices.end(),choice)==now.choices.end())return "Selection changed; choose again.";
  if(choice.current)return draft?previewProjectSelection():juce::String("Already selected.");
  const auto& banks=contextualBanks();
  if(choice.bank>=0&&size_t(choice.bank)>=banks.size())return "Bank no longer available.";
  const auto* bank=choice.bank<0?nullptr:&banks[size_t(choice.bank)];
  auto choose=[&](GraphDraft& d){return choice.song>=0&&choice.song<sy85::multi::songs?d.chooseCatalogSong(songSnapshots[choice.song],d.generation()):d.chooseBrowser(view.selection(),choice,bank,d.generation());};
  if(!draft){
   GraphDraft next(view.project());
   if(!choose(next))return juce::String(next.message());
   source=view.project();sourceSelection=view.selection();draft.emplace(std::move(next));
  }else if(!choose(*draft))return juce::String(draft->message());
  if(view.project().active!=draft->project().active){view=HierarchyView(draft->project());selectDefaultInspector();} 
  finishEdit(true);
  if(automaticPreview&&automaticPreview()&&now.kind!=BrowserKind::arrangements)
   return "Assigned in project. "+previewProjectSelection();
  return "Assigned in project. No stored bank write.";
 }
 // A native Song selection is committed only after the Editor verifies
 // Song number and mixer. Existing project copies are not discarded.
 int browserSongTarget(const sy85::studio::BrowserContext& ctx,const sy85::studio::BrowserChoice& choice)const{
  using namespace sy85::studio;
  if(ctx.kind!=BrowserKind::arrangements||ctx!=browserContext()||
     std::find(ctx.choices.begin(),ctx.choices.end(),choice)==ctx.choices.end())return -1;
  if(choice.song>=0)return choice.song;
  if(auto* n=view.node(choice.asset))return browserSongSlot(*n);
  return -1;
 }
 bool selectVerifiedSong(const sy85::studio::Bytes& raw,Id requested=0){
  if(!draft||fileBusy||auditionBusy||!sy85::multi::valid(raw))return false;
  if(requested){
   auto* node=view.node(requested);
   if(!node||sy85::studio::browserSongSlot(*node)!=raw[31]||!draft->chooseRoot(requested,draft->generation()))return false;
  }else if(!draft->chooseCatalogSong(raw,draft->generation()))return false;
  view=sy85::studio::HierarchyView(draft->project());selectDefaultInspector();finishEdit(true);return true;
 }
 void browserImport(){chooseSyx();}
 void browserSave(){saveDraft();}
 void browserDiscard(){
  if(!draft||fileBusy||auditionBusy)return;
  juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,"Discard draft?","Discard all local graph changes? Save the draft first if you want to keep them.","Discard","Keep editing",this,
   juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<HierarchyPanel>(this)](int result){if(safe&&result&&safe->draft&&!safe->fileBusy&&!safe->auditionBusy){safe->confirmDiscard=true;safe->discardDraft();}}));
 }
 std::function<void(const Project&,bool)> onDraftChanged;
 std::function<void(sy85::studio::Bytes)> onAudition;
 std::function<juce::String(const sy85::studio::GraphPreviewCandidate&)> onProjectPreview;
 std::function<bool()> automaticPreview;
 std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&)> onSoundPreview;
 std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,int,int)> onPerformancePreview;
 std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,int,int,int)> onPerformanceKeyRange;
 std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,int)> onTrackPreview;
 void updateKeys(const std::array<bool,128>& keys,const std::array<uint32_t,3>& events){performanceInspector.updateKeys(keys,events);}
 std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int)> onWaveStage;
 std::function<std::optional<sy85::studio::SoundEditTicket>(const sy85::studio::Bytes&)> onSoundBinding;
 std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int,int)> onSoundEdit;
 std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,bool)> onSoundHistory;
 std::function<bool(bool)> onSoundHistoryAvailable;
 std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int)> onSoundDragBegin;
 std::function<void(int,int,bool)> onSoundDragValue;
 std::function<std::optional<sy85::studio::PerformanceEditTicket>(const sy85::studio::Bytes&)> onPerformanceBinding;
 std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,sy85::studio::PerformanceParameter,int)> onPerformanceEdit;
 std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,sy85::studio::PerformanceParameter)> onPerformanceDragBegin;
 std::function<void(sy85::studio::PerformanceParameter,int,bool)> onPerformanceDragValue;
 std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,bool)> onPerformanceHistory;
 std::function<bool()> onPerformanceReady,onPerformanceHistoryPending;
 std::function<bool(bool)> onPerformanceHistoryAvailable;
 bool livePerformanceHistoryContext(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& expected)const{
  if(draft||fileBusy||auditionBusy||!performanceInspector.isShowing()||!performanceContext()||!sy85::studio::nativePerformanceRoot(view))return false;
  const auto* raw=sy85::studio::performanceMixSource(view.project().graph,view.branch().instrument);
  return raw&&*raw==expected&&sy85::studio::performanceTicketMatches(performanceTicket,ticket);
 }
 std::function<std::optional<sy85::studio::TrackEditTicket>(const sy85::studio::Bytes&)> onTrackBinding;
 std::function<bool()> onTrackReady,onTrackHistoryPending;
 std::function<bool(bool)> onTrackHistoryAvailable;
 std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,sy85::studio::TrackParameter,int)> onTrackEdit;
 std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,sy85::studio::TrackParameter)> onTrackDragBegin;
 std::function<void(sy85::studio::TrackParameter,int,bool)> onTrackDragValue;
 std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,bool)> onTrackHistory;
 bool liveTrackHistoryContext(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& expected)const{
  if(draft||fileBusy||auditionBusy||!trackInspector.isShowing()||!trackContext()||!sy85::studio::nativeMultiRoot(view))return false;
  const auto* raw=sy85::studio::trackMixSource(view.project().graph,view.project().active);
  return raw&&*raw==expected&&sy85::studio::performanceTicketMatches(trackTicket,ticket);
 }
 bool liveTrackGestureContext(sy85::studio::TrackParameter key)const{
  return !draft&&!fileBusy&&!auditionBusy&&trackInspector.isShowing()&&trackContext()&&trackTicket&&
   mixerTrack==key.track&&sy85::studio::nativeMultiRoot(view);
 }
 bool livePerformanceGestureContext(sy85::studio::PerformanceParameter key)const{
  return !draft&&!fileBusy&&!auditionBusy&&performanceInspector.isShowing()&&performanceContext()&&performanceTicket&&
   performanceLayer==key.layer&&sy85::studio::performanceRange(key)==showPerformanceRanges&&sy85::studio::nativePerformanceRoot(view);
 }
 bool liveSoundGestureContext()const{
  return !draft&&!fileBusy&&!auditionBusy&&soundInspector.isShowing()&&showSoundInspector&&
   soundTicket&&sy85::studio::nativeSoundRoot(view);
 }
 bool soundInteracting()const{return (waveInspector.isVisible()&&waveInspector.interacting())||(soundInspector.isVisible()&&soundInspector.interacting())||(performanceInspector.isVisible()&&performanceInspector.interacting())||(trackInspector.isVisible()&&trackInspector.interacting());}
 void refreshSoundReadiness(){if(soundInteracting())return;if(soundInspector.isVisible())refreshSoundInspector();if(performanceInspector.isVisible())refreshPerformanceInspector();if(trackInspector.isVisible())refreshTrackInspector();if(waveInspector.isVisible())refreshWaveInspector();}
 void soundNotice(juce::String message){if(soundInspector.isVisible())soundInspector.notice(message);else if(performanceInspector.isVisible())performanceInspector.notice(message);else if(trackInspector.isVisible())trackInspector.notice(message);}

 void setBackupAction(std::function<void(juce::Component&)> action){onBackup=std::move(action);refresh();}
 void setStoredReadAction(std::function<sy85::studio::StoredReadStatus(sy85::studio::dep::Slot)> status,
  std::function<void(sy85::studio::dep::Slot,bool)> action){storedReadStatus=std::move(status);readStoredAction=std::move(action);refresh();}
 std::optional<sy85::studio::dep::Slot> storedPatchTarget(bool instrument)const{
  if(draft||fileBusy||auditionBusy)return {};
  if(instrument?!performanceInspector.isShowing():!soundInspector.isShowing())return {};
  return sy85::studio::selectedStoredPatch(view,instrument);
 }
 std::optional<sy85::studio::GraphEditTarget> editSessionTarget(bool instrument)const{
  if(!storedPatchTarget(instrument))return {};return sy85::studio::graphEditTarget(view,instrument);
 }
 std::pair<int,bool> editSessionLayer()const{return {performanceLayer,showPerformanceRanges};}
 uint64_t storedReadVisit()const{return storedReadSelectionVisit;}
 std::optional<sy85::studio::dep::Slot> missingStoredPatchTarget(bool instrument)const{
  if(auto slot=storedPatchTarget(instrument)){
   const auto b=view.branch();
   if(instrument?!sy85::studio::performanceMixSource(view.project().graph,b.instrument):
     !sy85::studio::soundParameterSource(view.project().graph,b.sound))return slot;
  }
  return {};
 }
 void setModeProbe(std::function<void(bool)> action,std::function<bool()> available){
  modeProbeAction=std::move(action);modeProbeAvailable=std::move(available);refresh();
 }
 void setAudition(std::function<void(sy85::studio::Bytes)> action,std::function<bool()> available){onAudition=std::move(action);auditionAvailable=std::move(available);refresh();}
 void setAuditionBusy(bool busy,bool browsing=false){
  auditionBusy=busy;previewBrowsing=busy&&browsing;audition.setButtonText(busy?"Audition in progress...":"Audition on SY85");
  refresh();
 }
 explicit HierarchyPanel(sy85::studio::Project project,sy85::studio::HierarchySelection selection={}):view(std::move(project),selection){
  for(auto* button:{&root,&instrument,&sound,&waveform,&sample}){
   button->setWantsKeyboardFocus(true);addAndMakeVisible(*button);
  }
  style(audition);addChildComponent(audition);audition.setEmphasis(true);
  style(resolveBackup);addChildComponent(resolveBackup);resolveBackup.setEmphasis(true);
  resolveBackup.setTooltip("Attach a memory-addressed backup to resolve missing patch data; no MIDI writes.");
  auto resolve=[this](juce::Component& anchor){if(!draft&&!fileBusy&&!auditionBusy&&onBackup)onBackup(anchor);};
  resolveBackup.onClick=[this,resolve]{resolve(resolveBackup);};
  soundInspector.onBackup=resolve;performanceInspector.onBackup=resolve;
  soundInspector.onReadStored=[this]{readStored(false);};performanceInspector.onReadStored=[this]{readStored(true);};
  style(soundParameters);addChildComponent(soundParameters);soundParameters.setEmphasis(true);
  soundParameters.onClick=[this]{focus(Focus::sound);};
  addChildComponent(soundInspector);addChildComponent(performanceInspector);addChildComponent(trackInspector);addChildComponent(waveInspector);
  for(size_t i=0;i<contextTabs.size();++i){auto& tab=contextTabs[i];style(tab);addChildComponent(tab);tab.onClick=[this,i]{if(i<contextPages.size())chooseInspector(contextPages[i]);};}
  waveInspector.onStage=[this](int n){
   using namespace sy85::studio;
   if(!showWaveInspector||draft||fileBusy||auditionBusy||!nativeSoundAssetRoot(view)||!onSoundBinding||!onWaveStage)return;
   if(auto* raw=soundParameterSource(view.project().graph,view.branch().sound))if(auto ticket=onSoundBinding(*raw)){
    auto expected=*raw;onWaveStage(*ticket,expected,n);
   }
  };
  trackInspector.onPreview=[this](const auto& raw,int track){
   if(!draft&&!fileBusy&&!auditionBusy&&trackContext()&&trackTicket&&mixerTrack==track&&onTrackPreview)
    {auto expected=raw;if(!onTrackPreview(*trackTicket,expected,track))trackInspector.notice("Preview unavailable; wait for live MIDI.");}
  };
  trackInspector.onBack=[this]{mixerTrack=-2;refresh();};
  trackInspector.onDraft=[this]{if(!draft&&!fileBusy)startDraft(view.project());};
  trackInspector.onSave=[this]{saveDraft();};
  trackInspector.onHistory=[this](bool redoAction){soundHistory(redoAction);};
  trackInspector.onParameter=[this](const auto& raw,auto key,int value){trackEdited(raw,key,value);};
  trackInspector.onLiveBegin=[this](const auto& raw,auto key){return beginTrackDrag(raw,key);};
  trackInspector.onLiveValue=[this](auto key,int value,bool final){if(onTrackDragValue)onTrackDragValue(key,value,final);};
  performanceInspector.onKeyRange=[this](const auto& expected,int layer,int low,int high){
   using namespace sy85::studio;
   if(fileBusy||auditionBusy||!performanceContext()||!showPerformanceRanges)return;
   const auto b=view.branch();const auto* n=view.node(b.instrument);const auto* raw=performanceMixSource(view.project().graph,b.instrument);
   if(!n||!raw||*raw!=expected){refresh();return;}
   if(draft){const bool ok=draft->editPerformanceKeyRange(b.instrument,n->revision,layer,low,high,draft->generation());finishEdit(ok);performanceInspector.notice(juce::String(draft->message()));}
   else if(performanceTicket&&nativePerformanceRoot(view)&&onPerformanceKeyRange){
    if(!onPerformanceKeyRange(*performanceTicket,expected,layer,low,high)){refreshPerformanceInspector();performanceInspector.notice("Split not changed; wait for verified live MIDI.");}
   }
  };
  performanceInspector.onPreview=[this](const auto& raw,int note){
   if(draft||fileBusy||auditionBusy||!performanceContext()||!performanceTicket||!onPerformancePreview)return false;
   auto expected=raw;return onPerformancePreview(*performanceTicket,expected,note,90);
  };
  performanceInspector.onBack=[this]{performanceLayer=-2;refresh();};
  performanceInspector.onDraft=[this]{if(!draft&&!fileBusy)startDraft(view.project());};
  performanceInspector.onSave=[this]{saveDraft();};
  performanceInspector.onHistory=[this](bool redoAction){soundHistory(redoAction);};
  performanceInspector.onParameter=[this](const auto& raw,auto key,int value){performanceEdited(raw,key,value);};
  performanceInspector.onLiveBegin=[this](const auto& raw,auto key){return beginPerformanceDrag(raw,key);};
  performanceInspector.onLiveValue=[this](auto key,int value,bool final){if(onPerformanceDragValue)onPerformanceDragValue(key,value,final);};
  soundInspector.onBack=[this]{if(!fileBusy&&!auditionBusy){setInspectorPage(InspectorPage::details);refresh();}};
  soundInspector.onDraft=[this]{if(!draft&&!fileBusy)startDraft(view.project());};
  soundInspector.onCopy=[this]{if(draft&&!fileBusy&&layerChosen())editAction(1);};
  performanceInspector.onModeProbe=[this]{if(canModeProbe(true)&&modeProbeAction)modeProbeAction(true);};
  soundInspector.onAudition=[this]{
   if(canModeProbe(false)&&modeProbeAction){modeProbeAction(false);return;}
   if(liveSoundGestureContext()&&onSoundPreview){
    const auto* raw=sy85::studio::soundParameterSource(view.project().graph,view.branch().sound);
    if(raw){auto expected=*raw;if(!onSoundPreview(*soundTicket,expected))soundInspector.notice("Preview unavailable; wait for live MIDI.");}
    return;
   }
   if(!auditionBusy&&!fileBusy&&canAuditionNow()){auto raw=sy85::studio::voiceAuditionCandidate(view);if(!raw.empty())onAudition(std::move(raw));}
  };
  soundInspector.onSave=[this]{saveDraft();};
  soundInspector.onHistory=[this](bool redoAction){soundHistory(redoAction);};
  soundInspector.onLiveBegin=[this](const auto& raw,int index){return beginSoundDrag(raw,index);};
  soundInspector.onLiveValue=[this](int index,int value,bool final){if(onSoundDragValue)onSoundDragValue(index,value,final);};
  soundInspector.onParameter=[this](const auto& expected,int i,int value){parameterEdited(expected,i,value);};
  audition.onClick=[this]{if(!auditionBusy&&!fileBusy&&canAuditionNow()){auto raw=sy85::studio::voiceAuditionCandidate(view);if(!raw.empty())onAudition(std::move(raw));}};
  root.onClick=[this]{focus(Focus::root);};
  instrument.onClick=[this]{focus(Focus::instrument);};
  sound.onClick=[this]{focus(Focus::sound);};waveform.onClick=[this]{focus(Focus::waveform);};sample.onClick=[this]{focus(Focus::sample);};
  for(auto* l:{&selectedHeading,&selectedTitle,&selectedContext,&assignHeading,&draftHeading}){labelStyle(*l,13.0f);addAndMakeVisible(*l);}
  labelStyle(selectedHeading,14.0f,true);labelStyle(selectedTitle,18.0f,true);labelStyle(assignHeading,13.0f,true);labelStyle(draftHeading,13.0f,true);
  selectedContext.setColour(juce::Label::textColourId,StudioLook::muted());
  draftHeading.setText("Draft actions",juce::dontSendNotification);
  for(int i=0;i<int(tracks.size());++i){
   auto& t=tracks[i];t.setWantsKeyboardFocus(true);addAndMakeVisible(t);
   t.onClick=[this,i]{selectGraphTrack(i);};
  }
  for(int i=0;i<int(layers.size());++i){
   auto& l=layers[i];l.setWantsKeyboardFocus(true);addAndMakeVisible(l);
   l.onClick=[this,i]{selectGraphLayer(i);};
  }
  zones.onChange=[this]{if(view.selectZone(zones.getSelectedId()-1)){showSoundInspector=showWaveInspector=soundPopup=false;performanceLayer=-2;mixerTrack=-2;refresh();}};
  addAndMakeVisible(zones);
  inspector.setMultiLine(true,true);inspector.setReadOnly(true);inspector.setFont(juce::Font(juce::FontOptions(13.0f)));
  inspector.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
  inspector.setColour(juce::TextEditor::textColourId,StudioLook::ink());
  addAndMakeVisible(inspector);
  for(auto* b:{&edit,&open,&save,&discard,&undo,&redo,&assign,&detach,&enable,&importLibrary,&importSyx}){style(*b);addAndMakeVisible(*b);}
  edit.setEmphasis(true);assign.setEmphasis(true);save.setEmphasis(true);discard.setEmphasis(false,true);
  addAndMakeVisible(targets);addAndMakeVisible(draftStatus);addAndMakeVisible(searchAssets);
  searchAssets.setFont(juce::Font(juce::FontOptions(13.0f)));
  searchAssets.setTextToShowWhenEmpty("Search name / bank",StudioLook::muted());
  searchAssets.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
  searchAssets.setColour(juce::TextEditor::textColourId,StudioLook::ink());
  searchAssets.onTextChange=[this]{refreshTargets();};
  targets.onChange=[this]{assign.setEnabled(targets.isEnabled()&&targets.getSelectedId()>0);targets.setTooltip(targets.getText());};
  detach.setTooltip("Make an independent copy of the selected track Instrument or layer Sound.");
  importLibrary.setTooltip("Copy a bank from the existing Librarian. Reopen the workspace to refresh banks.");
  importSyx.setTooltip("Import a local SYX bank. No MIDI or native slot changes.");
  draftStatus.setColour(juce::Label::textColourId,StudioLook::ink());
  draftStatus.setFont(juce::Font(juce::FontOptions(12.5f)));
  draftStatus.setJustificationType(juce::Justification::topLeft);draftStatus.setBorderSize(juce::BorderSize<int>(1));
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
 const Project& project()const{return view.project();}
 bool draftActive()const{return draft.has_value();}
 bool canChooseRoot()const{return !fileBusy&&!auditionBusy;}
 bool setSnapshot(Project project,sy85::studio::HierarchySelection selected={}){
  if(hasDraft()||auditionBusy)return false;
  auto before=sy85::studio::currentWorkspaceRoot(view.project()),after=sy85::studio::currentWorkspaceRoot(project);
  const bool same=before&&after&&sy85::studio::sameWorkspaceRoot(*before,*after);
  const auto previous=view.selection();
  view=sy85::studio::HierarchyView(std::move(project),selected);
  if(!same||previous!=view.selection()||before->name!=after->name)selectDefaultInspector();
  refresh();changed();return true;
 }
 bool chooseRoot(Id id){
  if(!canChooseRoot())return false;
  showSoundInspector=showWaveInspector=soundPopup=false;performanceLayer=-2;mixerTrack=-2;
  if(draft){
   if(!draft->chooseRoot(id,draft->generation()))return false;
   view=sy85::studio::HierarchyView(draft->project());selectDefaultInspector();
   refresh();changed();return true;
  }
  auto project=view.project();
  if(!sy85::studio::selectWorkspaceRoot(project,id))return false;
  const bool ok=setSnapshot(std::move(project));if(ok){selectDefaultInspector();refresh();}return ok;
 }
 bool graphHistory(bool redoAction){
  using namespace sy85::studio;
  const auto target=graphHistoryTarget(fileBusy||auditionBusy||soundInteracting(),draft.has_value(),liveSoundGestureContext()||(performanceInspector.isShowing()&&performanceContext()&&performanceTicket)||(trackInspector.isShowing()&&trackContext()&&trackTicket));
  return target!=GraphHistoryTarget::none&&soundHistory(redoAction);
 }
 void setLibrary(const sy85::library::Collection& library){if(!fileBusy){librarySnapshot=library;browserBanksValid=false;refresh();}}
 juce::String report()const{
  auto report=juce::String(view.inspectorText());
  if(draft)report=report.replace("Read-only hierarchy snapshot","OFFLINE graph draft - not hardware state");
  return report;
 }
 void paint(juce::Graphics& g)override{
  using namespace sy85::studio::presentation;
  // Five labelled visual tiers; Sound contains the waveform and sample cards.
  for(size_t i=0;i<laneCount;++i){
   if(layout.lanes[i].empty())continue;
   const auto tier=Tier(i);auto r=bounds(layout.lanes[i]).toFloat();auto tint=tierColour(tier);
   g.setColour(juce::Colour(0xff1c242b).interpolatedWith(tint,.045f));g.fillRoundedRectangle(r,7.0f);
   auto left=r.removeFromLeft(4.0f);g.setColour(tint.withAlpha(.85f));g.fillRoundedRectangle(left.reduced(0,3),2.0f);
   g.setColour(tint);g.setFont(juce::Font(juce::FontOptions(13.0f,juce::Font::bold)));
   auto label=tier==Tier::track?bounds(layout.trackHeading):bounds(layout.labels[i]);
   if(tier==Tier::track){
    auto heading=bounds(layout.arrangementHeading);const auto colour=tierColour(Tier::arrangement);
    drawHierarchyGlyph(g,Tier::arrangement,heading.removeFromLeft(22).toFloat().reduced(2,0),colour);
    g.setColour(colour);g.drawFittedText("Arrangement",heading,juce::Justification::centredLeft,1,.70f);
   }
   if(tier!=Tier::track&&label.getHeight()>40){
    auto icon=juce::Rectangle<float>(24,24).withCentre({float(label.getX()+13),float(label.getCentreY()-15)});
    drawHierarchyGlyph(g,tier,icon,tint);label=label.withY(label.getCentreY()+2).withHeight(20);
   }else if(tier==Tier::track){drawHierarchyGlyph(g,tier,label.removeFromLeft(22).toFloat().reduced(2,0),tint);}
   g.setColour(tint);
   g.drawFittedText(juce::String(sy85::studio::presentation::style(tier).name),label,juce::Justification::centredLeft,1,.70f);
  }
  auto side=bounds(layout.sidebar).toFloat();
  g.setColour(juce::Colour(0xff20282f));g.fillRoundedRectangle(side,8.0f);
  g.setColour(juce::Colour(0xff38464f));g.drawRoundedRectangle(side.reduced(.5f),8.0f,1.0f);
  auto separator=[&](sy85::studio::presentation::Rect rect){
   if(rect.empty())return;
   g.setColour(juce::Colour(0xff43505a));g.drawHorizontalLine(rect.y-4,float(rect.x),float(rect.right()));
  };
  separator(layout.assignHeading);separator(layout.draftHeading);
  const auto b=view.branch();const auto s=view.selection();
  // First draw every containment branch in a neutral, readable tone.
  // Then trace the selected branch with one consistent gold route.
  auto link=[&](const juce::Component& from,Tier fromTier,const juce::Component& to,Tier toTier,bool selected){
   const auto rect=[](const juce::Component& c){auto r=c.getBounds();return Rect{r.getX(),r.getY(),r.getWidth(),r.getHeight()};};
   wire(g,downConnector(rect(from),rect(to),layout.lanes[size_t(fromTier)],
      layout.lanes[size_t(toTier)],layout.contents[size_t(toTier)]),selected);
  };
  if(view.tracks()){
   for(size_t i=0;i<tracks.size();++i)wire(g,arrangementConnector(layout.arrangement,layout.tracks[i],layout.contents[size_t(Tier::track)]),false);
  }
  const auto& parent=view.tracks()?instrument:root;
  if(view.layers()){
   for(const auto& l:layers)link(parent,Tier::instrument,l,Tier::layer,false);
  }
  if(view.tracks()&&s.track>=0){
   wire(g,arrangementConnector(layout.arrangement,layout.tracks[size_t(s.track)],layout.contents[size_t(Tier::track)]),true);
   if(b.instrument)link(tracks[s.track],Tier::track,instrument,Tier::instrument,true);
  }
  if(b.layer&&s.layer>=0)link(parent,Tier::instrument,layers[s.layer],Tier::layer,true);
  if(b.sound&&s.layer>=0)link(layers[s.layer],Tier::layer,sound,Tier::sound,true);
  if(b.waveform)wire(g,soundConnector(layout.sound,layout.waveform),true);
  if(b.sample)wire(g,soundConnector(layout.waveform,layout.sample),true);
 }
 void resized()override{
  layout=sy85::studio::presentation::workspace(getWidth(),getHeight(),view.tracks()!=nullptr,draft.has_value(),zones.isVisible(),audition.isVisible()||resolveBackup.isVisible()||soundParameters.isVisible(),contextPages.size()>1);
  auto place=[&](juce::Component& c,sy85::studio::presentation::Rect r){c.setBounds(bounds(r));};
  place(root,view.tracks()?layout.arrangement:layout.instrument);
  place(instrument,view.tracks()?layout.instrument:sy85::studio::presentation::Rect{});
  for(size_t i=0;i<tracks.size();++i)place(tracks[i],layout.tracks[i]);
  for(size_t i=0;i<layers.size();++i)place(layers[i],layout.layers[i]);
  place(sound,layout.sound);place(waveform,layout.waveform);place(sample,layout.sample);
  place(zones,layout.zones);
  place(selectedHeading,layout.selectedHeading);place(selectedTitle,layout.selectedTitle);
  place(selectedContext,layout.context);place(inspector,layout.details);
  auto actions=bounds(layout.audition);
  if(soundParameters.isVisible())soundParameters.setBounds(actions.removeFromLeft(actions.getWidth()/2).reduced(1));
  if(resolveBackup.isVisible())resolveBackup.setBounds((audition.isVisible()?actions.removeFromLeft(actions.getWidth()/2):actions).reduced(1));
  audition.setBounds(actions.reduced(1));
  auto nav=bounds(layout.inspectorNavigation);
  if(contextPages.size()>1)for(size_t i=0;i<contextPages.size()&&i<contextTabs.size();++i)contextTabs[i].setBounds(nav.removeFromLeft(nav.getWidth()/int(contextPages.size()-i)).reduced(2,1));
  auto pages=bounds(layout.sidebar);
  if(contextPages.size()>1)pages=pages.withTop(bounds(layout.inspectorNavigation).getBottom()+5);
  soundInspector.setBounds(soundPopup?bounds(sy85::studio::presentation::soundPopupBounds(getWidth(),getHeight(),soundInspector.hasParameters())):pages);performanceInspector.setBounds(pages);trackInspector.setBounds(pages);waveInspector.setBounds(pages);
  place(assignHeading,layout.assignHeading);place(searchAssets,layout.search);place(targets,layout.targets);
  place(assign,layout.assign);place(detach,layout.detach);place(enable,layout.enable);
  place(draftHeading,layout.draftHeading);place(edit,layout.edit);place(open,layout.open);
  place(undo,layout.undo);place(redo,layout.redo);place(save,layout.save);place(discard,layout.discard);
  place(importLibrary,layout.importLibrary);place(importSyx,layout.importSyx);place(draftStatus,layout.status);
 }
};
