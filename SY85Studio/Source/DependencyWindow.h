#pragma once
#include "StudioLook.h"
#include "StudioCore/DependencyTree.h"
#include "StudioCore/ArrangementPlan.h"
#include "HierarchyPanel.h"

// Standalone and plug-in use the same editor-owned modeless snapshot window.
// The window owns local graph snapshots and draft edits, never MIDI or native patch access.
class DependencyWindow final : public juce::DocumentWindow {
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
  HierarchyAction copy{"Copy report"}, hierarchyTab{"Hierarchy"}, treeTab{"Dependency tree"}, allocationTab{"Allocation preview"};
  juce::TextEditor selection, allocationView;
  juce::TreeView tree;
  std::unique_ptr<Item> root;
  juce::String report,allocationReport;
  HierarchyPanel hierarchy;
  View mode=View::hierarchy;
  explicit Panel(const sy85::studio::DependencyRow& row,juce::String plan,sy85::studio::Project project,
                 sy85::studio::HierarchySelection selected,View initial)
   :allocationReport(std::move(plan)),hierarchy(std::move(project),selected){
   heading.setText("LOCAL SNAPSHOT  |  Read-only. Archived patches are not verified hardware contents.",juce::dontSendNotification);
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
   root=std::make_unique<Item>(row,selection,0);
   tree.setRootItem(root.get());root->setOpen(true);
   selection.setText("Select a row for source details. Repeated asset IDs indicate shared dependencies.",false);
   report=juce::String(sy85::studio::dependencyTreeText(row));
   allocationView.setMultiLine(true,true);allocationView.setReadOnly(true);
   allocationView.setColour(juce::TextEditor::backgroundColourId,StudioLook::bg());
   allocationView.setColour(juce::TextEditor::textColourId,StudioLook::ink());
   allocationView.setText(allocationReport,false);
   for(auto* tab:{&hierarchyTab,&treeTab,&allocationTab})tab->setWantsKeyboardFocus(true);
   copy.onClick=[this]{
    juce::SystemClipboard::copyTextToClipboard(mode==View::allocation?allocationReport:mode==View::hierarchy?hierarchy.report():report);
   };
   hierarchyTab.onClick=[this]{show(View::hierarchy);};
   treeTab.onClick=[this]{show(View::tree);};
   allocationTab.onClick=[this]{show(View::allocation);};
   addAndMakeVisible(heading);addAndMakeVisible(copy);addAndMakeVisible(hierarchyTab);addAndMakeVisible(treeTab);
   addChildComponent(selection);addChildComponent(tree);addChildComponent(allocationView);addChildComponent(hierarchy);
   addChildComponent(allocationTab);allocationTab.setVisible(allocationReport.isNotEmpty());
   hierarchy.onDraftChanged=[this](const sy85::studio::Project& p,bool draft){
    heading.setText(draft?"OFFLINE DRAFT  |  Assignments are local. Audition uses the temporary Voice buffer.":"LOCAL SNAPSHOT  |  Read-only. Archived patches are not verified hardware contents.",juce::dontSendNotification);
    heading.setColour(juce::Label::textColourId,draft?StudioLook::accent():StudioLook::ink());
    if(auto row=sy85::studio::dependencyTree(p)){
     tree.setRootItem(nullptr);root=std::make_unique<Item>(*row,selection,0);
     tree.setRootItem(root.get());root->setOpen(true);
     selection.setText("Select a row for source details. Repeated asset IDs indicate shared dependencies.",false);
     report=juce::String(sy85::studio::dependencyTreeText(*row));
     if(draft)report=report.replace("Local dependency snapshot","OFFLINE draft dependencies");
    }
    allocationReport.clear();
    if(auto plan=sy85::studio::planArrangement(p,p.active))allocationReport=juce::String(sy85::studio::arrangementPlanText(*plan));
    allocationView.setText(allocationReport,false);
    allocationTab.setVisible(allocationReport.isNotEmpty());
    show(mode);
   };
   show(initial);
   setSize(960,620);
  }
  ~Panel()override{tree.setRootItem(nullptr);}
  void show(View next){
   mode=next==View::allocation&&allocationReport.isEmpty()?View::hierarchy:next;
   hierarchyTab.setToggleState(mode==View::hierarchy,juce::dontSendNotification);
   treeTab.setToggleState(mode==View::tree,juce::dontSendNotification);
   allocationTab.setToggleState(mode==View::allocation,juce::dontSendNotification);
   tree.setVisible(mode==View::tree);selection.setVisible(mode==View::tree);
   allocationView.setVisible(mode==View::allocation);hierarchy.setVisible(mode==View::hierarchy);resized();
  }
  void resized()override{
   auto r=getLocalBounds().reduced(12);
   heading.setBounds(r.removeFromTop(32));
   auto bottom=r.removeFromBottom(36);copy.setBounds(bottom.removeFromRight(std::min(165,bottom.getWidth()/3)).reduced(2));
   const int count=allocationTab.isVisible()?3:2;
   hierarchyTab.setBounds(bottom.removeFromLeft(bottom.getWidth()/count).reduced(2));
   treeTab.setBounds(bottom.removeFromLeft(bottom.getWidth()/(count-1)).reduced(2));
   if(allocationTab.isVisible())allocationTab.setBounds(bottom.reduced(2));
   hierarchy.setBounds(r);allocationView.setBounds(r);
   selection.setBounds(r.removeFromBottom(92).reduced(0,4));
   tree.setBounds(r);
  }
 };
 Panel panel;
 bool previewBusy=false;
public:
 explicit DependencyWindow(const sy85::studio::DependencyRow& root,juce::String plan,sy85::studio::Project project,
                           sy85::studio::HierarchySelection selected={},View mode=View::hierarchy)
  :juce::DocumentWindow("SY85 Studio | Asset workspace",StudioLook::bg(),closeButton,false),
   panel(root,std::move(plan),std::move(project),selected,mode){
  setContentNonOwned(&panel,true);setResizable(true,true);setResizeLimits(650,620,1600,1200);
 }
 sy85::studio::HierarchySelection selection()const{return panel.hierarchy.selection();}
 sy85::studio::Kind rootKind()const{return panel.hierarchy.rootKind();}
 View currentView()const{return panel.mode;}
 bool hasDraft()const{return panel.hierarchy.hasDraft();}
 void setLibrary(const sy85::library::Collection& library){panel.hierarchy.setLibrary(library);}
 void setAudition(std::function<void(sy85::studio::Bytes)> action){panel.hierarchy.setAudition(std::move(action));}
 void auditioning(bool busy,juce::String message){
  const bool wasBusy=previewBusy;previewBusy=busy;
  panel.hierarchy.setAuditionBusy(busy);panel.hierarchy.setEnabled(!busy);
  panel.heading.setText(message,juce::dontSendNotification);
  panel.heading.setColour(juce::Label::textColourId,StudioLook::accent());
  // The editor remains blocked during the temporary edit-buffer transaction.
  if(busy&&!wasBusy)enterModalState(false,nullptr,false);
  else if(!busy&&wasBusy)exitModalState(0);
 }
 ~DependencyWindow()override{clearContentComponent();}
 void closeButtonPressed()override{if(!previewBusy)setVisible(false);}
};
