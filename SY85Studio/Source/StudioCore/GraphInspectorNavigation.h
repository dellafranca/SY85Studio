#pragma once
#include "SoundParameters.h"
#include "PerformanceParameters.h"
#include "TrackParameters.h"
namespace sy85::studio {
// Contextual pages do not imply device mode or authority.
enum class InspectorPage { details=1,track=2,instrument=3,layer=4,sound=5,waveform=6,ranges=7 };
inline bool performanceInstrument(const HierarchyView& view){
 const auto id=view.branch().instrument;
 const auto* n=view.node(id);
 return performanceMixSource(view.project().graph,id)||(n&&n->origin.locator.find("Performance")!=std::string::npos&&
   n->origin.locator.find("Single-sound instrument")==std::string::npos);
}
inline std::vector<InspectorPage> inspectorPages(const HierarchyView& view){
 auto b=view.branch();auto s=view.selection();
 std::vector<InspectorPage> pages;
 if(s.focus==Focus::root&&view.tracks()){
  if(trackMixSource(view.project().graph,b.root))pages.push_back(InspectorPage::track);
 }else if(s.focus==Focus::track){
  if(trackMixSource(view.project().graph,b.root))pages.push_back(InspectorPage::track);
  if(performanceInstrument(view))pages.push_back(InspectorPage::instrument);
  else if(b.sound)pages.push_back(InspectorPage::sound);
 }else if(s.focus==Focus::root||s.focus==Focus::instrument){
  if(performanceInstrument(view))pages.push_back(InspectorPage::instrument);
  else if(b.sound)pages.push_back(InspectorPage::sound);
 }else if(s.focus==Focus::layer){
  if(b.layer&&performanceInstrument(view)){
   pages.push_back(InspectorPage::layer);
   if(performanceMixSource(view.project().graph,b.instrument))pages.push_back(InspectorPage::ranges);
  }
  if(b.sound)pages.push_back(InspectorPage::sound);
 }else if(s.focus==Focus::sound&&b.sound)pages.push_back(InspectorPage::sound);
 else if(s.focus==Focus::waveform&&soundParameterSource(view.project().graph,b.sound))pages.push_back(InspectorPage::waveform);
 pages.push_back(InspectorPage::details);return pages;
}
}
