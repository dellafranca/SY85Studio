#pragma once
#include "HierarchyCard.h"
#include "StudioCore/ContextBrowser.h"

// The left pane follows the graph selection; rows are immutable values, not
// device program numbers. Selecting a row never sends a Program Change.
class ContextBrowserPanel final:public juce::Component,private juce::ListBoxModel {
 using Context=sy85::studio::BrowserContext;
 using Choice=sy85::studio::BrowserChoice;
 using Kind=sy85::studio::BrowserKind;
 Context context;
 juce::Label title,notice;
 juce::TextEditor search;
 juce::ListBox list;
 HierarchyAction import{"Import patch bank..."},save{"Save draft..."},discard{"Discard draft"};
 std::vector<size_t> rows;
 void filter(bool preserveScroll=false){
  const auto y=list.getViewport()->getViewPositionY();
  rows.clear();int current=-1;
  for(size_t i=0;i<context.choices.size();++i){
   const auto& c=context.choices[i];
   if(!sy85::library::matches(c.name+" "+c.detail,search.getText().toStdString()))continue;
   if(c.current)current=int(rows.size());
   rows.push_back(i);
  }
  list.updateContent();list.deselectAllRows();if(current>=0)list.selectRow(current,preserveScroll);
  if(preserveScroll)list.getViewport()->setViewPosition(0,y);
  list.repaint();
 }
 int getNumRows()override{return int(rows.size());}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected)override{
  if(row<0||size_t(row)>=rows.size())return;
  const auto& c=context.choices[rows[size_t(row)]];
  StudioLook::paintListRow(g,w,h,selected||c.current,row%2!=0);
  auto r=juce::Rectangle<int>(8,1,std::max(0,w-16),h-2);
  g.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));g.setColour(StudioLook::ink());
  g.drawFittedText(juce::String(c.name)+(c.current?"  [current]":""),r.removeFromTop(22),juce::Justification::centredLeft,1);
  g.setFont(StudioLook::panelFont(12.0f));g.setColour(StudioLook::muted());
  g.drawFittedText(juce::String(c.detail),r,juce::Justification::centredLeft,1);
 }
 void choose(int row){
  if(context.busy||row<0||size_t(row)>=rows.size()||!onChoose)return;
  auto choice=context.choices[rows[size_t(row)]];
  if(!choice.current||context.draft)onChoose(context,choice);
 }
 void listBoxItemClicked(int row,const juce::MouseEvent&)override{choose(row);}
 void returnKeyPressed(int row)override{choose(row);}
public:
 std::function<void(const Context&,const Choice&)> onChoose;
 std::function<void()> onImport,onSave,onDiscard;
 ContextBrowserPanel(){
  title.setColour(juce::Label::textColourId,StudioLook::ink());title.setFont(StudioLook::panelFont(17.0f,juce::Font::bold));
  notice.setColour(juce::Label::textColourId,StudioLook::muted());notice.setFont(StudioLook::panelFont(12.0f));
  search.setTextToShowWhenEmpty("Search available choices",StudioLook::muted());
  search.onTextChange=[this]{filter();};
  list.setModel(this);list.setRowHeight(43);list.setColour(juce::ListBox::backgroundColourId,StudioLook::bg());
  for(auto* c:std::initializer_list<juce::Component*>{&title,&notice,&search,&list,&import,&save,&discard})addAndMakeVisible(c);
  import.onClick=[this]{if(onImport)onImport();};
  save.onClick=[this]{if(onSave)onSave();};
  discard.onClick=[this]{if(onDiscard)onDiscard();};
 }
 ~ContextBrowserPanel()override{list.setModel(nullptr);}
 void addNavigationListener(juce::KeyListener* l){addKeyListener(l);list.addKeyListener(l);}
 void removeNavigationListener(juce::KeyListener* l){removeKeyListener(l);list.removeKeyListener(l);}
 bool contextual()const{return context.kind!=Kind::native;}
 void setContext(Context next){
  if(next==context)return;
  const bool same=next.kind==context.kind&&next.root==context.root&&next.selection==context.selection;
  context=std::move(next);
  if(!same)search.setText({},false);
  title.setText(juce::String(context.title),juce::dontSendNotification);
  setNotice(juce::String(context.notice));
  import.setVisible(context.kind==Kind::instruments||context.kind==Kind::voices);
  save.setVisible(context.draft);discard.setVisible(context.draft);
  list.setEnabled(!context.busy);import.setEnabled(!context.busy&&!context.audition);save.setEnabled(!context.busy&&!context.audition);discard.setEnabled(!context.busy&&!context.audition);
  search.setVisible(!context.choices.empty());
  resized();filter(same);
 }
 void setNotice(juce::String text){notice.setText(text,juce::dontSendNotification);notice.setTooltip(text);}
 void resized()override{
  auto r=getLocalBounds().reduced(8);title.setBounds(r.removeFromTop(30));
  if(search.isVisible())search.setBounds(r.removeFromTop(32).reduced(0,2));
  notice.setBounds(r.removeFromBottom(54));
  if(save.isVisible()){auto line=r.removeFromBottom(35);save.setBounds(line.removeFromLeft(line.getWidth()/2).reduced(2));discard.setBounds(line.reduced(2));}
  if(import.isVisible())import.setBounds(r.removeFromBottom(35).reduced(0,2));
  list.setBounds(r.reduced(0,4));
 }
};
