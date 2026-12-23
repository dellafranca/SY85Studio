#pragma once
#include "PatchLibrary.h"
#include "StudioLook.h"
#include <functional>
#include <optional>
namespace sy85::ui {
class LibrarianPanel final : public juce::Component, private juce::ListBoxModel {
 library::Collection& collection;
 juce::ComboBox bankView,destination;
 juce::TextEditor searchBox,newName;
 juce::TextButton importButton{"Import bank SYX"},openButton{"Open library"},saveButton{"Save library"},newBank{"New bank"},capture{"Add current patch"},copy{"Copy to bank"},remove{"Remove from library"},stage{"Load to edit buffer"},exportPatch{"Export patch"},exportBank{"Export bank"};
 juce::Label details,status;
 juce::Rectangle<int> columns;
 juce::ListBox results{"Patch library",nullptr};
 std::vector<library::Row> rows;
 std::unique_ptr<juce::FileChooser> chooser;
 bool canCapture=false,busy=false;
 int view()const{return bankView.getSelectedId()-2;}
 int target()const{return destination.getSelectedId()-1;}
 std::optional<library::Row> selection()const{const auto i=results.getSelectedRow();if(i<0||size_t(i)>=rows.size())return {};return rows[size_t(i)];}
 void message(const juce::String& s){status.setText(s,juce::dontSendNotification);}
 void updateButtons(){
  auto row=selection();bool selected=row.has_value();bool targetOk=target()>=0&&size_t(target())<collection.banks().size();
  capture.setEnabled(targetOk&&canCapture&&!busy);copy.setEnabled(targetOk&&selected&&size_t(target())!=row->bank);
  remove.setEnabled(selected);exportPatch.setEnabled(selected);
  stage.setEnabled(selected&&!busy&&collection.at(*row).editable);
  exportBank.setEnabled(view()>=0&&size_t(view())<collection.banks().size()&&!collection.banks()[size_t(view())].entries.empty());
  details.setText(selected?juce::String(collection.at(*row).name)+"  |  "+juce::String(patches::category(collection.at(*row).name))+"  |  "+juce::String(collection.at(*row).status)+(collection.at(*row).editable?(busy?"  |  Wait for MIDI transfer":"  |  Load to edit buffer (offline if disconnected)"):"  |  Raw export only"):juce::String(int(rows.size()))+" matching patches  |  Select a patch",juce::dontSendNotification);
 }
 void refreshRows(){results.deselectAllRows();rows=collection.search(searchBox.getText().toStdString(),view());results.updateContent();if(!rows.empty())results.scrollToEnsureRowIsOnscreen(0);results.repaint();updateButtons();}
 void refreshBanks(int selectedView=-1,int selectedTarget=-1){
  bankView.clear(juce::dontSendNotification);destination.clear(juce::dontSendNotification);bankView.addItem("All banks",1);
  for(size_t i=0;i<collection.banks().size();++i){auto name=juce::String(collection.banks()[i].name);bankView.addItem(name,int(i)+2);destination.addItem(name,int(i)+1);}
  bankView.setSelectedId(selectedView>=0?selectedView+2:1,juce::dontSendNotification);
  if(!collection.banks().empty())destination.setSelectedId(selectedTarget>=0?selectedTarget+1:1,juce::dontSendNotification);
  refreshRows();
 }
 template<class F>void perform(F f){try{f();}catch(const std::exception& e){message(juce::String(e.what()));}}
 int getNumRows() override{return int(rows.size());}
 void selectedRowsChanged(int) override{updateButtons();}
 void listBoxItemDoubleClicked(int row,const juce::MouseEvent&) override{if(row==results.getSelectedRow())loadSelected();}
 void returnKeyPressed(int row) override{if(row==results.getSelectedRow())loadSelected();}
 void loadSelected(){if(auto r=selection())if(!busy&&collection.at(*r).editable&&onLoad&&onLoad(collection.at(*r).raw))message("Load requested | Edit buffer only; disconnected loads stay local");}
 void paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool selected) override{
  if(row<0||size_t(row)>=rows.size())return;auto r=rows[size_t(row)];const auto& e=collection.at(r);
  StudioLook::paintListRow(g,width,height,selected,row%2!=0);
  g.setFont(StudioLook::panelFont(15.5f,juce::Font::bold));g.setColour(StudioLook::ink());
  auto c=juce::Rectangle<int>(8,0,width-16,height);
  auto draw=[&](const juce::String& s,int w){g.drawText(s,c.removeFromLeft(w).reduced(3,0),juce::Justification::centredLeft,true);};
  draw(juce::String(e.name),width/5);
  g.setFont(StudioLook::panelFont(14.5f));g.setColour(StudioLook::muted());draw(juce::String(collection.banks()[r.bank].name),width/5);draw(juce::String(e.kind),width/8);draw(juce::String(e.address),width/10);
  draw(juce::String(e.wave),width/5);
  g.setColour(e.editable?StudioLook::ready():StudioLook::muted());g.drawText(e.editable?"Editable":"Archive only",c,juce::Justification::centredLeft,true);
 }
 void saveBytes(library::Bytes raw,juce::String suggested,bool isLibrary){
  if(raw.empty())return;
  auto extension=isLibrary?".sy85lib":".syx";
  auto file=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(juce::File::createLegalFileName(suggested)+extension);
  chooser=std::make_unique<juce::FileChooser>(isLibrary?"Save patch library":"Export original SysEx bytes",file,juce::String("*")+extension);
  chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,
   [safe=juce::Component::SafePointer<LibrarianPanel>(this),raw=std::move(raw),ext=juce::String(extension)](const juce::FileChooser& fc){
    if(!safe)return;auto file=fc.getResult();if(file==juce::File{})return;file=file.withFileExtension(ext);
    safe->message(file.replaceWithData(raw.data(),raw.size())?"Saved "+file.getFileName():"Save failed");
   });
 }
 void openCollection(){
  chooser=std::make_unique<juce::FileChooser>("Open saved library (merge)",juce::File{},"*.sy85lib");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<LibrarianPanel>(this)](const juce::FileChooser& fc){
   if(!safe)return;auto file=fc.getResult();if(!file.existsAsFile())return;
   safe->perform([&]{juce::MemoryBlock b;if(file.getSize()<=0||file.getSize()>juce::int64(library::Collection::maxCollectionBytes)||!file.loadFileAsData(b))throw std::runtime_error("Unable to read bounded library file");
    auto incoming=library::Collection::deserialize({static_cast<const uint8_t*>(b.getData()),b.getSize()});safe->collection.merge(incoming);safe->refreshBanks();safe->message("Opened "+file.getFileName()+" - banks merged locally");});
  });
 }
