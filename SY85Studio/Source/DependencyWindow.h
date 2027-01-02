#pragma once
#include "StudioLook.h"
#include "StudioCore/DependencyTree.h"
#include "StudioCore/ArrangementPlan.h"
#include "StudioCore/PatchBackup.h"
#include "HierarchyPanel.h"
#include "GraphSessionPanel.h"
#include "StudioCore/GraphToolsPolicy.h"

// Standalone and plug-in share the primary, embedded graph workspace.
// This component owns local snapshots and drafts, never device mode or MIDI.
class DependencyWorkspace final : public juce::Component {
public:
 enum class View {hierarchy,tree,allocation};
private:
 struct Item final:juce::TreeViewItem{
  juce::String label,detail,unique;
  bool incomplete;
  juce::TextEditor& selection;
  Item(const sy85::studio::DependencyRow& row,juce::TextEditor& selected,size_t position)
   :label(row.title),detail(row.detail),unique(juce::String(int(position))+"-"+juce::String(std::to_string(row.id))),
    incomplete(row.unresolved),selection(selected){
   for(size_t i=0;i<row.children.size();++i)addSubItem(new Item(row.children[i],selected,i));
  }
  bool mightContainSubItems() override{return getNumSubItems()!=0;}
  juce::String getUniqueName()const override{return unique;}
  int getItemHeight()const override{return 25;}
  void paintItem(juce::Graphics& g,int width,int height)override{
   if(isSelected()){g.setColour(StudioLook::selected());g.fillAll();}
   g.setColour(StudioLook::ink());
   g.setFont(juce::Font(juce::FontOptions(14.0f)));
   g.drawFittedText(label+(incomplete?"  [incomplete]":""),4,0,std::max(0,width-8),height,juce::Justification::centredLeft,1);
  }
  void itemSelectionChanged(bool selected)override{
   if(selected)selection.setText(label+(incomplete?"\nIncomplete dependency data":"")+"\n"+detail,false);
  }
 };
 struct Panel final:juce::Component{
  juce::Label heading;
  HierarchyAction refreshSnapshot{"Refresh"}, editRoot{"Edit root"}, hardwareRead{"Read from SY85"},returnSong{"Return to Song"};
  std::vector<sy85::studio::WorkspaceRoot> roots,menuRoots;
  std::optional<sy85::studio::WorkspaceRoot> pinned, nativeRoot;
  std::function<void()> onRefresh,onEditRoot;
  std::function<void(juce::Component&,sy85::studio::GraphReadAction)> onRead;
  bool canRead=false,canConfirm=false;int songNumber=0;
  std::function<void(juce::Component&)> onBackup;
  HierarchyAction backup{"Patch backup"}, copy{"Copy report"}, hierarchyTab{"Hierarchy"}, treeTab{"Dependency tree"}, allocationTab{"Allocation preview"};
  juce::TextEditor selection, allocationView;
  juce::TreeView tree;
  std::unique_ptr<Item> root;
  juce::String report,allocationReport;
  HierarchyPanel hierarchy;
  View mode=View::hierarchy;
  explicit Panel():hierarchy(sy85::studio::Project{}){
   heading.setText("Local snapshot",juce::dontSendNotification);
   heading.setColour(juce::Label::textColourId,StudioLook::ink());
   heading.setJustificationType(juce::Justification::centredLeft);
   heading.setFont(juce::Font(juce::FontOptions(14.0f,juce::Font::bold)));
   selection.setMultiLine(true,true);selection.setReadOnly(true);
   selection.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
   selection.setColour(juce::TextEditor::textColourId,StudioLook::ink());
   tree.setColour(juce::TreeView::backgroundColourId,StudioLook::bg());
   tree.setColour(juce::TreeView::linesColourId,StudioLook::muted());
   tree.setColour(juce::TreeView::selectedItemBackgroundColourId,StudioLook::selected());
   tree.setDefaultOpenness(false);
   selection.setText("Select a row for source details.",false);
   allocationView.setMultiLine(true,true);allocationView.setReadOnly(true);
   allocationView.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
   allocationView.setColour(juce::TextEditor::textColourId,StudioLook::ink());
   allocationView.setText(allocationReport,false);
   for(auto* tab:{&hierarchyTab,&treeTab,&allocationTab})tab->setWantsKeyboardFocus(true);
   backup.onClick=[this]{if(!hierarchy.hasDraft()&&onBackup)onBackup(backup);};
   backup.setTooltip("Attach or manage your own memory-addressed patch backup. Offline dependency lookup only; no MIDI writes.");
   copy.onClick=[this]{
    juce::SystemClipboard::copyTextToClipboard(mode==View::allocation?allocationReport:mode==View::hierarchy?hierarchy.report():report);
   };
   hierarchyTab.onClick=[this]{show(View::hierarchy);};
   treeTab.onClick=[this]{show(View::tree);};
   allocationTab.onClick=[this]{show(View::allocation);};
   refreshSnapshot.setTooltip("Refresh from local editor state; no MIDI request or mode change. Drafts are never replaced.");
   refreshSnapshot.onClick=[this]{if(!hierarchy.hasDraft()&&onRefresh)onRefresh();};
   editRoot.setEmphasis(true);
   editRoot.setTooltip("Open the editor for this root's current hardware edit buffer, without changing modes.");
   editRoot.onClick=[this]{
    if(!hierarchy.hasDraft()&&matchesNativeRoot()&&onEditRoot)onEditRoot();
   };
   hardwareRead.setTooltip("Read the physical SY85 current edit buffer into the application. No stored bank write.");
   hardwareRead.onClick=[this]{
    const auto action=primaryReadAction();
    if(action==sy85::studio::GraphReadAction::followHardware){pinned.reset();if(onRefresh)onRefresh();show(View::hierarchy);}
    else if(action!=sy85::studio::GraphReadAction::none&&onRead)onRead(hardwareRead,action);
   };
   addChildComponent(hardwareRead);addChildComponent(returnSong);returnSong.setEmphasis(true);
   addChildComponent(refreshSnapshot);addChildComponent(editRoot);
   addAndMakeVisible(heading);addChildComponent(backup);addChildComponent(copy);addChildComponent(hierarchyTab);addChildComponent(treeTab);
   addChildComponent(selection);addChildComponent(tree);addChildComponent(allocationView);addChildComponent(hierarchy);
   addChildComponent(allocationTab);allocationTab.setVisible(false);
   hierarchy.onDraftChanged=[this](const sy85::studio::Project& p,bool draft){updateReports(p,draft);};
   updateReports(hierarchy.project(),false);
   show(View::hierarchy);
  }
  bool matchesNativeRoot()const{
   auto picked=sy85::studio::currentWorkspaceRoot(hierarchy.project());
   return picked&&nativeRoot&&sy85::studio::sameWorkspaceRoot(*picked,*nativeRoot);
  }
  sy85::studio::ToolsContext toolsContext()const{
   // Empty current snapshots also need a way to receive the first patch.
   return {true,mode==View::hierarchy,hierarchy.hasDraft(),!pinned,
     !hierarchy.project().active||matchesNativeRoot()};
  }
  sy85::studio::GraphReadAction primaryReadAction()const{
   return sy85::studio::graphReadAction(toolsContext(),hierarchy.selection().focus==sy85::studio::Focus::root||!hierarchy.project().active,canRead,canConfirm);
  }
  void refreshReadAction(){
   using A=sy85::studio::GraphReadAction;
   const auto action=primaryReadAction();
   const bool visible=action!=A::none;
   if(action==A::followHardware){
    hardwareRead.setButtonText("Follow hardware");hardwareRead.setTooltip("Return to the current hardware snapshot. No MIDI sent.");
   }else if(action==A::confirmSong){
    hardwareRead.setButtonText("Confirm Song "+juce::String(songNumber));hardwareRead.setTooltip("Confirm the matching Song on the physical SY85 before a live mixer read.");
   }else if(action==A::read){
    hardwareRead.setButtonText("Read from SY85");hardwareRead.setTooltip("Replace the current local edit buffer with a read from the physical SY85.");
   }
   if(hardwareRead.isVisible()!=visible){hardwareRead.setVisible(visible);resized();}
  }
  void updateActions(){
   roots=sy85::studio::workspaceRoots(hierarchy.project());
   refreshSnapshot.setEnabled(!hierarchy.hasDraft());
   backup.setEnabled(!hierarchy.hasDraft()&&bool(onBackup));
   const auto picked=sy85::studio::currentWorkspaceRoot(hierarchy.project());
   editRoot.setButtonText(picked&&picked->type==sy85::studio::WorkspaceRootType::arrangement?"Open mixer":
      picked&&picked->type==sy85::studio::WorkspaceRootType::sound?"Edit sound":"Edit instrument");
   editRoot.setEnabled(!hierarchy.hasDraft()&&matchesNativeRoot()&&bool(onEditRoot));
   editRoot.setTooltip(editRoot.isEnabled()?"Open the existing native editor for this root without changing hardware mode.":
       "Only the current native edit-buffer root can be opened for hardware editing. Drafts remain local.");
  }
  void updateReports(const sy85::studio::Project& p,bool draft){
   heading.setText(draft?"Project draft - edits not applied to hardware":p.active?"Local snapshot":"No snapshot - choose a patch or open a draft",juce::dontSendNotification);
   heading.setColour(juce::Label::textColourId,draft?StudioLook::accent():StudioLook::ink());
   auto state=p.originalV1?sy85::decodeProjectState(*p.originalV1):std::optional<sy85::ProjectState>{};
   auto stats=state?sy85::studio::patchBackupSummary(state->multiBackup):std::optional<sy85::studio::PatchBackupSummary>{};
   backup.setButtonText(stats&&stats->records?"Backup ("+juce::String(int(stats->slots))+")":"Patch backup");
   backup.setTooltip(stats&&stats->records?juce::String(int(stats->records))+" records, "+juce::String(int(stats->slots))+
    " unique addresses, "+juce::String(int(stats->ambiguous))+" ambiguous. Archive candidates are not verified hardware contents.":
    "Attach your SYNTH ALL / addressed VC/DR/PF backup to resolve graph dependencies without sending MIDI.");

   updateActions();
   tree.setRootItem(nullptr);root.reset();
   if(auto row=sy85::studio::dependencyTree(p)){
    root=std::make_unique<Item>(*row,selection,0);
    tree.setRootItem(root.get());root->setOpen(true);
    selection.setText("Select a row for source details. Repeated asset IDs indicate shared dependencies.",false);
    report=juce::String(sy85::studio::dependencyTreeText(*row));
    if(draft)report=report.replace("Local dependency snapshot","OFFLINE draft dependencies");
   }else{
    report="No local graph root.";selection.setText(report,false);
   }
   allocationReport.clear();
   if(auto plan=sy85::studio::planArrangement(p,p.active))allocationReport=juce::String(sy85::studio::arrangementPlanText(*plan));
   allocationView.setText(allocationReport,false);
   allocationTab.setVisible(false);
   show(mode);
  }
  bool setSnapshot(sy85::studio::Project p){
   if(hierarchy.hasDraft())return false;
   const auto before=sy85::studio::currentWorkspaceRoot(hierarchy.project());
   nativeRoot=sy85::studio::currentWorkspaceRoot(p);
   p.active=sy85::studio::refreshedWorkspaceRoot(p,pinned);
   const auto next=sy85::studio::currentWorkspaceRoot(p);
   const auto selected=before&&next&&sy85::studio::sameWorkspaceRoot(*before,*next)?hierarchy.selection():sy85::studio::HierarchySelection{};
   return hierarchy.setSnapshot(std::move(p),selected);
  }
  ~Panel()override{tree.setRootItem(nullptr);}
  void show(View next){
   mode=next==View::allocation&&allocationReport.isEmpty()?View::hierarchy:next;
   hierarchyTab.setToggleState(mode==View::hierarchy,juce::dontSendNotification);
   treeTab.setToggleState(mode==View::tree,juce::dontSendNotification);
   allocationTab.setToggleState(mode==View::allocation,juce::dontSendNotification);
   tree.setVisible(mode==View::tree);selection.setVisible(mode==View::tree);
   if(mode==View::tree)heading.setText("Dependency report — Tools to return to graph",juce::dontSendNotification);
   else if(mode==View::allocation)heading.setText("Allocation preview — Tools to return to graph",juce::dontSendNotification);
   else heading.setText(hierarchy.draftActive()?"Project draft - edits not applied to hardware":hierarchy.project().active?(pinned?"Saved local snapshot":matchesNativeRoot()?"Current snapshot":"Local snapshot"):"No snapshot",juce::dontSendNotification);
   allocationView.setVisible(mode==View::allocation);hierarchy.setVisible(mode==View::hierarchy);refreshReadAction();resized();if(hierarchy.onBrowserChanged)hierarchy.onBrowserChanged();
  }
  void resized()override{
   auto r=getLocalBounds().reduced(12);
   auto top=r.removeFromTop(30);
   if(returnSong.isVisible())returnSong.setBounds(top.removeFromRight(std::min(148,top.getWidth()/3)).reduced(1,1));
   else if(hardwareRead.isVisible())hardwareRead.setBounds(top.removeFromRight(std::min(148,top.getWidth()/3)).reduced(1,1));
   heading.setBounds(top.reduced(2,0));
   hierarchy.setBounds(r);allocationView.setBounds(r);
   selection.setBounds(r.removeFromBottom(92).reduced(0,4));
   tree.setBounds(r);
  }
 };
 Panel panel;
 juce::Viewport viewport;
 bool previewBusy=false,previewBrowsing=false;
 std::function<bool(const juce::Component*)> browserEvent;
 GraphSessionPanel session;
 juce::Viewport sessionViewport;
public:
 DependencyWorkspace(){
  viewport.setViewedComponent(&panel,false);
  viewport.setScrollBarsShown(true,false);
  addAndMakeVisible(viewport);sessionViewport.setViewedComponent(&session,false);
  sessionViewport.setScrollBarsShown(true,false);addChildComponent(sessionViewport);
 }
 ~DependencyWorkspace()override{viewport.setViewedComponent(nullptr,false);sessionViewport.setViewedComponent(nullptr,false);}
 void resized()override{
  viewport.setBounds(getLocalBounds());
  const int height=std::max(650,getHeight());
  const int bar=height>getHeight()?viewport.getScrollBarThickness():0;
  panel.setSize(std::max(1,getWidth()-bar),height);
  auto r=getLocalBounds().reduced(8);const int width=std::min(660,r.getWidth());
  sessionViewport.setBounds(r.removeFromRight(width));
  const int sessionHeight=std::max(630,sessionViewport.getHeight());
  session.setSize(std::max(1,width-(sessionHeight>sessionViewport.getHeight()?sessionViewport.getScrollBarThickness():0)),sessionHeight);
 }
 bool setSnapshot(sy85::studio::Project p){return !previewBusy&&panel.setSnapshot(std::move(p));}
 void setRefresh(std::function<void()> action){panel.onRefresh=std::move(action);}
 void setBackupAction(std::function<void(juce::Component&)> action){
  panel.onBackup=std::move(action);panel.hierarchy.setBackupAction(panel.onBackup);panel.updateActions();
 }
 void setStoredReadAction(std::function<sy85::studio::StoredReadStatus(sy85::studio::dep::Slot)> status,
  std::function<void(sy85::studio::dep::Slot,bool)> action){panel.hierarchy.setStoredReadAction(std::move(status),std::move(action));}
 std::optional<sy85::studio::dep::Slot> storedPatchTarget(bool instrument)const{return panel.hierarchy.storedPatchTarget(instrument);}
 std::optional<sy85::studio::GraphEditTarget> editSessionTarget(bool instrument)const{return panel.hierarchy.editSessionTarget(instrument);}
 std::pair<int,bool> editSessionLayer()const{return panel.hierarchy.editSessionLayer();}
 GraphSessionPanel& sessionEditor(){return session;}
 void showSession(bool visible){if(!visible)session.suspend();sessionViewport.setVisible(visible);if(visible){resized();sessionViewport.setViewPosition(0,0);sessionViewport.toFront(true);session.grabKeyboardFocus();}}
 void updateKeys(const std::array<bool,128>& keys,const std::array<uint32_t,3>& events){panel.hierarchy.updateKeys(keys,events);}
 void setAutomaticPreview(std::function<bool()> enabled){panel.hierarchy.automaticPreview=std::move(enabled);}
 void setGraphPreview(
  std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&)> sound,
  std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,int,int)> performance,
  std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,int)> track,
  std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,int,int,int)> range){
  panel.hierarchy.onSoundPreview=std::move(sound);panel.hierarchy.onPerformancePreview=std::move(performance);
  panel.hierarchy.onTrackPreview=std::move(track);panel.hierarchy.onPerformanceKeyRange=std::move(range);
 }
 uint64_t storedReadVisit()const{return panel.hierarchy.storedReadVisit();}
 std::optional<sy85::studio::dep::Slot> missingStoredPatchTarget(bool instrument)const{return panel.hierarchy.missingStoredPatchTarget(instrument);}
 void setReadAction(std::function<void(juce::Component&,sy85::studio::GraphReadAction)> action){panel.onRead=std::move(action);}
 void updateReadAction(bool canRead,bool canConfirm,int songNumber){
  panel.canRead=!previewBusy&&canRead;panel.canConfirm=!previewBusy&&canConfirm;panel.songNumber=songNumber;panel.refreshReadAction();
 }
 sy85::studio::ToolsContext toolsContext()const{return panel.toolsContext();}
 bool currentNativeTools()const{return !previewBusy&&sy85::studio::nativeTools(panel.toolsContext());}
 bool followingHardware()const{return !previewBusy&&!panel.pinned&&!panel.hierarchy.hasDraft();}
 void setEditRoot(std::function<void()> action){panel.onEditRoot=std::move(action);panel.updateActions();}
 void addGraphActions(juce::PopupMenu& menu){
  using V=View;
  if(panel.mode!=V::tree)menu.addItem(101,"Dependency report",true);
  if(panel.mode!=V::allocation&&panel.allocationReport.isNotEmpty())menu.addItem(102,"Allocation preview",true);
  menu.addItem(103,"Copy current report",true);
  if(!panel.hierarchy.hasDraft())menu.addItem(104,"Refresh local snapshot",true);
  // Snapshot selection is a secondary browsing operation, not graph navigation.
  juce::PopupMenu snapshots;panel.menuRoots=panel.roots;
  if(panel.pinned&&!previewBusy&&!panel.hierarchy.hasDraft())snapshots.addItem(106,"Follow current hardware snapshot",true);
  for(size_t i=0;i<panel.menuRoots.size();++i){
   const auto& r=panel.menuRoots[i];
   if(r.id!=panel.hierarchy.project().active&&!previewBusy&&panel.hierarchy.canChooseRoot())snapshots.addItem(int(200+i),juce::String(sy85::studio::workspaceRootLabel(r.type))+" | "+juce::String(r.name),true);
  }
  if(snapshots.getNumItems()>0)menu.addSubMenu("Local snapshots",snapshots);
 }
 bool handleGraphAction(int id,juce::Component& anchor){
  if(id>=200){
   const auto i=size_t(id-200);
   if(i>=panel.menuRoots.size())return false;
   if(previewBusy||!panel.hierarchy.canChooseRoot())return true;
   auto picked=panel.menuRoots[i];
   // Revalidate against the current graph: IDs can shift on MIDI refresh.
   for(const auto& r:panel.roots)if(sy85::studio::sameWorkspaceRoot(r,picked)){
    auto selected=r;
    if(panel.hierarchy.chooseRoot(selected.id)&&!panel.hierarchy.draftActive())panel.pinned=selected;
    panel.show(View::hierarchy);break;
   }
   return true;
  }
  if(id==106){
   if(!previewBusy&&!panel.hierarchy.hasDraft()){panel.pinned.reset();if(panel.onRefresh)panel.onRefresh();panel.show(View::hierarchy);}
   return true;
  }
  if(id<100||id>105)return false;
  if(id==100)panel.show(View::hierarchy);
  else if(id==101)panel.show(View::tree);
  else if(id==102)panel.show(View::allocation);
  else if(id==103){if(panel.copy.onClick)panel.copy.onClick();}
  else if(id==104){if(!panel.hierarchy.hasDraft()&&panel.onRefresh)panel.onRefresh();}
  else if(id==105){if(!panel.hierarchy.hasDraft()&&panel.onBackup)panel.onBackup(anchor);}
  return true;
 }
 void setWaveStage(std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int)> action){panel.hierarchy.onWaveStage=std::move(action);}
 void setBrowserChanged(std::function<void()> cb){panel.hierarchy.onBrowserChanged=std::move(cb);}
 bool setSongSnapshots(const sy85::multi::SongSnapshots& next){return panel.hierarchy.setSongSnapshots(next);}
 sy85::studio::BrowserContext browserContext(bool includeChoices=true)const{
  auto ctx=panel.hierarchy.browserContext(includeChoices);
  if(panel.mode!=View::hierarchy||(previewBusy&&!previewBrowsing)){ctx.busy=true;if(panel.mode!=View::hierarchy)ctx.notice="Return to the graph to assign."; }
  return ctx;
 }
 juce::String chooseBrowser(const sy85::studio::BrowserContext& ctx,const sy85::studio::BrowserChoice& choice){
  if((previewBusy&&!previewBrowsing)||panel.mode!=View::hierarchy)return "Graph unavailable.";
  return panel.hierarchy.chooseBrowser(ctx,choice);
 }
 void browserImport(){if(!previewBusy&&panel.mode==View::hierarchy)panel.hierarchy.browserImport();}
 void browserSave(){if(!previewBusy&&panel.mode==View::hierarchy)panel.hierarchy.browserSave();}
 void browserDiscard(){if(!previewBusy&&panel.mode==View::hierarchy)panel.hierarchy.browserDiscard();}
 bool hasDraft()const{return panel.hierarchy.hasDraft();}
 bool draftActive()const{return panel.hierarchy.draftActive();}
 std::optional<sy85::studio::GraphPreviewCandidate> projectPreviewCandidate()const{
  if((previewBusy&&!previewBrowsing)||panel.mode!=View::hierarchy)return {};
  return panel.hierarchy.projectPreviewCandidate();
 }
 void setPreviewNavigation(std::function<void(std::function<void()>)> leave,std::function<bool(const juce::Component*)> browser){
  panel.returnSong.onClick=[leave]{if(leave)leave({});};
  panel.hierarchy.onLeavePreview=std::move(leave);browserEvent=std::move(browser);
 }
 bool canModalEventBeSentToComponent(const juce::Component* c) override{
  return previewBrowsing&&browserEvent&&browserEvent(c);
 }
 int browserSongTarget(const sy85::studio::BrowserContext& ctx,const sy85::studio::BrowserChoice& choice)const{return panel.hierarchy.browserSongTarget(ctx,choice);}
 bool selectVerifiedSong(const sy85::studio::Bytes& raw,sy85::studio::Id requested){return !previewBusy&&panel.hierarchy.selectVerifiedSong(raw,requested);}
 void setProjectPreview(std::function<juce::String(const sy85::studio::GraphPreviewCandidate&)> cb){panel.hierarchy.onProjectPreview=std::move(cb);}
 bool graphHistory(bool redo){return panel.hierarchy.graphHistory(redo);}
 bool liveSoundGestureContext()const{return panel.hierarchy.liveSoundGestureContext();}
 bool livePerformanceGestureContext(sy85::studio::PerformanceParameter key)const{return panel.hierarchy.livePerformanceGestureContext(key);}
 bool livePerformanceHistoryContext(sy85::studio::PerformanceEditTicket ticket,const sy85::studio::Bytes& raw)const{return panel.hierarchy.livePerformanceHistoryContext(ticket,raw);}
 bool liveTrackGestureContext(sy85::studio::TrackParameter key)const{return panel.hierarchy.liveTrackGestureContext(key);}
 bool liveTrackHistoryContext(sy85::studio::TrackEditTicket ticket,const sy85::studio::Bytes& raw)const{return panel.hierarchy.liveTrackHistoryContext(ticket,raw);}
 void setTrackEditor(
  std::function<std::optional<sy85::studio::TrackEditTicket>(const sy85::studio::Bytes&)> binding,
  std::function<bool()> ready,std::function<bool(bool)> historyAvailable,std::function<bool()> historyPending,
  std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,sy85::studio::TrackParameter,int)> edit,
  std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,sy85::studio::TrackParameter)> begin,
  std::function<void(sy85::studio::TrackParameter,int,bool)> value,
  std::function<bool(sy85::studio::TrackEditTicket,const sy85::studio::Bytes&,bool)> history){
  panel.hierarchy.onTrackBinding=std::move(binding);panel.hierarchy.onTrackReady=std::move(ready);
  panel.hierarchy.onTrackHistoryAvailable=std::move(historyAvailable);panel.hierarchy.onTrackHistoryPending=std::move(historyPending);
  panel.hierarchy.onTrackEdit=std::move(edit);panel.hierarchy.onTrackDragBegin=std::move(begin);
  panel.hierarchy.onTrackDragValue=std::move(value);panel.hierarchy.onTrackHistory=std::move(history);
 }
 void setPerformanceEditor(
  std::function<std::optional<sy85::studio::PerformanceEditTicket>(const sy85::studio::Bytes&)> binding,
  std::function<bool()> ready,
  std::function<bool(bool)> historyAvailable,
  std::function<bool()> historyPending,
  std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,sy85::studio::PerformanceParameter,int)> edit,
  std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,sy85::studio::PerformanceParameter)> begin,
  std::function<void(sy85::studio::PerformanceParameter,int,bool)> value,
  std::function<bool(sy85::studio::PerformanceEditTicket,const sy85::studio::Bytes&,bool)> history){
  panel.hierarchy.onPerformanceBinding=std::move(binding);
  panel.hierarchy.onPerformanceReady=std::move(ready);
  panel.hierarchy.onPerformanceHistoryAvailable=std::move(historyAvailable);
  panel.hierarchy.onPerformanceHistoryPending=std::move(historyPending);
  panel.hierarchy.onPerformanceEdit=std::move(edit);
  panel.hierarchy.onPerformanceDragBegin=std::move(begin);
  panel.hierarchy.onPerformanceDragValue=std::move(value);
  panel.hierarchy.onPerformanceHistory=std::move(history);
 }
 void setSoundDrag(
  std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int)> begin,
  std::function<void(int,int,bool)> value){
  panel.hierarchy.onSoundDragBegin=std::move(begin);
  panel.hierarchy.onSoundDragValue=std::move(value);
 }
 bool soundInteracting()const{return panel.hierarchy.soundInteracting();}
 void refreshSoundReadiness(){panel.hierarchy.refreshSoundReadiness();}
 void soundNotice(juce::String message){panel.hierarchy.soundNotice(message);}
 void setSoundEditor(
  std::function<std::optional<sy85::studio::SoundEditTicket>(const sy85::studio::Bytes&)> binding,
  std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,int,int)> edit,
  std::function<bool(sy85::studio::SoundEditTicket,const sy85::studio::Bytes&,bool)> history,
  std::function<bool(bool)> historyAvailable){
  panel.hierarchy.onSoundBinding=std::move(binding);
  panel.hierarchy.onSoundEdit=std::move(edit);
  panel.hierarchy.onSoundHistory=std::move(history);
  panel.hierarchy.onSoundHistoryAvailable=std::move(historyAvailable);
 }
 void setLibrary(const sy85::library::Collection& library){panel.hierarchy.setLibrary(library);}
 void setModeProbe(std::function<void(bool)> action,std::function<bool()> available){panel.hierarchy.setModeProbe(std::move(action),std::move(available));}
 void setAudition(std::function<void(sy85::studio::Bytes)> action,std::function<bool()> available){panel.hierarchy.setAudition(std::move(action),std::move(available));}
 void auditioning(bool busy,juce::String message,bool browsing=false){
  const bool wasBusy=previewBusy;previewBusy=busy;previewBrowsing=busy&&browsing;
  panel.hierarchy.setAuditionBusy(busy,previewBrowsing);panel.hierarchy.setEnabled(!busy||previewBrowsing);
  panel.returnSong.setVisible(previewBrowsing);panel.resized();
  if(busy){panel.canRead=panel.canConfirm=false;panel.hardwareRead.setVisible(false);panel.resized();}
  panel.refreshSnapshot.setEnabled(!busy&&!hasDraft());
  panel.editRoot.setEnabled(!busy&&!hasDraft()&&panel.matchesNativeRoot()&&bool(panel.onEditRoot));
  panel.heading.setText(message,juce::dontSendNotification);
  panel.heading.setTooltip(message);
  panel.heading.setColour(juce::Label::textColourId,StudioLook::accent());
  // Keep modal ownership; only the contextual Browser and guarded graph cards may navigate during audition.
  if(busy&&!wasBusy)enterModalState(false,nullptr,false);
  else if(!busy&&wasBusy)exitModalState(0);
 }
};
