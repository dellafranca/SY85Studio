#include "VoiceReadback.h"
#include "LiveEditGate.h"
#include <fstream>
#include <iterator>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 using namespace sy85;
 CHECK(argc==2);
 std::ifstream f(argv[1],std::ios::binary);
 std::vector<uint8_t> raw{std::istreambuf_iterator<char>(f),{}};
 CHECK(validSessionVoice(raw));
 auto b=editVoice(raw,raw[211]);
 CHECK(matchesVoiceReadback(b,2000,1000));
 CHECK(matchesVoiceReadback(b,2000,2000));
 CHECK(!matchesVoiceReadback(b,0,0));
 CHECK(!matchesVoiceReadback(b,2000,2001));
 CHECK(!matchesVoiceReadback({},2000,1000));
 auto bad=b;bad[2]=1;CHECK(validSessionVoice(bad));CHECK(!matchesVoiceReadback(bad,2000,1000));
 bad=b;bad[30]=0;bad[237]=(bad[237]+127)%128;CHECK(validSessionVoice(bad));CHECK(!matchesVoiceReadback(bad,2000,1000));
 bad=b;bad[31]=1;bad[237]=(bad[237]+127)%128;CHECK(validSessionVoice(bad));CHECK(!matchesVoiceReadback(bad,2000,1000));
 bad=b;bad[211]^=1;CHECK(!matchesVoiceReadback(bad,2000,1000));
 bad=b;bad.pop_back();CHECK(!matchesVoiceReadback(bad,2000,1000));
 LiveEditGate gate;
 CHECK(!gate.active());
 if(matchesVoiceReadback(b,2000,1000))gate.synchronise(true,true,false);
 CHECK(gate.active());
 auto edited=b;updateParameter(edited,parameters[0],42);
 CHECK(validSessionVoice(edited));CHECK(edited[211]==42);
 for(size_t i=0;i<b.size();++i)if(i!=211&&i!=237)CHECK(edited[i]==b[i]);
 gate.reset();CHECK(!gate.active());
 std::cout<<"Requested current voice validated; no authority from stale/wrong-device/wrong-address/corrupt/late snapshots; live gate and unknown bytes preserved\n";
}
