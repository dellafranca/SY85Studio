#pragma once
#include "StudioLook.h"
#include "StudioCore/DependencyTree.h"

// Standalone and plug-in use the same editor-owned modeless snapshot window.
// The window owns only a presentation of immutable imported data; no MIDI,
// processor or edit callbacks.
class DependencyWindow final : public juce::DocumentWindow {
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
  juce::TextButton copy{"Copy dependency tree"}, allocationToggle{"Allocation preview"};
  juce::TextEditor selection, allocationView;
  juce::TreeView tree;
  std::unique_ptr<Item> root;
  juce::String report,allocationReport;
  bool showAllocation=false;
  explicit Panel(const sy85::studio::DependencyRow& row,juce::String plan):allocationReport(std::move(plan)){
   heading.setText("Local snapshot only | Archived candidates are not verified hardware contents.\nReopen to inspect current data. No patch or sample is sent.",juce::dontSendNotification);
   heading.setColour(juce::Label::textColourId,StudioLook::ink());
   heading.setJustificationType(juce::Justification::centredLeft);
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
   copy.onClick=[this]{juce::SystemClipboard::copyTextToClipboard(showAllocation?allocationReport:report);};
   allocationToggle.onClick=[this]{
    showAllocation=!showAllocation;
    allocationToggle.setButtonText(showAllocation?"Dependency tree":"Allocation preview");
    copy.setButtonText(showAllocation?"Copy allocation preview":"Copy dependency tree");
    tree.setVisible(!showAllocation);selection.setVisible(!showAllocation);
    allocationView.setVisible(showAllocation);resized();
   };
   addAndMakeVisible(heading);addAndMakeVisible(copy);addAndMakeVisible(selection);addAndMakeVisible(tree);
   addChildComponent(allocationView);
   if(allocationReport.isNotEmpty())addAndMakeVisible(allocationToggle);
   setSize(880,580);
  }
  ~Panel()override{tree.setRootItem(nullptr);}
  void resized()override{
   auto r=getLocalBounds().reduced(12);
   heading.setBounds(r.removeFromTop(52));
   auto bottom=r.removeFromBottom(36);copy.setBounds(bottom.removeFromRight(205).reduced(2));
   if(allocationToggle.isVisible())allocationToggle.setBounds(bottom.removeFromLeft(205).reduced(2));
   allocationView.setBounds(r);
   selection.setBounds(r.removeFromBottom(92).reduced(0,4));
   tree.setBounds(r);
  }
 };
 Panel panel;
public:
 explicit DependencyWindow(const sy85::studio::DependencyRow& root,juce::String plan={})
  :juce::DocumentWindow("SY85 Studio | Asset dependencies",StudioLook::bg(),closeButton,false),panel(root,std::move(plan)){
  setContentNonOwned(&panel,true);setResizable(true,true);setResizeLimits(560,340,1600,1200);
 }
 ~DependencyWindow()override{clearContentComponent();}
 void closeButtonPressed()override{setVisible(false);}
};
