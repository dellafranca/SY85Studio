#pragma once
#include <vector>
#include <string>
#include <span>
#include <stdexcept>
#include <algorithm>
#include <cstdint>
namespace sy85 {
struct Frame { size_t offset, length; std::string kind, name; bool checksum, count; };
inline std::vector<Frame> decode(std::span<const uint8_t> data) {
 std::vector<Frame> result;
 for(size_t p=0;p<data.size();) {
  if(data[p]!=0xf0) throw std::runtime_error("Expected F0");
  auto e=std::find(data.begin()+p+1,data.end(),0xf7);
  if(e==data.end()) throw std::runtime_error("Missing F7");
  auto n=static_cast<size_t>(e-(data.begin()+p))+1; auto f=data.subspan(p,n);
  if(n<24 || f[1]!=0x43 || f[3]!=0x7a || std::string(f.begin()+6,f.begin()+14)!="LM  0065") throw std::runtime_error("Unsupported frame");
  unsigned sum=0; for(size_t i=1;i<n-1;++i){if(f[i]>=128) throw std::runtime_error("Invalid MIDI byte"); if(i>=6) sum+=f[i];}
  std::string kind(f.begin()+14,f.begin()+16),name;
  if(n>113 && (kind=="VC"||kind=="PF"||kind=="DR")) name=std::string(f.begin()+105,f.begin()+113);
  result.push_back({p,n,kind,name,sum%128==0,size_t(f[4]*128+f[5])==n-8}); p+=n;
 } return result;
}
inline std::vector<uint8_t> remoteExit(bool pressed, uint8_t device=0) {
 if(device>15) throw std::runtime_error("Invalid device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x06,0x00,0x00,0x19,0x00,uint8_t(pressed?0x7f:0),0xf7};
}
// Yamaha SY85 MIDI Data Format, Switch Remote table SW5 / STOP (4).
// STOP only; no RUN/REC/STORE or sequence changes.
inline std::vector<uint8_t> remoteStop(bool pressed,uint8_t device=0){
 if(device>15)throw std::runtime_error("Invalid device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x06,0x00,0x00,0x04,0x00,uint8_t(pressed?0x7f:0),0xf7};
}
// Yamaha MIDI Data Format, Switch Remote table keys 11/12.
// Only the two synthesis-mode keys, never STORE or any other switch.
inline std::vector<uint8_t> remotePatchMode(bool performance,bool pressed,uint8_t device=0){
 if(device>15)throw std::runtime_error("Invalid device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x06,0x00,0x00,uint8_t(performance?11:12),0x00,uint8_t(pressed?0x7f:0),0xf7};
}
// MIDI Data Format, appended Switch Remote table: SW14 / SONG (13).
// Mode key only: never selects a numbered Song or sends a Song bulk write.
inline std::vector<uint8_t> remoteSong(bool pressed,uint8_t device=0){
 if(device>15)throw std::runtime_error("Invalid device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x06,0x00,0x00,0x0d,0x00,uint8_t(pressed?0x7f:0),0xf7};
}
// Remote DEC/INC, Switch Remote table SW33/SW34. Exact key pairs only.
inline std::vector<uint8_t> remoteSongStep(bool increment,bool pressed,uint8_t device=0){
 if(device>15)throw std::runtime_error("Invalid device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x06,0x00,0x00,uint8_t(increment?33:32),0x00,uint8_t(pressed?0x7f:0),0xf7};
}
inline std::vector<uint8_t> requestVoice(uint8_t device=0) {
 if(device>15) throw std::runtime_error("Invalid device");
 std::vector<uint8_t> b{0xf0,0x43,uint8_t(0x20|device),0x7a};
 std::string id="LM  0065VC"; b.insert(b.end(),id.begin(),id.end());
 b.resize(28,0); b.push_back(127); b.push_back(0); b.push_back(0xf7); return b;
}
inline std::vector<uint8_t> editVoice(std::span<const uint8_t> b,int cutoff,uint8_t device=0){
 auto f=decode(b); if(f.size()!=1 || f[0].kind!="VC" || !f[0].checksum || !f[0].count || b.size()!=239 || cutoff<0 || cutoff>127 || device>15) throw std::runtime_error("Unsupported voice or cutoff");
 std::vector<uint8_t> v(b.begin(),b.end()); v[2]=device; v[30]=127; v[31]=0; v[211]=uint8_t(cutoff); unsigned sum=0; for(size_t i=6;i<v.size()-2;++i)sum+=v[i]; v[v.size()-2]=(128-sum%128)%128; return v;
}
// Single-byte fields from Yamaha MIDI Data Format, normal voice table.
struct Parameter { const char* name; int number, offset, maximum; int minimum=0; };
inline constexpr Parameter parameters[] = {
 {"Filter cutoff",139,211,127},
 {"Resonance",133,205,99},
 {"Mod wheel pitch",60,115,127},
 {"Mod wheel amplitude",61,116,127},
 {"Mod wheel filter",62,117,127},
 {"Foot pitch",65,122,127},
 {"Foot amplitude",66,123,127},
 {"Foot filter",67,124,127},
 {"Aftertouch pitch",70,129,127},
 {"Aftertouch amplitude",71,130,127},
 {"Aftertouch filter",72,131,127},
 {"Volume range",78,141,127},
 {"CS3 assignment",79,142,75},
 {"CS3 minimum",80,143,100},
 {"CS3 maximum",81,144,100},
 {"CS4 assignment",82,145,75},
 {"CS4 minimum",83,146,100},
 {"CS4 maximum",84,147,100},
 {"Voice level",85,148,127},
 {"Effect send",86,149,127},
 {"Pitch rate 1",92,157,63},
 {"Pitch rate 2",93,158,63},
 {"Pitch rate 3",94,159,63},
 {"Pitch release",95,160,63},
 {"LFO speed",104,170,99},
 {"LFO delay",105,171,99},
 {"LFO pitch depth",106,172,127},
 {"LFO amp depth",107,173,127},
 {"LFO filter depth",108,174,127},
 {"Amp rate 1",115,182,63},
 {"Amp rate 2",116,183,63},
 {"Amp rate 3",117,184,63},
 {"Amp rate 4",118,185,63},
 {"Amp release",119,186,63},
 {"Amp level 2",120,187,63},
 {"Amp level 3",121,188,63},
 {"Amp scaling point",122,189,124},
 {"Filter rate 1",140,212,63},
 {"Filter rate 2",141,213,63},
 {"Filter rate 3",142,214,63},
 {"Filter rate 4",143,215,63},
 {"Filter release 1",144,216,63},
 {"Filter release 2",145,217,63},
 {"Filter scaling point",154,226,124},
 // FX common prefix: raw offset 32 + bulk index (+12 per packed FX block).
 {"Effect routing",1,33,2},
 {"Effect 1 type",2,34,90},
 {"Effect 2 type",3,35,90},
 {"Effect 1 level A",18,66,100},
 {"Effect 1 level B",19,67,100},
 {"Effect 2 level A",28,92,100},
 {"Effect 2 level B",29,93,100},
 {"Effect mix",30,94,100},
 {"Effect balance",31,95,100},
 {"Effect LFO speed",36,100,99},
 {"Effect LFO delay",37,101,99},
 {"Fine tune (raw)",90,155,127},
 {"Filter velocity (raw)",134,206,127},
 {"Filter rate velocity (raw)",136,208,127},
 {"Filter level 0",146,218,127},
 {"Filter level 1",147,219,127},
 {"Filter level 2",148,220,127},
 {"Filter level 3",149,221,127},
 {"Filter level 4",150,222,127},
 {"Filter release level 1",151,223,127},
 {"Filter release level 2",152,224,127},
 // Appended to preserve all existing host indices and IDs. MIDI Data Format
 // normal voice p.415: bulk 106..110 (+55 frame offset), raw range 1..127.
 {"Pitch level 0",96,161,127,1},
 {"Pitch level 1",97,162,127,1},
 {"Pitch level 2",98,163,127,1},
 {"Pitch level 3",99,164,127,1},
 {"Pitch release level",100,165,127,1},
};
inline constexpr bool isEffectType(const Parameter& p){return p.number==2||p.number==3;}
inline std::vector<uint8_t> parameterChange(const Parameter& p,int value,uint8_t device=0){
 if(value<p.minimum || value>p.maximum || device>15) throw std::runtime_error("Invalid parameter value");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,2,0,uint8_t(p.number>>7),uint8_t(p.number&127),0,uint8_t(value),0xf7};
}
inline void updateParameter(std::vector<uint8_t>& b,const Parameter& p,int value){
 auto f=decode(b); if(b.size()!=239 || f.size()!=1 || f[0].kind!="VC" || !f[0].checksum || !f[0].count) throw std::runtime_error("Invalid voice");
 parameterChange(p,value); b.at(p.offset)=uint8_t(value); unsigned sum=0; for(size_t i=6;i<b.size()-2;++i)sum+=b[i]; b[b.size()-2]=(128-sum%128)%128;
}
// Yamaha MIDI Data Format, appended table 1, normal voice cutoff: parameter 139.
inline std::vector<uint8_t> cutoffChange(int value,uint8_t device=0){
 if(value<0 || value>127 || device>15) throw std::runtime_error("Invalid cutoff or device");
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0x02,0x00,0x01,0x0b,0x00,uint8_t(value),0xf7};
}
}
