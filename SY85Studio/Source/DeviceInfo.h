#pragma once
#include "SongSetupProbe.h"
#include <sstream>
#include <iomanip>
namespace sy85::info {
using Bytes=std::vector<uint8_t>;
using View=std::span<const uint8_t>;
inline Bytes systemRequest(uint8_t d=0){
 auto b=songsetup::request(d);
 if(!b.empty())b[13]='Y';
 return b;
}
// Optional MIDI Universal Non-Realtime inquiry, addressed to the editor's device.
inline Bytes inquiry(){return {0xf0,0x7e,0,6,1,0xf7};}
inline std::string hex(View b){
 std::ostringstream out;
 out<<std::hex<<std::uppercase<<std::setfill('0');
 for(auto v:b)out<<std::setw(2)<<int(v)<<' ';
 return out.str();
}
inline bool identity(View b){
 return b.size()==15&&b[0]==240&&b[1]==126&&b[2]==0&&b[3]==6&&b[4]==2&&b[5]==67&&b.back()==247
  &&std::all_of(b.begin()+6,b.end()-1,[](auto v){return v<128;});
}
inline bool setup(View b,char type){
 if(type=='S'&&b.size()!=68)return false; // v0.79 hardware capture
 if((type!='Y'&&type!='S')||b.size()<66||b.size()>1024||b[2]!=0||b[14]!='S'||b[15]!=type||b[30]||b[31])return false;
 try{
  auto f=decode(b);
  return f.size()==1&&f.front().checksum&&f.front().count;
 }catch(...){return false;}
}
inline std::string choice(int v,std::initializer_list<const char*> labels){
 if(v>=0&&size_t(v)<labels.size())return labels.begin()[v];
 return "Unknown ("+std::to_string(v)+")";
}
// MIDI Data Format, appended table 1 (5) and (6). Offsets are payload-relative.
inline std::string describe(View frame){
 std::ostringstream o;
 if(identity(frame)){
  o<<"Yamaha identity reply   Device 1\nFamily / model (wire bytes)   "<<hex(frame.subspan(6,4))
   <<"\nReported revision bytes   "<<hex(frame.subspan(10,4))<<"\n";
  return o.str();
 }
 bool sy=setup(frame,'Y');
 if(!sy&&!setup(frame,'S'))return "Invalid or incomplete reply\n";
 auto b=frame.subspan(32,frame.size()-34);
 auto field=[&](const char* name,auto value){o<<std::left<<std::setw(29)<<name<<value<<"\n";};
 auto toggle=[&](int i){return choice(b[i],{"Off","On"});};
 auto channel=[](int v){return v<16?std::to_string(v+1):v==16?std::string("Omni"):std::string("Keyboard");};
 if(sy){
  field("Master note shift",int(b[0])-64);field("Master fine tune",int(b[1])-64);
  field("Keyboard transmit channel",int(b[2])+1);field("Voice receive channel",channel(b[3]));
  field("Local control",toggle(4));field("Device number",b[5]==17?"All":b[5]?std::to_string(b[5]):"Off");
  field("Bulk protect",toggle(6));field("Program change",choice(b[7],{"Off","Normal","Direct","Table"}));
  field("Volume controller",b[8]==121?"Aftertouch":std::to_string(b[8]));
  field("Controller reset",toggle(9));field("Effect bypass flag",toggle(12));
  field("MDR interval",int(b[13]));field("Fixed velocity",b[21]?std::to_string(b[21]):"Off");
  field("Key velocity curve",int(b[22]));field("SRAM wave/sample start",int(b[24]));
  field("Default wave RAM",choice(b[26],{"Volatile","Non-volatile"}));
  o<<"\nPROGRAM CHANGE TABLE\n";
  if(b.size()<224)o<<"Complete table not received\n";
  else{
   o<<"Slot   Entry    Bank MSB / LSB    Program (raw)\n";
   for(int i=0;i<64;++i){
    int k=32+3*i;
    o<<char('A'+i/8)<<(i%8+1)<<"     "<<std::setw(9)<<i+1<<std::setw(5)<<int(b[k])<<"/ "<<std::setw(11)<<int(b[k+1])<<int(b[k+2])<<"\n";
   }
  }
 }else{
  field("Click",choice(b[0],{"Off","Record"}));field("Clock",choice(b[1],{"Internal","MIDI"}));
  field("Record channel",channel(b[2]));field("Record aftertouch",toggle(3));
  field("Current song",b[5]<10?std::to_string(1+b[5]):"Unknown");
  field("Record type",choice(b[6],{"Overdub","Replace","Step","Punch"}));field("MIDI control",toggle(7));
  field("Song loop",toggle(8));field("Song chain",toggle(9));
  o<<"\nRHYTHM\n";
  field("Mode",choice(b[16],{"Song","Pattern"}));field("Recording",choice(b[17],{"Real time","Step"}));
  field("Pattern number (raw)",128*b[18]+b[19]);field("Click beat index",int(b[20]));field("Quantise index",int(b[21]));
  field("Accent 1",int(b[22]));field("Accent 2",int(b[23]));field("Accent 3",int(b[24]));
  int velocity=128*b[25]+b[26];field("Fixed velocity",velocity==128?"Keyboard":std::to_string(velocity));
 }
 return o.str();
}
}
