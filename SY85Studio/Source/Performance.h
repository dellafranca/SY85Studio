#pragma once
#include "Codec.h"
#include <array>
#include <string_view>
namespace sy85::pf {
using Bytes=std::vector<uint8_t>;
inline constexpr size_t wireSize=290,maxRawSize=4096,layerStart=116,layerStride=43;
inline constexpr size_t layerOffset(int layer){return layerStart+size_t(layer)*layerStride;}
inline bool validRaw(std::span<const uint8_t> b) noexcept{
 if(b.size()<34||b.size()>maxRawSize||b[2]>=16)return false;
 try{auto f=decode(b);return f.size()==1&&f[0].kind=="PF"&&f[0].checksum&&f[0].count;}catch(...){return false;}
}
// Wire layout corroborated by 128 factory PF records and user-tested v0.35 Performance receipt/send. Individual field meanings still require verification.
inline bool layout(std::span<const uint8_t> b) noexcept{
 if(b.size()!=wireSize||!validRaw(b))return false;
 if(b[33]>2||b[34]>90||b[35]>90||b[66]>100||b[67]>100||b[92]>100||b[93]>100||b[94]>100||b[95]>100)return false;
 for(int l=0;l<4;++l){auto i=layerOffset(l);
  if(b[i+3]>62||b[i+6]<1||b[i+7]<1||b[i+7]>63||b[i+12]>b[i+13]||
     b[i+14]<1||b[i+14]>b[i+15])return false;
 }
 return true;
}
inline bool capture(std::span<const uint8_t> b,uint8_t device=0){return validRaw(b)&&b[2]==device&&b[30]==127&&b[31]==0;}
// This proof is deliberately not serialized. A fresh edit-buffer reply
// establishes the hardware format; imported or restored files cannot.
class FormatProof {
 bool valid_=false;
public:
 void reset(){valid_=false;}
 bool verify(std::span<const uint8_t> reply,uint8_t device=0){valid_=capture(reply,device)&&layout(reply);return valid_;}
 bool confirmed()const{return valid_;}
 bool canSend(std::span<const uint8_t> staged)const{return valid_&&layout(staged);}
};
inline Bytes request(uint8_t device=0){auto b=requestVoice(device);b[12]='P';b[13]='F';return b;}
inline void checksum(Bytes& b){unsigned sum=0;for(size_t i=6;i<b.size()-2;++i)sum+=b[i];b[b.size()-2]=uint8_t((128-sum%128)%128);}
inline Bytes editBuffer(std::span<const uint8_t> raw,uint8_t device=0){
 if(device>15||!layout(raw))throw std::invalid_argument("Unsupported performance layout");
 Bytes b(raw.begin(),raw.end());b[2]=device;b[30]=127;b[31]=0;checksum(b);return b;
}
enum class Field {bank,program,enabled,volume,detune,shift,pan,send,noteLow,noteHigh,velLow,velHigh};
struct Spec {Field field;const char* name;int min,max;};
inline constexpr Spec fields[]={
 {Field::bank,"Internal bank",1,4},{Field::program,"Voice slot",0,62},{Field::enabled,"Layer enabled",0,1},
 {Field::volume,"Volume",0,127},{Field::detune,"Fine tune",-7,7},{Field::shift,"Transpose",-63,63},
 {Field::pan,"Pan",-31,31},{Field::send,"FX send",0,127},{Field::noteLow,"Key low",0,127},{Field::noteHigh,"Key high",0,127},
 {Field::velLow,"Velocity low",1,127},{Field::velHigh,"Velocity high",1,127}};
struct Common {const char* name;size_t offset;int min,max;};
// Manual common table and factory wire offsets; all values raw integer.
inline constexpr Common common[]={{"Total level",115,0,127},{"FX routing",33,0,2},{"FX 1 type",34,0,90},{"FX 2 type",35,0,90},
 {"FX 1 level A",66,0,100},{"FX 1 level B",67,0,100},{"FX 2 level A",92,0,100},{"FX 2 level B",93,0,100},{"FX mix",94,0,100},{"FX balance",95,0,100}};
inline const Spec& spec(Field f){for(auto& s:fields)if(s.field==f)return s;throw std::invalid_argument("Unknown layer field");}
inline bool internalBank(std::span<const uint8_t> b,int l){return l>=0&&l<4&&layout(b)&&b[layerOffset(l)]==0&&(b[layerOffset(l)+1]&~3)==0;}
// These four factory-reference encodings appear in the captured 110S data.
// The high nibble is not assumed to have a live parameter interpretation.
inline bool factoryReferenceBank(std::span<const uint8_t> b,int l){
 return l>=0&&l<4&&layout(b)&&b[layerOffset(l)]==0
  &&b[layerOffset(l)+1]>=0x10&&b[layerOffset(l)+1]<=0x13;
}
inline bool assignableBank(std::span<const uint8_t> b,int l){return internalBank(b,l)||factoryReferenceBank(b,l);}
inline int value(std::span<const uint8_t> b,int l,Field f){
 if(l<0||l>=4||!layout(b))throw std::invalid_argument("Invalid performance layer");auto i=layerOffset(l);
 switch(f){case Field::bank:return (b[i+1]&3)+1;case Field::program:return b[i+3];case Field::enabled:return b[i+2]&1;
 case Field::volume:return b[i+4];case Field::detune:{int n=b[i+5]&15;return (n&8)?-(n&7):n;}
 case Field::shift:return int(b[i+6])-64;case Field::pan:return int(b[i+7])-32;case Field::send:return b[i+9];
 case Field::noteLow:return b[i+12];case Field::noteHigh:return b[i+13];case Field::velLow:return b[i+14];case Field::velHigh:return b[i+15];}
 throw std::invalid_argument("Unknown field");
}
// UI-only authority: disabled layers keep their stored values but cannot be
// manipulated through the editor until explicitly enabled. The codec and
// hardware readback remain independent of this presentation policy.
inline bool layerUiEditable(std::span<const uint8_t> raw,int layer,bool busy){
 return !busy&&layer>=0&&layer<4&&layout(raw)&&value(raw,layer,Field::enabled)!=0;
}
inline Bytes change(std::span<const uint8_t> raw,int l,Field f,int v){
 if(l<0||l>=4||!layout(raw))throw std::invalid_argument("Invalid performance layer");
 auto s=spec(f);if(v<s.min||v>s.max)throw std::invalid_argument("Layer value out of range");
 auto i=layerOffset(l);Bytes b(raw.begin(),raw.end());
 if(v==value(raw,l,f))return b; // preserve alternate encoding and all unknown bits
 switch(f){
 case Field::bank:if(!internalBank(raw,l))throw std::invalid_argument("Non-internal bank is read only");b[i+1]=uint8_t((b[i+1]&~3)|(v-1));break;
 case Field::program:if(!internalBank(raw,l))throw std::invalid_argument("Non-internal slot is read only");b[i+3]=uint8_t(v);break;
 case Field::enabled:b[i+2]=uint8_t((b[i+2]&~1)|v);break;
 case Field::volume:b[i+4]=uint8_t(v);break;
 case Field::detune:b[i+5]=uint8_t((b[i+5]&~15)|(v<0?8|-v:v));break;
 case Field::shift:b[i+6]=uint8_t(v+64);break;
 case Field::pan:b[i+7]=uint8_t(v+32);break;
 case Field::send:b[i+9]=uint8_t(v);break;
 case Field::noteLow:b[i+12]=uint8_t(v);break;
 case Field::noteHigh:b[i+13]=uint8_t(v);break;
 case Field::velLow:b[i+14]=uint8_t(v);break;
 case Field::velHigh:b[i+15]=uint8_t(v);break;
 }
 checksum(b);if(!layout(b))throw std::invalid_argument("Low limit must not exceed high limit");return b;
}
// Explicit user selectors. Do not silently reinterpret an alias or unknown
// bank: an Internal bank selection replaces the bank reference intentionally,
// whereas a slot choice retains the exact observed bank bytes. Alias edits
// are isolated from the live parameter stream by aliasAssignmentEdit.
inline Bytes selectInternalBank(std::span<const uint8_t> raw,int l,int bank){
 if(!assignableBank(raw,l)||bank<1||bank>4)throw std::invalid_argument("Unsupported bank assignment");
 if(internalBank(raw,l))return change(raw,l,Field::bank,bank);
 Bytes result(raw.begin(),raw.end());result[layerOffset(l)+1]=uint8_t(bank-1);checksum(result);return result;
}
inline Bytes selectReferencedSlot(std::span<const uint8_t> raw,int l,int program){
 if(!assignableBank(raw,l)||program<0||program>62)throw std::invalid_argument("Unsupported voice slot assignment");
 if(internalBank(raw,l))return change(raw,l,Field::program,program);
 Bytes result(raw.begin(),raw.end());
 if(result[layerOffset(l)+3]!=program){result[layerOffset(l)+3]=uint8_t(program);checksum(result);}
 return result;
}
inline bool aliasAssignmentEdit(std::span<const uint8_t> before,std::span<const uint8_t> after){
 if(!layout(before)||!layout(after))return false;
 for(int l=0;l<4;++l)if(factoryReferenceBank(before,l)){
  const auto i=layerOffset(l);
  if(before[i]!=after[i]||before[i+1]!=after[i+1]||before[i+3]!=after[i+3])return true;
 }
 return false;
}
// Identify a pure layer switch click, preserving voice number and all other bytes.
inline int singleLayerSwitchEdit(std::span<const uint8_t> before,std::span<const uint8_t> after){
 if(!layout(before)||!layout(after))return -1;
 for(int l=0;l<4;++l){
  if(value(before,l,Field::enabled)==value(after,l,Field::enabled))continue;
  auto candidate=change(before,l,Field::enabled,value(after,l,Field::enabled));
  if(std::equal(candidate.begin(),candidate.end(),after.begin(),after.end()))return l;
 }
 return -1;
}
inline Bytes changeCommon(std::span<const uint8_t> raw,size_t which,int value){
 if(!layout(raw)||which>=std::size(common))throw std::invalid_argument("Invalid common field");
 if((which==2||which==3)&&value!=raw[common[which].offset])throw std::invalid_argument("Select algorithm on connected hardware and receive fresh effect data");
 auto s=common[which];if(value<s.min||value>s.max)throw std::invalid_argument("Common value out of range");
 Bytes b(raw.begin(),raw.end());b[s.offset]=uint8_t(value);checksum(b);return b;
}
}
