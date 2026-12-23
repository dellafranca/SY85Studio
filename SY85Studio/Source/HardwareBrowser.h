#pragma once
#include "BrowserScope.h"
#include "SongCatalog.h"
#include "PatchLibrary.h"
#include "StudioLook.h"
#include <functional>
#include <array>
#include <utility>
namespace sy85::ui {
class HardwareBrowser final : public juce::Component, private juce::ListBoxModel {
 juce::ComboBox bank,category,channel;
 juce::TextEditor search;
 juce::TextButton previous{"< Previous"},next{"Next >"},libraryButton{"My library"};
 juce::Label detail,status;
 juce::Rectangle<int> tableHeader;
 juce::ListBox list{"SY85 hardware slots",nullptr};
 std::vector<size_t> rows;
 bool connected=false,busy=false,libraryBlocked=false,refreshing=false,performanceScope=false,songScope=false,scanReady=false;
 multi::SongNames songNames{};
 int songTarget=0;
 juce::String songName(int i)const{return songNames[i]?songNames[i]->empty()?juce::String("(unnamed)"):juce::String(*songNames[i]):juce::String("Not read");}
 int selected()const{return list.getSelectedRow();}
 const patches::FactorySlot* current()const{int n=selected();return !songScope&&n>=0&&size_t(n)<rows.size()?&patches::factory[rows[size_t(n)]]:nullptr;}
 bool permitted(const patches::FactorySlot& s)const{return connected&&!busy&&!s.drum;}
 void loadCurrent(){
  if(songScope){int i=selected();if(!busy&&i>=0&&size_t(i)<rows.size()&&onChooseSong)onChooseSong(int(rows[i]));return;}
  if(auto* s=current())if(permitted(*s)&&onLoad){
   auto p=ProgramSelect{s->performance,s->bank,s->program,uint8_t(channel.getSelectedId())};
   if(onLoad(p)){setMessage("Selecting "+juce::String(patches::bankLabel(*s))+" "+juce::String(patches::slot(s->program))+" | Receiving actual patch...");}
  }
 }
 bool step(int delta){
  if(busy||(!songScope&&!connected))return false;
  auto i=patches::adjacentBrowserRow(rows,selected(),delta,songScope);
  if(!i)return false;
  list.selectRow(*i);list.scrollToEnsureRowIsOnscreen(*i);loadCurrent();return true;
 }
 void update(){
  auto* s=current();int i=selected();bool can=connected&&!busy;
  if(songScope){
   bool chosen=i>=0&&size_t(i)<rows.size();
   previous.setEnabled(!busy&&patches::adjacentBrowserRow(rows,i,-1,true).has_value());next.setEnabled(!busy&&patches::adjacentBrowserRow(rows,i,1,true).has_value());
   libraryButton.setEnabled(scanReady&&!busy);detail.setText(chosen?"Song "+juce::String(int(rows[i])+1)+" | "+songName(int(rows[i])):"10 Song slots | Select a target",juce::dontSendNotification);return;
  }
  libraryButton.setEnabled(!busy&&!libraryBlocked);
  previous.setEnabled(can&&patches::adjacentBrowserRow(rows,i,-1,false).has_value());next.setEnabled(can&&patches::adjacentBrowserRow(rows,i,1,false).has_value());
  if(s)detail.setText(juce::String(s->name)+"  |  "+juce::String(patches::description(*s))+(s->drum?"  |  Drum editor not supported":""),juce::dontSendNotification);
  else detail.setText(juce::String(int(rows.size()))+" patches  |  Select a slot",juce::dontSendNotification);
 }
 void refresh(){
  juce::ScopedValueSetter<bool> guard(refreshing,true);
  if(songScope){
   rows.clear();for(int i=0;i<multi::songs;++i)if(library::matches(("Song "+juce::String(i+1)+" "+songName(i)).toStdString(),search.getText().toStdString()))rows.push_back(size_t(i));
   list.deselectAllRows();list.updateContent();
   for(int i=0;i<int(rows.size());++i)if(int(rows[i])==songTarget){list.selectRow(i);break;}
   list.repaint();update();return;
  }
  const auto* old=current();rows.clear();int filter=bank.getSelectedId(),cat=category.getSelectedId();
  for(size_t i=0;i<std::size(patches::factory);++i){
   const auto& s=patches::factory[i];bool ok=patches::inBrowserScope(s,performanceScope,filter);
   if(!ok||(cat>1&&patches::category(s.name)!=patches::categories[cat-2].label))continue;
   if(library::matches(std::string(s.name)+" "+patches::bankLabel(s)+" "+patches::slot(s.program)+" "+patches::description(s),search.getText().toStdString()))rows.push_back(i);
  }
  list.deselectAllRows();list.updateContent();
  if(old){auto it=std::find(rows.begin(),rows.end(),size_t(old-patches::factory));if(it!=rows.end())list.selectRow(int(it-rows.begin()));}
  list.repaint();update();
 }
 int getNumRows() override{return int(rows.size());}
 void selectedRowsChanged(int)override{update();}
 void listBoxItemClicked(int row,const juce::MouseEvent&)override{if(!refreshing&&row>=0&&size_t(row)<rows.size()){list.selectRow(row);loadCurrent();}}
 void returnKeyPressed(int row)override{if(row==selected())loadCurrent();}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool sel)override{
  if(row<0||size_t(row)>=rows.size())return;
  if(songScope){
   int i=int(rows[size_t(row)]);StudioLook::paintListRow(g,w,h,sel,row%2!=0);
   auto r=juce::Rectangle<int>(6,0,w-12,h);
   g.setFont(StudioLook::numberFont(12.0f));g.setColour(StudioLook::muted());g.drawFittedText("SONG "+juce::String(i+1),r.removeFromLeft(72),juce::Justification::centredLeft,1);
   g.setFont(StudioLook::panelFont(16.0f,juce::Font::bold));g.setColour(songNames[i]?StudioLook::ink():StudioLook::muted());g.drawFittedText(songName(i),r.reduced(2,0),juce::Justification::centredLeft,1);return;
  }
  const auto& s=patches::factory[rows[size_t(row)]];
  StudioLook::paintListRow(g,w,h,sel,row%2!=0);
  auto r=juce::Rectangle<int>(6,0,w-12,h);
  if(getWidth()<520){
   auto primary=r.removeFromTop(21);
   g.setColour(StudioLook::muted());g.setFont(StudioLook::numberFont(11.5f));
   g.drawFittedText(juce::String(s.performance?performanceBankLabel(s.bank):compactVoiceBankLabel(s.bank))+" "+juce::String(patches::slot(s.program)),primary.removeFromLeft(s.performance?86:83).reduced(2,0),juce::Justification::centredLeft,1);
   g.setColour(StudioLook::ink());g.setFont(StudioLook::panelFont(16.0f,juce::Font::bold));g.drawFittedText(s.name,primary.reduced(2,0),juce::Justification::centredLeft,1);
   g.setColour(StudioLook::accent());g.setFont(StudioLook::panelFont(12.5f));
   g.drawFittedText(juce::String(patches::category(s.name))+" | "+juce::String(patches::waveLabel(s)),r.reduced(3,0),juce::Justification::centredLeft,1);
   return;
  }
  auto draw=[&](const juce::String& t,int width,juce::Colour col){g.setColour(col);g.drawText(t,r.removeFromLeft(width).reduced(4,0),juce::Justification::centredLeft,true);};
  g.setFont(StudioLook::numberFont(12.0f));draw(juce::String(patches::bankLabel(s))+" "+juce::String(patches::slot(s.program)),w/5,StudioLook::muted());
  g.setFont(StudioLook::panelFont(16.5f,juce::Font::bold));draw(s.name,w/5,StudioLook::ink());g.setFont(StudioLook::panelFont(15.0f));
  draw(juce::String(patches::category(s.name)),w/4,StudioLook::accent());draw(juce::String(patches::waveLabel(s)),r.getWidth(),StudioLook::muted());
 }
 void configureBanks(){
  bank.clear(juce::dontSendNotification);
  if(songScope){bank.addItem("All Songs",1);bank.setSelectedId(1,juce::dontSendNotification);return;}
  bank.addItem(performanceScope?"All performances":"All voices",1);
  for(int i=0;i<(performanceScope?2:4);++i)bank.addItem(juce::String(performanceScope?performanceBankLabel(i):voiceBankLabel(i)),i+2);
  bank.setSelectedId(1,juce::dontSendNotification);
 }
public:
 void setScope(bool performance){
  if(!songScope&&performanceScope==performance)return;
  songScope=false;libraryButton.setVisible(true);detail.setVisible(true);rows.clear();list.deselectAllRows();list.setEnabled(true);bank.setEnabled(true);category.setEnabled(true);channel.setEnabled(true);bank.setVisible(true);category.setVisible(true);channel.setVisible(true);libraryButton.setButtonText("My library");libraryButton.setTooltip("");
  performanceScope=performance;search.setText("",false);category.setSelectedId(1,juce::dontSendNotification);
  list.deselectAllRows();configureBanks();refresh();
  search.setTextToShowWhenEmpty(performance?"Search Performance or slot":"Search voice, wave or slot",StudioLook::muted());
  setMessage(performance?"Performance slots | Click to load and receive actual layers":"Voice slots | Click to load and receive actual voice");resized();
 }
 void setSongScope(int target){
  songScope=true;libraryButton.setVisible(false);detail.setVisible(false);songTarget=target;rows.clear();list.deselectAllRows();search.setText("",false);
  configureBanks();bank.setEnabled(false);category.setEnabled(false);channel.setEnabled(false);bank.setVisible(false);category.setVisible(false);channel.setVisible(false);
  
  libraryButton.setButtonText("Read Songs");libraryButton.setTooltip("Read all ten numbered Song names without editing or selecting them; available while the live mixer is settled");
  search.setTextToShowWhenEmpty("Search Song name or number",StudioLook::muted());refresh();
  setMessage("Stop sequencer | Click a Song to select and read mixer | Confirm LCD before live editing");resized();
 }
 void setSongNames(const multi::SongNames& names){if(names==songNames)return;songNames=names;if(songScope)refresh();}
 void followSong(int target){
  if(!songScope)return;
  if(songTarget!=target){songTarget=target;refresh();return;}
  auto it=std::find(rows.begin(),rows.end(),size_t(target));
  if(it!=rows.end()&&selected()!=int(it-rows.begin()))list.selectRow(int(it-rows.begin()));
 }
 void allowSongScan(bool ready){if(ready==scanReady)return;scanReady=ready;if(songScope)update();}
 // Use the same filtered list, drum exclusion and explicit program path
 // as the Previous/Next buttons. No new MIDI command path.
 bool navigateShortcut(int delta){
  if(!isEnabled()||!connected||busy||rows.empty()||(delta!=-1&&delta!=1))return false;
  return step(delta);
 }
 void setShortcutHints(bool standalone){
  previous.setTooltip(standalone?"Previous patch (Alt+Left)":"Previous patch (Alt+Left if host forwards keys)");
  next.setTooltip(standalone?"Next patch (Alt+Right)":"Next patch (Alt+Right if host forwards keys)");
 }
 void addNavigationListener(juce::KeyListener* listener){
  list.setWantsKeyboardFocus(true);list.setMouseClickGrabsKeyboardFocus(true);list.addKeyListener(listener);
 }
 void removeNavigationListener(juce::KeyListener* listener){list.removeKeyListener(listener);}
 int receiveChannel()const{return channel.getSelectedId();}
 void clearSelection(){list.deselectAllRows();update();}
 void followSelection(ProgramSelect p){
  setScope(p.performance);
  if(std::none_of(rows.begin(),rows.end(),[&](size_t i){const auto& x=patches::factory[i];return x.performance==p.performance&&x.bank==p.bank&&x.program==p.slot;})){
   search.setText("",false);category.setSelectedId(1,juce::dontSendNotification);configureBanks();refresh();
  }
  list.deselectAllRows();
  for(size_t i=0;i<rows.size();++i){const auto& s=patches::factory[rows[i]];
   if(s.performance==p.performance&&s.bank==p.bank&&s.program==p.slot){list.selectRow(int(i));list.scrollToEnsureRowIsOnscreen(int(i));break;}}
  setMessage("Hardware selected | Receiving actual patch...");
 }
 std::function<void()> onChannelChange;
 std::function<bool(ProgramSelect)> onLoad;
 std::function<void()> onLibrary,onScanSongs;
 std::function<void(int)> onChooseSong;
 HardwareBrowser(){
  for(auto* c:std::initializer_list<juce::Component*>{&bank,&category,&channel,&search,&previous,&next,&libraryButton,&detail,&status,&list})addAndMakeVisible(c);
  configureBanks();
  category.addItem("All categories",1);for(size_t i=0;i<std::size(patches::categories);++i)category.addItem(juce::String(patches::categories[i].label.data()),int(i)+2);category.setSelectedId(1,juce::dontSendNotification);
  for(int i=1;i<=16;++i)channel.addItem("Ch "+juce::String(i),i);channel.setSelectedId(1,juce::dontSendNotification);channel.setTooltip("SY85 basic MIDI receive channel, not the SysEx device number. MIDI 2 PC should be drct.");
  search.setFont(StudioLook::panelFont(15.0f));search.setTextToShowWhenEmpty("Search voice, wave or slot",StudioLook::muted());
  detail.setFont(StudioLook::panelFont(15.0f,juce::Font::bold));status.setColour(juce::Label::textColourId,StudioLook::muted());status.setFont(StudioLook::panelFont(13.0f));
  list.setRowHeight(29);list.setModel(this);list.setColour(juce::ListBox::backgroundColourId,StudioLook::bg());list.setColour(juce::ListBox::outlineColourId,StudioLook::edge());list.setOutlineThickness(1);
  channel.onChange=[this]{if(onChannelChange)onChannelChange();};bank.onChange=[this]{refresh();};category.onChange=[this]{refresh();};search.onTextChange=[this]{refresh();};
  previous.onClick=[this]{step(-1);};next.onClick=[this]{step(1);};libraryButton.onClick=[this]{if(songScope){if(onScanSongs)onScanSongs();}else if(onLibrary)onLibrary();};
  setMessage("Click to load on SY85. Factory names are for reference. MIDI 2 PC = drct.");refresh();
 }
 ~HardwareBrowser()override{list.setModel(nullptr);}
 void setContext(bool ready,bool transfer,bool blockLibrary=false){if(songScope)list.setEnabled(!transfer);if(connected==ready&&busy==transfer&&libraryBlocked==blockLibrary)return;connected=ready;busy=transfer;libraryBlocked=blockLibrary;update();}
 void setMessage(juce::String msg){status.setText(msg,juce::dontSendNotification);}
 void paint(juce::Graphics& g)override{
  StudioLook::paintRecess(g,getLocalBounds().toFloat());
  if(tableHeader.isEmpty())return;
  auto r=tableHeader;g.setColour(StudioLook::bg());g.fillRoundedRectangle(r.toFloat(),3.0f);
  g.setColour(StudioLook::edge().withAlpha(.55f));g.drawHorizontalLine(r.getBottom()-1,float(r.getX()),float(r.getRight()));
  g.setFont(StudioLook::panelFont(13.0f,juce::Font::bold));g.setColour(StudioLook::muted());
  const int w=std::max(0,r.getWidth()-16);r.reduce(6,0);
  if(songScope){g.drawText("SONG / NAME",r,juce::Justification::centredLeft);return;}
  for(auto item:std::array<std::pair<const char*,int>,4>{{{"LOCATION",w/5},{"PATCH",w/5},{"CATEGORY",w/4},{performanceScope?"LAYERS":"WAVEFORM",w-w/5-w/5-w/4}}})
   g.drawFittedText(item.first,r.removeFromLeft(item.second).reduced(4,0),juce::Justification::centredLeft,1);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(9);
  if(getWidth()<520){
   list.setRowHeight(36);
   search.setBounds(r.removeFromTop(32).reduced(1));
   if(!songScope){auto filters=r.removeFromTop(32);bank.setBounds(filters.removeFromLeft(filters.getWidth()*2/3).reduced(1));channel.setBounds(filters.reduced(1));
   category.setBounds(r.removeFromTop(32).reduced(1));}
   status.setBounds(r.removeFromBottom(62).reduced(2));if(!songScope){detail.setBounds(r.removeFromBottom(46).reduced(2));
   auto actions=r.removeFromBottom(32);libraryButton.setBounds(actions.reduced(1));}
   auto stepper=r.removeFromBottom(32);previous.setBounds(stepper.removeFromLeft(stepper.getWidth()/2).reduced(1));next.setBounds(stepper.reduced(1));
   tableHeader={};list.setBounds(r.reduced(1,2));repaint();return;
  }
  list.setRowHeight(29);auto top=r.removeFromTop(34);
  if(!songScope){bank.setBounds(top.removeFromLeft(162).reduced(2));category.setBounds(top.removeFromLeft(158).reduced(2));}if(!songScope)libraryButton.setBounds(top.removeFromRight(108).reduced(2));if(!songScope)channel.setBounds(top.removeFromRight(78).reduced(2));search.setBounds(top.reduced(2));
  status.setBounds(r.removeFromBottom(24).reduced(3,1));auto bottom=r.removeFromBottom(36);next.setBounds(bottom.removeFromRight(86).reduced(2));previous.setBounds(bottom.removeFromRight(100).reduced(2));detail.setBounds(bottom.reduced(2));tableHeader=r.removeFromTop(20).reduced(2,0);list.setBounds(r.reduced(2,1));
 }
};
}
