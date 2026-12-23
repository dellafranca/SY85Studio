#pragma once
#include "Codec.h"
#include <array>
#include <optional>
#include <sstream>
#include <iomanip>
namespace sy85::multi {
using Bytes=std::vector<uint8_t>;
// Yamaha SY85 MIDI Data Format pp. 3-7, revised MIDI wire table (not
// the shorter memory-layout table). Bulk number 94 is first instrument.
inline constexpr int parts=16,songs=10,wireSize=288,start=126,stride=10;
inline constexpr int nameOffset=105;
inline constexpr int offset(int part,int parameter){return start+part*stride+std::array<int,8>{0,2,4,5,6,7,8,9}[parameter];}
inline int wire(std::span<const uint8_t> raw,int part,int parameter){
 auto i=offset(part,parameter);return parameter<2?128*raw[i]+raw[i+1]:raw[i];
}
inline bool allowed(int p,int v){
 switch(p){case 0:case 1:return v>=0&&v<=255;case 2:case 7:return v>=0&&v<=127;
 case 3:case 4:return v>=1&&v<=127;case 5:return v>=0&&v<=127;case 6:return v>=0&&v<=127;default:return false;}
}
inline bool valid(std::span<const uint8_t> raw) noexcept {
 if(raw.size()!=wireSize||raw[2]>15||raw[30]!=0||raw[31]>=songs)return false;
 try{auto f=decode(raw);if(f.size()!=1||!f[0].checksum||!f[0].count||f[0].kind!="MU")return false;
 for(int p=0;p<parts;++p)for(int k=0;k<8;++k)if(!allowed(k,wire(raw,p,k)))return false;
 return true;}catch(...){return false;}
}
inline void checksum(Bytes& b){unsigned s=0;for(size_t i=6;i<b.size()-2;++i)s+=b[i];b[b.size()-2]=uint8_t((128-s%128)%128);}
inline void put(Bytes& b,int p,int k,int v){
 auto i=offset(p,k);if(k<2){b[i]=uint8_t(v/128);b[i+1]=uint8_t(v%128);}else b[i]=uint8_t(v);
}
inline Bytes request(int song,uint8_t device=0){if(song<0||song>=songs||device>15)return {};auto b=requestVoice(device);b[12]='M';b[13]='U';b[28]=0;b[29]=uint8_t(song);return b;}
inline bool matches(std::span<const uint8_t> b,int song,uint64_t deadline,uint64_t now,uint8_t device=0){
 return deadline&&now<=deadline&&valid(b)&&b[2]==device&&b[31]==song;
}
enum class ReadIntent{receive,apply,verify,browse};
// An MU reply contains a Song address, but no transaction ID or proof that
// the named Song is the currently selected hardware Song.
inline bool readAuthority(bool confirmed,int selected,int expected,bool transportReady,bool currentEpoch){
 return confirmed&&selected==expected&&transportReady&&currentEpoch;
}
// Browser fetches an addressed mixer without proof of active mode. It
// never arms the live stream; all other intents still require confirmation.
inline bool readIntentAuthority(ReadIntent intent,bool confirmed,int selected,int expected,bool ready,bool epoch){
 if(intent==ReadIntent::browse)return !confirmed&&selected==expected&&ready&&epoch;
 return readAuthority(confirmed,selected,expected,ready,epoch);
}
inline bool sameSongName(std::span<const uint8_t> a,std::span<const uint8_t> b){
 return valid(a)&&valid(b)&&a[31]==b[31]&&std::equal(a.begin()+nameOffset,a.begin()+nameOffset+8,b.begin()+nameOffset);
}
inline bool browseMayReplace(const Bytes& local,const Bytes& lastRead,bool settledLive,bool drained){
 return local.empty()||(valid(local)&&(local==lastRead||(settledLive&&drained)));
}
inline bool parameter(std::span<const uint8_t> b,uint8_t device=0){return b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[2]==(0x10|device)&&b[3]==0x29&&b[4]==0&&b[10]==0xf7;}
struct Message{int part,param,value;};
inline std::optional<Message> parse(std::span<const uint8_t> b,uint8_t device=0){
 if(device>15||!parameter(b,device)||b[5]<1||b[5]>16||b[6]!=0||b[7]>7||b[8]>127||b[9]>127)return {};
 int v=b[8]*128+b[9];if(!allowed(b[7],v))return {};return Message{b[5]-1,b[7],v};
}
inline Bytes packet(int p,int k,int v,uint8_t device=0){
 if(p<0||p>=parts||device>15||!allowed(k,v))return {};
 return {0xf0,0x43,uint8_t(0x10|device),0x29,0,uint8_t(p+1),0,uint8_t(k),uint8_t(v/128),uint8_t(v%128),0xf7};
}
enum class Field{enabled,performance,bank,program,volume,pan,tune,shift,send,sendSource,dry1,dry2};
inline bool isInternal(std::span<const uint8_t> b,int p){return (wire(b,p,0)&12)==0;}
inline int value(std::span<const uint8_t> b,int p,Field f){
 auto v=wire(b,p,1);
 switch(f){case Field::enabled:return bool(v&128);case Field::performance:return !(v&64);case Field::bank:return wire(b,p,0)&3;case Field::program:return v&63;
 case Field::volume:return wire(b,p,2);case Field::pan:{auto x=wire(b,p,5);return x&64?32:std::max(-31,(x&63)-32);}
 case Field::tune:return wire(b,p,3)-64;case Field::shift:return wire(b,p,4)-64;case Field::send:return wire(b,p,7);case Field::sendSource:return bool(wire(b,p,6)&64);case Field::dry1:return bool(wire(b,p,6)&16);case Field::dry2:return bool(wire(b,p,6)&32);}
 return 0;
}
// The documented internal Voice H8 slot is a drum voice; tune/shift
// are fixed on hardware. External memory assignments are not inferred.
inline bool drum(std::span<const uint8_t> b,int p){
 return isInternal(b,p)&&!value(b,p,Field::performance)&&value(b,p,Field::program)==63;
}
inline Bytes change(std::span<const uint8_t> raw,int p,Field f,int v){
 if(!valid(raw)||p<0||p>=parts)return {};
 // Preserve alternate
 // encodings on a no-op (e.g. the dormant pan position under patch pan).
 Bytes b(raw.begin(),raw.end());int prog=wire(b,p,1),bank=wire(b,p,0);
 if(v==value(b,p,f))return b;
 switch(f){
 case Field::enabled:if(v<0||v>1)return {};put(b,p,1,(prog&127)|(v<<7));break;
 case Field::performance:if(v<0||v>1||!isInternal(b,p))return {};if(v&&(bank&3)>1)put(b,p,0,bank&~3);put(b,p,1,(prog&191)|(v?0:64));break;
 case Field::bank:if(!isInternal(b,p)||v<0||v>(value(b,p,Field::performance)?1:3))return {};put(b,p,0,(bank&240)|v);break;
 case Field::program:if(v<0||v>63||!isInternal(b,p))return {};put(b,p,1,(prog&192)|v);break;
 case Field::volume:if(v<0||v>127)return {};put(b,p,2,v);break;
 case Field::pan:if(v< -31||v>32)return {};put(b,p,5,v==32?(wire(b,p,5)|64):v+32);break;
 case Field::tune:case Field::shift:if(drum(b,p)||v< -63||v>63)return {};put(b,p,f==Field::tune?3:4,v+64);break;
 case Field::send:if(value(b,p,Field::sendSource)||v<0||v>127)return {};put(b,p,7,v);break;
 case Field::sendSource:if(v<0||v>1)return {};put(b,p,6,(wire(b,p,6)&63)|(v<<6));break;
 case Field::dry1:case Field::dry2:{if(v<0||v>1||value(b,p,Field::sendSource))return {};int mask=f==Field::dry1?16:32;put(b,p,6,(wire(b,p,6)&~mask)|(v?mask:0));break;}
 }
 checksum(b);return valid(b)?b:Bytes{};
}
// Restore only mixer parameters, not the song name, sequence, tempo or shared effects.
// Keep output selection and FX stage switches from the actual destination song.
// Explicit Multi dry switches now belong to the mixer; Patch FX keeps dormant switches.
inline bool assignmentSupported(std::span<const uint8_t> b,int p){
 return isInternal(b,p)&&(!value(b,p,Field::performance)||value(b,p,Field::bank)<2);
}
inline bool sameAssignment(std::span<const uint8_t> a,std::span<const uint8_t> b,int p){
 return (wire(a,p,0)&15)==(wire(b,p,0)&15)&&(wire(a,p,1)&127)==(wire(b,p,1)&127);
}
inline Bytes mergeMixer(std::span<const uint8_t> hardware,std::span<const uint8_t> saved){
 if(!valid(hardware)||!valid(saved)||hardware[31]!=saved[31])return {};
 Bytes b(hardware.begin(),hardware.end());
 for(int p=0;p<parts;++p){
  // Unsupported external assignments are read-only. A recall may retain one
  // already at the destination, but must not select it via unverified wire data.
  if(!sameAssignment(hardware,saved,p)&&(!assignmentSupported(hardware,p)||!assignmentSupported(saved,p)))return {};
  put(b,p,0,(wire(b,p,0)&240)|(wire(saved,p,0)&15));
  for(int k:{1,2,5})put(b,p,k,wire(saved,p,k));
  if(!drum(saved,p))for(int k:{3,4})put(b,p,k,wire(saved,p,k));
  if(!value(saved,p,Field::sendSource))put(b,p,7,wire(saved,p,7));
  const int mask=value(saved,p,Field::sendSource)?64:112;
  put(b,p,6,(wire(b,p,6)&~mask)|(wire(saved,p,6)&mask));
 }
 checksum(b);return b;
}
inline constexpr std::array<const char*,12> fieldNames{"Enabled","Type","Bank","Patch","Volume","Pan","Tune","Transpose","FX send","FX source","Dry1","Dry2"};
inline constexpr std::array<Field,12> comparedFields{Field::enabled,Field::performance,Field::bank,Field::program,Field::volume,Field::pan,Field::tune,Field::shift,Field::send,Field::sendSource,Field::dry1,Field::dry2};
struct Difference {int part; const char* field; int expected,actual;};
inline std::optional<std::vector<Difference>> differences(std::span<const uint8_t> expected,std::span<const uint8_t> actual){
 if(!valid(expected)||!valid(actual)||expected[31]!=actual[31])return {};
 std::vector<Difference> out;
 for(int p=0;p<parts;++p){
  int em=(wire(expected,p,0)&12)>>2,am=(wire(actual,p,0)&12)>>2;
  if(em!=am)out.push_back({p,"Memory",em,am});
  for(size_t i=0;i<comparedFields.size();++i){
   const auto f=comparedFields[i];
   if((f==Field::tune||f==Field::shift)&&drum(expected,p)&&drum(actual,p))continue;
   if((f==Field::send||f==Field::dry1||f==Field::dry2)&&value(expected,p,Field::sendSource)&&value(actual,p,Field::sendSource))continue;
   int e=value(expected,p,f),a=value(actual,p,f);
   if(e!=a)out.push_back({p,fieldNames[i],e,a});
  }
 }
 return out;
}
// Read-only decoding of the routing switches in the Yamaha MIDI table.
inline std::string routeDescription(int bank,int fx){
 auto on=[](int bits,int bit){return (bits&(1<<bit))?"on":"off";};
 std::ostringstream o;
 o<<"FX stages: 1A "<<on(fx,0)<<", 1B "<<on(fx,1)<<", 2A "<<on(fx,2)<<", 2B "<<on(fx,3)
  <<" | Dry1 "<<on(fx,4)<<", Dry2 "<<on(fx,5)
  <<" | Individual outs: "<<on(bank,4)<<"/"<<on(bank,5)<<"/"<<on(bank,6)<<"/"<<on(bank,7);
 if(fx&64)o<<" | Patch FX inherited (stored switches)";
 return o.str();
}
// Diagnostic only: compare the local snapshot to a fresh addressed MU read.
inline std::string panReport(const Bytes& expected,const Bytes& actual){
 if(!valid(expected)||!valid(actual)||expected[31]!=actual[31]||expected[2]!=actual[2])return {};
 std::ostringstream o;
 auto hex=[&](int v){o<<std::hex<<std::uppercase<<std::setfill('0')<<std::setw(2)<<v<<std::dec<<std::setfill(' ');};
 auto pan=[](int v){return v==32?std::string("VCE"):v==0?std::string("C"):(v<0?"L":"R")+std::to_string(std::abs(v));};
 o<<"SY85 Multi pan | last verified MU read | Song "<<int(actual[31])+1<<" | local -> hardware\n";
 o<<"Pan parameter 5: bit 6 = VCE; lower six bits = stored position (centre 32). Raw bytes shown even with VCE active.\n";
 for(int p=0;p<parts;++p){
  o<<"CH "<<p+1<<(value(actual,p,Field::enabled)?" ON":" OFF")<<" | "<<(value(actual,p,Field::performance)?"Perf":"Voice")
   <<" | pan "<<pan(value(expected,p,Field::pan))<<" -> "<<pan(value(actual,p,Field::pan))<<" | raw ";
  hex(wire(expected,p,5));o<<" -> ";hex(wire(actual,p,5));
  o<<" | volume "<<value(expected,p,Field::volume)<<" -> "<<value(actual,p,Field::volume)
   <<" | FX "<<(value(actual,p,Field::sendSource)?"Patch":"Multi")<<" send "<<wire(actual,p,7)
   <<" | bank/assignment raw ";hex(wire(actual,p,0));o<<"/";hex(wire(actual,p,1));o<<" | FX source raw ";hex(wire(actual,p,6));o<<" | "<<routeDescription(wire(actual,p,0),wire(actual,p,6))<<"\n";
 }
 auto d=differences(expected,actual);
 o<<"Mixer field differences: "<<(d?d->size():0)<<" | both checksums valid\n";
 o<<"No acoustic or output-routing conclusion from readback alone.\n";
 return o.str();
}
// A target may retain locally saved values of dormant controls. They must
// not be transmitted; all other unmapped bytes must be identical.
inline Bytes liveTarget(std::span<const uint8_t> shadow,std::span<const uint8_t> local){
 if(!valid(shadow)||!valid(local)||shadow[2]!=local[2])return {};
 auto wireTarget=mergeMixer(shadow,local);if(wireTarget.empty())return {};
 auto authorized=wireTarget;
 for(int p=0;p<parts;++p){
  if(drum(local,p))for(int k:{3,4})put(authorized,p,k,wire(local,p,k));
  if(value(local,p,Field::sendSource)){put(authorized,p,7,wire(local,p,7));put(authorized,p,6,(wire(authorized,p,6)&~48)|(wire(local,p,6)&48));}
 }
 checksum(authorized);
 if(!std::equal(authorized.begin(),authorized.end(),local.begin(),local.end()))return {};
 return wireTarget;
}
class Live {
 Bytes shadow;
 std::array<bool,parts> programAgain{};
 std::array<std::array<uint64_t,8>,parts> echoUntil{};
public:
 bool active()const{return !shadow.empty();}
 void reset(){shadow.clear();programAgain.fill(false);echoUntil={};}
 bool arm(std::span<const uint8_t> b){reset();if(!valid(b)||b[2]!=0)return false;shadow.assign(b.begin(),b.end());return true;}
 bool settled(std::span<const uint8_t> b)const{
  if(!active()||!valid(b)||b[31]!=shadow[31]||b[2]!=shadow[2])return false;
  return liveTarget(shadow,b)==shadow&&!std::any_of(programAgain.begin(),programAgain.end(),[](bool v){return v;});
 }
 template<class Send> int flush(std::span<const uint8_t> b,int budget,Send send,uint64_t now=0){
  if(!active()||!valid(b)||b[31]!=shadow[31]||b[2]!=shadow[2]){reset();return 0;}
  auto candidate=liveTarget(shadow,b);
  if(candidate.empty()){reset();return 0;}
  int n=0;
  for(int p=0;p<parts&&n<budget;++p)for(int k:{0,1,2,3,4,5,6,7}){
   if(n>=budget)break;int v=wire(candidate,p,k);
   if(v==wire(shadow,p,k)&&!(k==1&&programAgain[p]))continue;
   if(k==0&&budget-n<2)break; // bank may enable/change program; send bank/program together
   if(!send(packet(p,k,v))){reset();return n;}
   put(shadow,p,k,v);echoUntil[p][k]=now+500;if(k==0)programAgain[p]=true;if(k==1)programAgain[p]=false;++n;
  }
  checksum(shadow);return n;
 }
 bool receive(Bytes& b,std::span<const uint8_t> frame,uint64_t now=0){
  if(!active()||!valid(b)||b[31]!=shadow[31]||b[2]!=shadow[2]||!parameter(frame))return false;
  auto m=parse(frame);if(!m){reset();return false;}
  auto [p,k,v]=*m;int a=wire(b,p,k),old=wire(shadow,p,k);
  if(a!=old&&v==old)return true;
  if((a!=old&&v!=a)||(echoUntil[p][k]&&now<=echoUntil[p][k]&&v!=old&&v!=a)){reset();return false;}
  // An echo arriving after a more recent local submission is indistinguishable
  // from a front-panel override. Do not silently replace the newer target.

  put(b,p,k,v);put(shadow,p,k,v);checksum(b);checksum(shadow);return true;
 }
};
}
