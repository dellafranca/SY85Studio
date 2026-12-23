#pragma once
#include "Codec.h"
#include <string_view>
#include <iterator>
#include <cctype>
namespace sy85::waves {
// Panel numbers, not ROM record indices or SDS IDs. Owner's Manual p.310.
// Names checked against research catalogue SY85_IC8_waveform_names.csv.
inline constexpr std::string_view names[] = {
 "", // 0 is not listed in the manual; do not assign a name.
 "Piano","HardEp","HardEpLp","SoftEp","SoftEpLp","SynthEp","SynthEpLp","Clavi 1","Clavi 1Lp","Clavi 2","Clavi 2Lp","Harpsi","HarpsiLp","Acrdion","AcrdionLp","Organ 1","Organ 1Lp","PrcOrg1","PrcOrg1Lp","PrcOrg2","PrcOrg2Lp","RockOrg","Pipe Wv","Pipe WvLp",
 "Trumpet","TrumpetLp","MuteTp","MuteTpLp","Trombone","TromBneLp","Horn","Tuba","TpEns","TpEnsLp","BrsEns","BrsEnsLp",
 "Baritone","BaritneLp","Tenor","TenorLp","AltoSax","AltoSaxLp","Soprano","SopranoLp","Clarinet","Bassoon","Oboe","EngHorn","Piccolo","Recorder","Flute","Panflute","PnFluteLp",
 "Strings1","Strngs1Lp","Strings2","Violin","Viola","Pizz",
 "GtrSteel","GtrStelLp","GtrNyln","GtrNylnLp","12String","12StrngLp",
 "EgSngl1","EgSngl1Lp","EgSngl2","EgSngl2Lp","EgMute1","EgMute2","EgComp","EgCompLp","EgHarm1","EgHarm1Lp","EgHarm2","EgHarm2Lp",
 "WoodBass","FingBs","FingBsLp","PickBs1","PickBs1Lp","PickBs2","PickBs2Lp","FretLess","FretLs Lp","ThumpBs","ThumpBsLp","SlapBs","SlapBsLp",
 "Dulcimer","DulcimrD","DlcmSplt","Kalimba","Sitar","Harp",
 "SynBrs1","SynBrs1Lp","SynBrs2","SynBrs2Lp","SynBrs3","SynBrs3Lp","SynBrs4","SynBrs4Lp","SynBrsWv",
 "SynBs1","SynBs1Lp","SynBs2","SynBs2Lp","SynBs3","SynBs3Lp","SynBs4","SynBs4Lp","SynBs5","SynBs5Lp","SynBs6","SynBs6Lp","SynBs7","SynBs7Lp","SynBs8","SynBs8Lp","SynBs9","SynBs9Lp","SynBs10","SynBs10Lp",
 "Pad 1","Pad 1Lp","Pad 2","Pad 3","Pad 4","Pad 5","SynLead1","SynLead2","SynStWv","DistWv","DistWvLp",
 "ChoirAa","ChoirAaLp","ChoirOo","ChoirOoLp","Itopia",
 "Glocken","HandBell","HndBellLp","Marimba","SteelDrm","Tubular","TubularLp","Vibes","Xylophon",
 "BD1","BD2","BD3","BD4","BD5","BD6","BD7","BD8","SD1","SD2","SD3","SD4","SD5","SD6","SD7","SD8","SD9","SD side","Tom1","Tom2","HH Open","HH Pedal","HH light","HH mid","HH heavy","Crash","Ride","RideBell","AnlgTom","HHopAnlg","HHclAnlg","Scratch","RezClick","VcDrmBD","VcDrmSD",
 "AgogoHi","Bongo","Cabasa","CongaLo","CongaMt","CongaSlp","AnaConga","Clap","Clave","AnaCwbl","Cowbell","Maracas","Tmbrine","Timpani","TemplBlk","Timbale","Timbale2","Triangle","Whistle",
 "Bottle","E.P. Np","Bamboo","Temp Ra","Typist","VoiceAtk","ChouCho","Vox Bell","Mellow","Bell Mix","Seq1","Seq2","OrchHit1","OrchHit2","Noise",
 "AnlgSaw1","AnlgSaw2","Pulse 10","Pulse 25","Pulse 50","Digital1","Digital2","Digital3","Digital4","Digital5","Digital6","Digital7","Digital8","Digital9","Digitl10","Digitl11","Digitl12","DigiVox1","DigiVox2","DigiVox3","DigiVox4","DigiVox5","DigiWild","Tri","Sin"
};
static_assert(std::size(names)==245);
inline constexpr std::string_view category(int n) {
 if(n<1||n>244)return "";
 if(n==1)return "Piano";
 if(n<=24)return "Keyboard";
 if(n<=36)return "Brass";
 if(n<=53)return "Wind";
 if(n<=59)return "Strings";
 if(n<=65)return "Acoustic guitar";
 if(n<=77)return "Electric guitar";
 if(n<=90)return "Bass";
 if(n<=96)return "Folk";
 if(n<=136)return "Synth";
 if(n<=141)return "Choir";
 if(n<=150)return "Tuned percussion";
 if(n<=185)return "Drum";
 if(n<=204)return "Percussion";
 if(n<=219)return "Sound effects";
 return "Oscillator";
}
inline std::string lower(std::string_view s){std::string out(s);for(auto& c:out)c=char(std::tolower(static_cast<unsigned char>(c)));return out;}
inline std::string number(int n){auto s=std::to_string(n);return std::string(s.size()<3?3-s.size():0,'0')+s;}
inline std::vector<int> search(std::string_view query){
 auto q=lower(query);std::vector<int> result;
 for(int n=1;n<=244;++n){
  auto hay=lower(names[n])+" "+lower(category(n));
  bool match=true;size_t i=0;
  while(i<q.size()){i=q.find_first_not_of(" \t\r\n",i);if(i==std::string::npos)break;auto e=q.find_first_of(" \t\r\n",i);auto token=q.substr(i,e-i);if(token!=number(n)&&token!=std::to_string(n)&&hay.find(token)==std::string::npos){match=false;break;}if(e==std::string::npos)break;i=e;}
  if(match)result.push_back(n);
 }
 return result;
}
// Revised field positions from the user's 239-byte edit-buffer fixture plus
// 252 factory voice frames: 151 bank/flags, 152 MS7, 153 LS7.
// Do not alter the bank flags or infer card/internal waveform catalogues.
inline constexpr size_t bankOffset=151,msOffset=152,lsOffset=153;
struct Reference {int bankFlags,number; bool preset()const{return (bankFlags&3)==0;} bool reverse()const{return (bankFlags&4)!=0;}};
inline Reference reference(std::span<const uint8_t> b){
 auto f=decode(b);if(b.size()!=239||f.size()!=1||f[0].kind!="VC"||!f[0].checksum||!f[0].count)throw std::invalid_argument("Invalid normal voice");
 return {b[bankOffset],b[msOffset]*128+b[lsOffset]};
}
inline std::vector<uint8_t> stage(std::span<const uint8_t> b,int n){
 auto r=reference(b);if(!r.preset()||r.number>244||n<1||n>244)throw std::invalid_argument("Unsupported waveform selection");
 std::vector<uint8_t> out(b.begin(),b.end());out[msOffset]=uint8_t(n>>7);out[lsOffset]=uint8_t(n&127);
 unsigned sum=0;for(size_t i=6;i<out.size()-2;++i)sum+=out[i];out[out.size()-2]=uint8_t((128-sum%128)%128);return out;
}
}
