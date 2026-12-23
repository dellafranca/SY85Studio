#pragma once
#include "SessionVoice.h"
#include "Performance.h"
#include "Multi.h"
#include "MultiDependencies.h"
#include "ProgramSelect.h"
#include <array>
#include <optional>
namespace sy85 {
struct ProjectState { bool bridge=false; std::vector<uint8_t> voice,performance;bool performanceActive=false; std::vector<uint8_t> multi;bool multiActive=false; std::vector<uint8_t> multiBackup; std::array<std::optional<ProgramSelect>,2> slots{}; };
// Host-only state stays byte-for-byte compatible with v0.27.
// Bridge state stores a routing preference, never connection credentials or commands.
inline constexpr std::array<uint8_t,8> bridgeStateHeader{'S','Y','8','5','S','T',1,1};
inline constexpr std::array<uint8_t,8> performanceStateHeader{'S','Y','8','5','P','F',1,0};
inline constexpr std::array<uint8_t,8> multiStateHeader{'S','Y','8','5','M','U',1,0};
inline constexpr size_t legacyMaxProjectState=13+239+pf::maxRawSize;
inline constexpr size_t maxMultiProjectState=legacyMaxProjectState+11+multi::wireSize;
inline constexpr std::array<uint8_t,8> multiBackupHeader{'S','Y','8','5','D','P',1,0};
inline constexpr size_t legacyCompleteMax=maxMultiProjectState+10+multi::dependencies::maxArchiveBytes;
inline constexpr std::array<uint8_t,8> slotStateHeader{'S','Y','8','5','S','L',1,0};
inline constexpr size_t maxProjectState=legacyCompleteMax+16;
inline bool slotHeader(std::span<const uint8_t> b){return b.size()>=8&&std::equal(slotStateHeader.begin(),slotStateHeader.end(),b.begin());}

inline std::optional<ProjectState> decodeProjectState(std::span<const uint8_t> b) {
 if(b.size()>maxProjectState)return {};
 ProjectState state;
 if(slotHeader(b)){
  if(b.size()<16||b.size()-16>legacyCompleteMax||slotHeader(b.subspan(16)))return {};
  auto base=decodeProjectState(b.subspan(16));if(!base)return {};
  for(int i=0;i<2;++i){
   const auto off=8+4*i;
   if(b[off]>1)return {};
   if(!b[off]){if(b[off+1]||b[off+2]||b[off+3])return {};continue;}
   ProgramSelect p{i!=0,b[off+1],b[off+2],b[off+3]};if(!p.valid())return {};
   if(i?base->performance.empty():base->voice.empty())return {};
   base->slots[i]=p;
  }
  return base;
 }
 if(b.size()>legacyCompleteMax)return {};
 if(b.size()>=10&&std::equal(multiBackupHeader.begin(),multiBackupHeader.end(),b.begin())){
  size_t n=b[8]*256u+b[9];if(n>maxMultiProjectState||10+n>=b.size())return {};
  auto old=b.subspan(10,n),backup=b.subspan(10+n);
  if(slotHeader(old)||(old.size()>=8&&std::equal(multiBackupHeader.begin(),multiBackupHeader.end(),old.begin())))return {};
  if(!multi::dependencies::validArchive(backup))return {};
  auto base=decodeProjectState(old);if(!base)return {};
  base->multiBackup.assign(backup.begin(),backup.end());return base;
 }
 if(b.size()>maxMultiProjectState)return {};
 if(b.size()>=11&&std::equal(multiStateHeader.begin(),multiStateHeader.end(),b.begin())){
  if(b[8]>1)return {};size_t n=b[9]*256u+b[10];if(n>legacyMaxProjectState||11+n>b.size())return {};
  auto old=b.subspan(11,n),mu=b.subspan(11+n);
  if(slotHeader(old)||(old.size()>=8&&(std::equal(multiStateHeader.begin(),multiStateHeader.end(),old.begin())||std::equal(multiBackupHeader.begin(),multiBackupHeader.end(),old.begin()))))return {};
  if(!mu.empty()&&!multi::valid(mu))return {};
  auto base=decodeProjectState(old);if(!base)return {};base->multiActive=b[8]!=0;if(base->multiActive&&base->performanceActive)return {};base->multi.assign(mu.begin(),mu.end());return base;
 }
 if(b.size()>legacyMaxProjectState)return {};
 if(b.size()>=13&&std::equal(performanceStateHeader.begin(),performanceStateHeader.end(),b.begin())){
  if(b[8]>1||b[9]>1)return {};state.bridge=b[8]!=0;state.performanceActive=b[9]!=0;size_t v=b[10],p=b[11]*256u+b[12];
  if((v!=0&&v!=239)||p>pf::maxRawSize||b.size()!=13+v+p)return {};
  auto voice=b.subspan(13,v),perf=b.subspan(13+v,p);if((v&&!validSessionVoice(voice))||(p&&!pf::validRaw(perf)))return {};
  state.voice.assign(voice.begin(),voice.end());state.performance.assign(perf.begin(),perf.end());return state;
 }
 if(b.size()>=bridgeStateHeader.size() && std::equal(bridgeStateHeader.begin(),bridgeStateHeader.end(),b.begin())){
  state.bridge=true;b=b.subspan(bridgeStateHeader.size());
 }
 if(!b.empty()&&!validSessionVoice(b))return {};
 if(!b.empty())state.voice.assign(b.begin(),b.end());
 return state;
}
inline std::vector<uint8_t> encodeProjectState(bool bridge,std::span<const uint8_t> voice,std::span<const uint8_t> perf={},bool active=false,std::span<const uint8_t> mu={},bool multiActive=false,std::span<const uint8_t> backup={}){
 std::vector<uint8_t> b;
 if(!backup.empty()){
  if(!multi::dependencies::validArchive(backup)||(!mu.empty()&&!multi::valid(mu))||(multiActive&&active)||(!voice.empty()&&!validSessionVoice(voice))||(!perf.empty()&&!pf::validRaw(perf)))return {};
  auto base=encodeProjectState(bridge,voice,perf,active,mu,multiActive);
  b.assign(multiBackupHeader.begin(),multiBackupHeader.end());
  b.insert(b.end(),{uint8_t(base.size()>>8),uint8_t(base.size()&255)});
  b.insert(b.end(),base.begin(),base.end());b.insert(b.end(),backup.begin(),backup.end());return b;
 }
 if(!mu.empty()||multiActive){
  if((!mu.empty()&&!multi::valid(mu))||(multiActive&&active)||(!voice.empty()&&!validSessionVoice(voice))||(!perf.empty()&&!pf::validRaw(perf)))return {};
  auto base=encodeProjectState(bridge,voice,perf,active);
  b.assign(multiStateHeader.begin(),multiStateHeader.end());
  b.insert(b.end(),{uint8_t(multiActive),uint8_t(base.size()>>8),uint8_t(base.size()&255)});
  b.insert(b.end(),base.begin(),base.end());b.insert(b.end(),mu.begin(),mu.end());return b;
 }
 if((!voice.empty()&&!validSessionVoice(voice))||(!perf.empty()&&!pf::validRaw(perf)))return {};
 if(!perf.empty()||active){
  b.assign(performanceStateHeader.begin(),performanceStateHeader.end());b.insert(b.end(),{uint8_t(bridge),uint8_t(active),uint8_t(voice.size()),uint8_t(perf.size()>>8),uint8_t(perf.size()&255)});
  b.insert(b.end(),voice.begin(),voice.end());b.insert(b.end(),perf.begin(),perf.end());return b;}
 if(bridge)b.insert(b.end(),bridgeStateHeader.begin(),bridgeStateHeader.end());
 if(!voice.empty())b.insert(b.end(),voice.begin(),voice.end());
 return b;
}
// Metadata is an offline hint, not live authority. Older projects decode unchanged.
inline std::vector<uint8_t> encodeStateWithSlots(std::vector<uint8_t> base,const std::array<std::optional<ProgramSelect>,2>& slots){
 if(!slots[0]&&!slots[1])return base;
 auto decoded=decodeProjectState(base);if(!decoded||slotHeader(base))return {};
 std::vector<uint8_t> out(slotStateHeader.begin(),slotStateHeader.end());
 for(int i=0;i<2;++i){
  if(!slots[i]){out.insert(out.end(),{0,0,0,0});continue;}
  auto p=*slots[i];if(!p.valid()||p.performance!=(i!=0)||(i?decoded->performance.empty():decoded->voice.empty()))return {};
  out.insert(out.end(),{1,p.bank,p.slot,p.channel});
 }
 out.insert(out.end(),base.begin(),base.end());return out;
}

}