public:
 std::function<bool(std::span<const uint8_t>)> onStage,onLoad;
 std::function<library::Bytes()> onCapture;
 explicit LibrarianPanel(library::Collection& c):collection(c){
  for(auto* p:std::initializer_list<juce::Component*>{&bankView,&destination,&searchBox,&newName,&importButton,&openButton,&saveButton,&newBank,&capture,&copy,&remove,&stage,&exportPatch,&exportBank,&details,&status,&results})addAndMakeVisible(p);
  searchBox.setFont(StudioLook::panelFont(15.0f));searchBox.setTextToShowWhenEmpty("Search name, category, bank or waveform",StudioLook::muted());
  newName.setFont(StudioLook::panelFont(15.0f));newName.setTextToShowWhenEmpty("New bank name",StudioLook::muted());newName.setInputRestrictions(int(library::maxName));
  destination.setTextWhenNothingSelected("Destination bank");destination.setTooltip("Destination for Add current patch and Copy to bank");
  details.setFont(StudioLook::panelFont(14.0f,juce::Font::bold));status.setFont(StudioLook::panelFont(13.0f));status.setColour(juce::Label::textColourId,StudioLook::muted());
  results.setRowHeight(28);results.setColour(juce::ListBox::backgroundColourId,StudioLook::bg());results.setColour(juce::ListBox::outlineColourId,StudioLook::edge());results.setOutlineThickness(1);results.setModel(this);
  searchBox.onTextChange=[this]{refreshRows();};bankView.onChange=[this]{refreshRows();};destination.onChange=[this]{updateButtons();};
  importButton.onClick=[this]{importSyx(false);};openButton.onClick=[this]{openCollection();};saveButton.onClick=[this]{perform([&]{saveBytes(collection.serialize(),"SY85 Library",true);});};
  newBank.onClick=[this]{perform([&]{auto i=collection.create(newName.getText().trim().toStdString());newName.clear();searchBox.clear();refreshBanks(int(i),int(i));message("Bank created locally | Save library to keep");});};
  capture.onClick=[this]{perform([&]{if(busy||target()<0||!onCapture)return;auto raw=onCapture();if(raw.empty())return;collection.add(size_t(target()),raw);refreshRows();message("Current patch captured | Save library to keep");});};
  copy.onClick=[this]{perform([&]{if(auto r=selection()){if(target()<0||size_t(target())==r->bank)return;collection.copy(*r,size_t(target()));refreshRows();message("Copied exact frame | Save library to keep");}});};
  remove.onClick=[this]{perform([&]{if(auto r=selection()){collection.remove(*r);refreshRows();message("Removed locally | saved files unchanged until Save library");}});};
  stage.onClick=[this]{loadSelected();};
  exportPatch.onClick=[this]{perform([&]{if(auto r=selection()){auto& e=collection.at(*r);saveBytes(e.raw,juce::String(e.name),false);}});};
  exportBank.onClick=[this]{perform([&]{if(view()>=0){auto& b=collection.banks().at(size_t(view()));saveBytes(library::exportBank(b),juce::String(b.name),false);}});};
  refreshBanks();message("Banks are local to this instance. Save library to keep changes after closing the project.");
 }
 ~LibrarianPanel() override{results.setModel(nullptr);chooser.reset();}
 void refreshFromModel(){refreshBanks(view(),target());}
 void setContext(bool loaded,bool transferBusy){if(canCapture==loaded&&busy==transferBusy)return;canCapture=loaded;busy=transferBusy;updateButtons();}
 void importSyx(bool stageSingle){
  chooser=std::make_unique<juce::FileChooser>("Import SY85 SysEx bank",juce::File{},"*.syx");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<LibrarianPanel>(this),stageSingle](const juce::FileChooser& fc){
   if(!safe)return;auto file=fc.getResult();if(!file.existsAsFile())return;
   safe->perform([&]{juce::MemoryBlock b;if(file.getSize()<=0||file.getSize()>juce::int64(library::maxBytes)||!file.loadFileAsData(b))throw std::runtime_error("Unable to read bounded SYX file");
    auto i=safe->collection.import(file.getFileNameWithoutExtension().toStdString(),{static_cast<const uint8_t*>(b.getData()),b.getSize()});
    safe->searchBox.clear();safe->refreshBanks(int(i),int(i));const auto& bank=safe->collection.banks()[i];
    auto editable=std::count_if(bank.entries.begin(),bank.entries.end(),[](const auto& e){return e.editable;});
    safe->message("Imported "+juce::String(int(bank.entries.size()))+" frames | "+juce::String(int(editable))+" editable | originals retained");
    if(stageSingle&&bank.entries.size()==1&&bank.entries[0].editable&&!safe->busy&&safe->onStage&&safe->onStage(bank.entries[0].raw))safe->message("Single patch imported locally. Double-click the patch to load on the SY85.");
   });
  });
 }
 void paint(juce::Graphics& g) override{StudioLook::paintRecess(g,getLocalBounds().toFloat());
  if(!columns.isEmpty()){
   g.setColour(StudioLook::muted());g.setFont(StudioLook::panelFont(13.5f,juce::Font::bold));auto c=columns.reduced(8,0);const int w=columns.getWidth();
   auto label=[&](const char* t,int n){g.drawText(t,c.removeFromLeft(n).reduced(3,0),juce::Justification::centredLeft);};
   label("Voice / patch",w/5);label("Bank",w/5);label("Type",w/8);label("Address",w/10);label("Waveform",w/5);g.drawText("Status",c,juce::Justification::centredLeft);
  }
 }
 void resized() override{
  auto r=getLocalBounds().reduced(9);
  auto a=r.removeFromTop(33);bankView.setBounds(a.removeFromLeft(180).reduced(2));saveButton.setBounds(a.removeFromRight(110).reduced(2));openButton.setBounds(a.removeFromRight(110).reduced(2));importButton.setBounds(a.removeFromRight(134).reduced(2));searchBox.setBounds(a.reduced(2));
  auto b=r.removeFromTop(33);newName.setBounds(b.removeFromLeft(150).reduced(2));newBank.setBounds(b.removeFromLeft(95).reduced(2));remove.setBounds(b.removeFromRight(148).reduced(2));copy.setBounds(b.removeFromRight(118).reduced(2));capture.setBounds(b.removeFromRight(140).reduced(2));destination.setBounds(b.reduced(2));
  status.setBounds(r.removeFromBottom(32).reduced(2,0));auto bottom=r.removeFromBottom(44);exportBank.setBounds(bottom.removeFromRight(110).reduced(2));exportPatch.setBounds(bottom.removeFromRight(110).reduced(2));stage.setBounds(bottom.removeFromRight(165).reduced(2));details.setBounds(bottom.reduced(2));
  columns=r.removeFromTop(20).reduced(2,0);results.setBounds(r.reduced(2,3));
 }
};
}
