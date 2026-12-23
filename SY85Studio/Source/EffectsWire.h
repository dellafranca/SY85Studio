#pragma once
#include "EffectsCatalog.h"
#include "Performance.h"
#include <optional>
#include <iomanip>
#include <sstream>
namespace sy85::fx {
inline bool valid(std::span<const uint8_t> b){
 if(b.size()==pf::wireSize)return pf::layout(b);
 if(b.size()!=239||b[2]>=16)return false;
 try{auto f=decode(b);return f.size()==1&&f[0].kind=="VC"&&f[0].checksum&&f[0].count&&b[33]<=2&&b[34]<=90&&b[35]<=90;}catch(...){return false;}
}
inline std::optional<int> type(std::span<const uint8_t> b,int unit){
 if(unit<0||unit>1||!valid(b))return {};
 return b[34+unit];
}
// Only a type change command, never a bulk dump. The UI must disarm and
// request a fresh buffer after this command. Type changes cannot be staged
// independently of algorithm-dependent data.
inline pf::Bytes typePacket(bool performance,int unit,int algorithm,uint8_t device=0){
 if(unit<0||unit>1||algorithm<0||algorithm>90||device>15)return {};
 return {0xf0,0x43,uint8_t(0x10|device),0x29,uint8_t(performance?1:2),0,0,uint8_t(2+unit),0,uint8_t(algorithm),0xf7};
}
inline bool isTypePacket(std::span<const uint8_t> b,uint8_t device=0){
 return device<=15&&b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[2]==(0x10|device)&&b[3]==0x29&&(b[4]==1||b[4]==2)&&b[5]==0&&b[6]==0&&(b[7]==2||b[7]==3)&&b[8]==0&&b[9]<=90&&b[10]==0xf7;
}
// Service manual: common parameter 1 is OFF/serial/parallel, 0..2.
// Treat like a topology/type change: explicit command and fresh readback.
inline pf::Bytes routingPacket(bool performance,int routing,uint8_t device=0){
 if(routing<0||routing>2||device>15)return {};
 return {0xf0,0x43,uint8_t(0x10|device),0x29,uint8_t(performance?1:2),0,0,1,0,uint8_t(routing),0xf7};
}
inline bool isRoutingPacket(std::span<const uint8_t> b,uint8_t device=0){
 return device<=15&&b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[2]==(0x10|device)&&b[3]==0x29&&
 (b[4]==1||b[4]==2)&&b[5]==0&&b[6]==0&&b[7]==1&&b[8]==0&&b[9]<=2&&b[10]==0xf7;
}
// Read-only interpretation of Yamaha's documented parameter addresses.
// Raw 14-bit values are intentionally not converted to seconds/dB/etc.
struct Observation {int group,unit,parameter,rawValue;};
inline std::optional<Observation> observe(std::span<const uint8_t> b,uint8_t device=0){
 if(device>15||b.size()!=11||b[0]!=0xf0||b[1]!=0x43||b[2]!=(0x10|device)||
    b[3]!=0x29||b[4]>2||b[5]!=0||b[6]!=0||b[8]>127||b[9]>127||b[10]!=0xf7)return {};
 int p=b[7],v=128*b[8]+b[9];
 if(p>=10&&p<=17)return Observation{b[4],0,p-10,v};
 if(p>=20&&p<=27)return Observation{b[4],1,p-20,v};
 return {};
}
inline constexpr std::array<std::string_view,3> routingNames{"Off","Serial","Parallel"};
inline std::optional<int> routing(std::span<const uint8_t> b){if(!valid(b))return {};return b[33];}
inline std::string hexByte(uint8_t n){
 std::ostringstream o;o<<std::hex<<std::uppercase<<std::setw(2)<<std::setfill('0')<<unsigned(n);return o.str();
}
// Raw block evidence only: unknown packing remains opaque. Capture all
// differences excluding the checksum, so cross-field changes are visible too.
inline std::string captureReport(std::span<const uint8_t> raw,std::span<const uint8_t> reference={}){
 if(!valid(raw))return "No validated Voice/Performance buffer.";
 std::ostringstream o;
 o<<"SY85 FX capture | "<<(raw.size()==pf::wireSize?"Performance":"Voice")<<" | "<<raw.size()<<" bytes\n";
 o<<"Routing: "<<routingNames[raw[33]]<<" | FX1: "<<name(raw[34])<<" | FX2: "<<name(raw[35])<<"\n";
 for(int u=0;u<2;++u){
  o<<"FX"<<(u+1)<<" packed data (absolute offsets "<<(42+26*u)<<".."<<(65+26*u)<<"):";
  for(size_t i=42+26*u;i<66+26*u;++i)o<<" "<<hexByte(raw[i]);
  o<<"\n";
 }
 o<<"FX1 levels A/B "<<int(raw[66])<<"/"<<int(raw[67])<<" | FX2 levels "<<int(raw[92])<<"/"<<int(raw[93])<<" | Mix "<<int(raw[94])<<" | Balance "<<int(raw[95])<<"\n";
 if(valid(reference)&&reference.size()==raw.size()){
  int count=0;for(size_t i=0;i<raw.size()-2;++i)if(raw[i]!=reference[i]){
   ++count;o<<"Byte "<<i<<": "<<hexByte(reference[i])<<" -> "<<hexByte(raw[i])<<" ("<<((i>=32&&i<=104)?"FX/common":"outside FX block")<<")\n";
  }
  o<<count<<" changed byte(s), checksum excluded.\n";
  if(reference[34]!=raw[34]||reference[35]!=raw[35])o<<"Algorithm changed: do not infer a single parameter mapping.\n";
 }else o<<"No comparable baseline. Mark baseline, change one hardware parameter, receive, copy report.\n";
 return o.str();
}
// Low-byte-only staged edits. Evidence: V089-FX-hardware-results.md.
 // All leading bytes must be zero; do not guess multi-byte packing or send a
 // live parameter command. Bounds are the documented display ranges.
enum class Format {integer,percent,gain,high,lpf,milliseconds};
struct Candidate {int algorithm,parameter,relative,width,maximum;Format format=Format::integer;bool shared=false;};
inline constexpr Candidate candidates[]={
 {1,1,7,4,14,Format::high}, // Hall1 High: shared ratio codec, FX2 confirmed
 {1,2,11,4,10},{1,3,15,4,4},{1,4,17,2,100,Format::percent},
 {1,5,19,2,12,Format::gain},{1,6,21,2,12,Format::gain},{1,7,23,2,25,Format::lpf},
 // v0.91 user hardware check, Voice FX1 Hall 2: Diffusion 10->5,
 // Density 4->2, LPF 10->5 kHz, explicit send and synth readback.
 {2,2,11,4,10},{2,5,19,2,4},{2,7,23,2,25,Format::lpf},
 {23,1,7,4,100,Format::percent},{23,2,11,4,100,Format::percent}, // previous factory-backed fields
 {38,1,7,4,100,Format::percent},{38,2,11,4,100,Format::percent},
 {38,4,17,2,14,Format::high},{38,5,19,2,127,Format::milliseconds},{38,6,21,2,25,Format::lpf},{38,7,23,2,100,Format::percent}
};
inline constexpr std::array<std::string_view,26> lpfLabels{
 "1.0","1.1","1.2","1.4","1.6","1.8","2.0","2.2","2.5","2.8","3.2","3.6","4.0",
 "4.5","5.0","5.6","6.3","7","8","9","10","11","12","14","16","Thru"};
inline constexpr std::array<int,8> lastByte{3,7,11,15,17,19,21,23};
inline constexpr int slotWidth(int p){return p>=0&&p<8?(p<4?4:2):0;}
inline std::string tenth(int n){return std::to_string(n/10)+"."+std::to_string(n%10);}
inline std::string formatted(Format f,int v){
 switch(f){
 case Format::percent:return std::to_string(v)+" %";
 case Format::milliseconds:return std::to_string(v)+" ms";
 case Format::gain:{int db=(v-6)*2;return (db>0?"+":"")+std::to_string(db)+" dB";}
 case Format::high:return tenth(v+1);
 case Format::lpf:return v<0||v>=int(lpfLabels.size())?"Unknown":std::string(lpfLabels[v])+(v==25?"":" kHz");
 default:return std::to_string(v);
 }
}
// Shared semantic candidates are deliberately distinct from the original
// hardware/correlation-backed table. Exact labels and matching documented
// ranges only: no generic percentage, delay, signed or frequency guessing.
// FX1/FX2 offsets are inferred from the common packed block; opt-in in UI.
inline constexpr auto sharedCandidates=[]{
 std::array<std::array<Candidate,8>,algorithms.size()> result{};
 for(size_t a=0;a<algorithms.size();++a)for(int p=0;p<8;++p){
  auto label=algorithms[a].parameters[p];
  int max=-1;Format format=Format::integer;
  if(label=="LPF [kHz]"){max=25;format=Format::lpf;}
  else if(label=="Low Gain [dB]"||label=="High Gain [dB]"){max=12;format=Format::gain;}
  else if(label=="High"){max=14;format=Format::high;}
  else if(label=="Diffusion")max=10;
  else if(label=="Density")max=4;
  else if(label=="ER/Rev Bal [%]"||label=="Enhance [%]"||label=="Exc Level [%]"||label=="Rev Level [%]"){max=100;format=Format::percent;}
  result[a][p]={int(a),p,lastByte[p],slotWidth(p),max,format,true};
 }
 return result;
}();
inline const Candidate* candidate(int algorithm,int parameter){
 if(algorithm<0||algorithm>=int(algorithms.size())||parameter<0||parameter>=8)return nullptr;
 for(auto& c:candidates)if(c.algorithm==algorithm&&c.parameter==parameter)return &c;
 auto& shared=sharedCandidates[algorithm][parameter];
 return shared.maximum>=0?&shared:nullptr;
}
// The last-byte locations are observed for both Hall1 and Exciter > Reverb.
 // Other algorithms can show low-byte data as an explicitly unverified index.
inline std::optional<int> lowByte(std::span<const uint8_t> b,int unit,int p){
 if(!type(b,unit)||p<0||p>=8)return {};
 int offset=42+26*unit+lastByte[p];
 for(int i=1;i<slotWidth(p);++i)if(b[offset-i]!=0)return {};
 return b[offset];
}
inline std::string readOnlyText(std::span<const uint8_t> b,int unit,int p){
 auto a=type(b,unit);if(!a||p<0||p>=8||algorithms[*a].parameters[p].empty())return {};
 auto v=lowByte(b,unit,p);if(!v)return "Packed / protected";
 if(*a==38&&p==0&&(*v==7||*v==8))return std::string(*v==7?"2.5":"3.2")+" kHz (read only)";
 if(*a==38&&p==3&&(*v==8||*v==9))return (*v==8?"1.1 s":"1.2 s")+std::string(" (read only)");
 if(*a==1&&p==0&&(*v==24||*v==25))return (*v==24?"2.4 s":"2.5 s")+std::string(" (observed)");
 if(*a==38&&p==5&&(*v==40||*v==41))return std::to_string(*v)+" ms (read only)";
 // Inferred displays for repeated semantics, staged only with explicit opt-in.
 const auto label=algorithms[*a].parameters[p];
 if(label=="LPF [kHz]"&&*v<=25)return formatted(Format::lpf,*v)+" ?";
 if((label=="Low Gain [dB]"||label=="High Gain [dB]")&&*v<=12)return formatted(Format::gain,*v)+" ?";
 if(label=="High"&&*v<=14)return formatted(Format::high,*v)+" ?";
 return "Raw "+std::to_string(*v)+" (protected)";
}
inline std::optional<int> value(std::span<const uint8_t> b,int unit,int parameter){
 auto a=type(b,unit);if(!a)return {};
 auto c=candidate(*a,parameter);if(!c)return {};
 auto offset=42+26*unit+c->relative;
 for(int i=1;i<c->width;++i)if(b[offset-i]!=0)return {};
 if(b[offset]>c->maximum)return {};
 return b[offset];
}
inline std::optional<pf::Bytes> stage(std::span<const uint8_t> b,int unit,int parameter,int v){
 auto old=value(b,unit,parameter);if(!old)return {};
 auto c=candidate(*type(b,unit),parameter);
 if(v<0||v>c->maximum)return {};
 pf::Bytes next(b.begin(),b.end());
 if(v!=*old){next[42+26*unit+c->relative]=uint8_t(v);pf::checksum(next);}
 if(!valid(next))return {};
 return next;
}
// Restrict the staging API to one known candidate plus checksum.
inline bool candidateEdit(std::span<const uint8_t> before,std::span<const uint8_t> after,bool verifiedOnly=false){
 if(!valid(before)||!valid(after)||before.size()!=after.size())return false;
 for(int u=0;u<2;++u)for(int p=0;p<8;++p){
  auto t=type(before,u);auto c=t?candidate(*t,p):nullptr;if(verifiedOnly&&(!c||c->shared))continue;
  auto a=value(before,u,p),b=value(after,u,p);
  if(!a||!b||*a==*b)continue;
  auto edited=stage(before,u,p,*b);
  if(edited&&std::equal(edited->begin(),edited->end(),after.begin()))return true;
 }
 return false;
}

}
