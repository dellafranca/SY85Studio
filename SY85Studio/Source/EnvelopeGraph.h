#pragma once
#include "EnvelopeModel.h"
#include "StudioLook.h"
#include <functional>
namespace sy85::ui {
// Message-thread component; drawing never changes a patch or sends a command.
class EnvelopeGraph final : public juce::Component {
 struct Handle {int parameter=-1,value=0;bool rate=false;juce::Rectangle<float> hit;float pixels=1;};
 struct Drag {Handle handle;juce::Point<float> origin;int last;};
 eg::Kind kind=eg::Kind::none;
 std::optional<eg::Shape> model;
 std::optional<Drag> drag;
 int selected=-1;
 std::vector<Handle> handles;
 static juce::String str(std::string_view s){return juce::String::fromUTF8(s.data(),int(s.size()));}
 void drawPhase(juce::Graphics& g,const eg::Phase& phase,juce::Rectangle<float> area,bool release){
  const auto xs=eg::positions(phase);
  if(phase.points.empty()||xs.size()!=phase.points.size())return;
  const auto title=release?(kind==eg::Kind::amplitude?"KEY OFF (from L3 example)":"KEY OFF"):"KEY HELD";
  g.setFont(StudioLook::panelFont(12.5f,juce::Font::bold));g.setColour(StudioLook::muted());
  g.drawText(title,area.removeFromTop(17).toNearestInt(),juce::Justification::centredLeft);
  auto rateRow=area.removeFromBottom(28);
  auto plot=area.reduced(10.f,13.f);
  if(plot.getWidth()<40||plot.getHeight()<20)return;
  for(int i=0;i<=4;++i){
   float y=plot.getY()+plot.getHeight()*float(i)/4;
   g.setColour(StudioLook::edge().withAlpha(i==2?0.7f:0.32f));
   g.drawHorizontalLine(int(y),plot.getX(),plot.getRight());
  }
  std::vector<juce::Point<float>> points;
  for(std::size_t i=0;i<phase.points.size();++i)
   points.push_back({plot.getX()+plot.getWidth()*xs[i],plot.getBottom()-plot.getHeight()*phase.points[i].level()});
  juce::Path path;path.startNewSubPath(points[0]);
  for(std::size_t i=1;i<points.size();++i)path.lineTo(points[i]);
  g.setColour(release?StudioLook::ready():StudioLook::accent());
  g.strokePath(path,juce::PathStrokeType(2.2f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
  if(!release&&kind==eg::Kind::amplitude&&points.size()>1){
   // Alternative hold-mode first segment; actual attack/hold bit isn't mapped.
   const float dash[]={4.f,3.f};g.setColour(StudioLook::muted());
   g.drawDashedLine(juce::Line<float>(points[0].x,points[1].y,points[1].x,points[1].y),dash,2,1.2f);
   g.drawDashedLine(juce::Line<float>(points[0].x,points[0].y,points[0].x,points[1].y),dash,2,1.2f);
  }
  for(std::size_t i=0;i<points.size();++i){
   const auto p=phase.points[i];auto xy=points[i];
   auto circle=juce::Rectangle<float>(p.editable()?12.f:8.f,p.editable()?12.f:8.f).withCentre(xy);
   bool active=p.editable()&&p.parameter==selected;
   g.setColour(active?StudioLook::ready():p.editable()?StudioLook::accent():StudioLook::edge());g.fillEllipse(circle);
   g.setColour(StudioLook::bg());g.drawEllipse(circle,1.1f);
   // Show the stored raw value (including out-of-range bytes); display alone is inert.
   auto label=str(p.label);
   if(p.editable())label+=" "+juce::String(p.raw);
   const float labelY=xy.y<plot.getY()+22?xy.y+8:xy.y-21;
   auto labelBox=juce::Rectangle<float>(80.f,15.f).withCentre({std::clamp(xy.x,area.getX()+40.f,area.getRight()-40.f),labelY+7.5f});
   g.setFont(StudioLook::panelFont(12.5f));g.setColour(active?StudioLook::ready():StudioLook::ink());
   g.drawFittedText(label,labelBox.toNearestInt(),juce::Justification::centred,1);
   if(p.editable())handles.push_back({p.parameter,p.raw,false,circle.expanded(5),plot.getHeight()});
  }
  for(std::size_t i=0;i<phase.rates.size();++i){
   auto rate=phase.rates[i];float cx=(points[i].x+points[i+1].x)*0.5f;
   float available=points[i+1].x-points[i].x;
   auto box=juce::Rectangle<float>(std::min(68.f,std::max(36.f,available-4.f)),23.f).withCentre({cx,rateRow.getCentreY()});
   bool active=rate.parameter==selected;
   g.setColour(active?StudioLook::selected():StudioLook::bg());g.fillRoundedRectangle(box,4);
   g.setColour(active?StudioLook::accent():StudioLook::edge());g.drawRoundedRectangle(box,4,1);
   g.setFont(StudioLook::panelFont(12.5f));g.setColour(StudioLook::ink());g.drawFittedText(str(rate.label)+" "+juce::String(rate.raw),box.reduced(2).toNearestInt(),juce::Justification::centred,1);
   handles.push_back({rate.parameter,rate.raw,true,box,std::max(80.f,plot.getWidth()/float(phase.rates.size()))});
  }
 }
public:
 std::function<bool(int)> onBegin;
 std::function<void(int,int)> onEdit;
 std::function<void(int)> onEnd;
 void cancelDrag(){
  if(!drag)return;
  int i=drag->handle.parameter;drag.reset();if(onEnd)onEnd(i);
 }
 void setModel(eg::Kind next,std::span<const uint8_t> voice,int nextSelected){
  if(next!=kind||voice.size()!=239)cancelDrag();
  handles.clear(); // reject stale geometry after patch/host value changes
  kind=next;model=eg::shape(kind,voice);selected=nextSelected;repaint();
 }
 void visibilityChanged() override {if(!isVisible()){handles.clear();cancelDrag();}}
 void resized() override {handles.clear();repaint();}
 void paint(juce::Graphics& g) override {
  handles.clear();
  auto panel=getLocalBounds().toFloat().reduced(1);
  g.setColour(StudioLook::surface());g.fillRoundedRectangle(panel,8);
  g.setColour(StudioLook::edge());g.drawRoundedRectangle(panel,8,1);
  auto area=panel.reduced(13.f,8.f);
  auto header=area.removeFromTop(24);
  juce::String title=kind==eg::Kind::amplitude?"AMPLITUDE EG":kind==eg::Kind::pitch?"PITCH EG":"FILTER EG";
  g.setFont(StudioLook::panelFont(15.5f,juce::Font::bold));g.setColour(StudioLook::ink());g.drawText(title,header.removeFromLeft(150).toNearestInt(),juce::Justification::centredLeft);
  g.setFont(StudioLook::panelFont(12.0f));g.setColour(StudioLook::muted());
  g.drawFittedText("Drag level nodes up/down  |  drag rate boxes left/right  |  relative time / raw values",header.toNearestInt(),juce::Justification::centredRight,1);
  if(!model){g.setFont(StudioLook::panelFont(15.0f));g.drawText("Receive or import a voice to edit its envelope",area.toNearestInt(),juce::Justification::centred);return;}
  auto note=area.removeFromBottom(16);
  const char* noteText=kind==eg::Kind::amplitude?
   "Attack view; dashed hold alternative (mode / hold-time law not decoded). Release from L3 is illustrative.":
   kind==eg::Kind::pitch?"One pitch EG cycle; loop and pitch range settings are not decoded.":
   "Filter EG shape; filter EG/LFO selection and scaling are not decoded.";
  g.drawFittedText(noteText,note.toNearestInt(),juce::Justification::centredLeft,1);
  auto left=area.removeFromLeft(area.getWidth()*0.68f);area.removeFromLeft(12);
  g.setColour(StudioLook::edge());g.drawVerticalLine(int(left.getRight()+6),area.getY(),area.getBottom());
  drawPhase(g,model->held,left,false);drawPhase(g,model->release,area,true);
 }
 void mouseDown(const juce::MouseEvent& e) override{
  if(!e.mods.isLeftButtonDown()||!model)return;
  cancelDrag();
  // Copy the hit before invoking callbacks, which may repaint or replace model.
  std::optional<Handle> hit;
  for(const auto& h:handles)if(h.hit.contains(e.position)){hit=h;break;}
  if(!hit)return;
  const auto h=*hit;
  if(!onBegin||!onBegin(h.parameter))return;
  drag=Drag{h,e.position,std::clamp(h.value,parameters[h.parameter].minimum,parameters[h.parameter].maximum)};
 }
 void mouseDrag(const juce::MouseEvent& e) override{
  if(!drag||!model)return;
  auto h=drag->handle;
  float delta=h.rate?e.position.x-drag->origin.x:e.position.y-drag->origin.y;
  int value=eg::dragValue(h.parameter,h.value,delta,h.pixels);
  if(value==drag->last)return;
  drag->last=value;if(onEdit)onEdit(h.parameter,value);
 }
 void mouseUp(const juce::MouseEvent&) override{cancelDrag();}
};
}
