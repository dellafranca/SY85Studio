// Historical generator: compile against v1.0.0 headers only. Never send these frames to hardware.
#include "BridgeState.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
#include <iomanip>
using namespace sy85;
using B=std::vector<uint8_t>;
B frame(const char* id,int size,int slot) {
 B x(size);x[0]=0xf0;x[1]=0x43;x[3]=0x7a;x[4]=(size-8)/128;x[5]=(size-8)%128;
 std::copy_n(id,10,x.begin()+6);x[30]=0;x[31]=slot;x.back()=0xf7;
 return x;
}
void dump(const char* name,const B& b){
 assert(!b.empty()&&decodeProjectState(b));
 std::cout<<name<<" "<<std::dec<<b.size()<<" ";
 for(auto x:b)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<int(x);
 std::cout<<"\n";
}
int main(){
 std::ifstream f("Tests/fixtures/test.syx",std::ios::binary);
 B v((std::istreambuf_iterator<char>(f)),{});assert(validSessionVoice(v));
 auto p=frame("LM  0065PF",pf::wireSize,1);
 for(int l=0;l<4;l++){auto i=pf::layerOffset(l);p[i+1]=1;p[i+2]=1;p[i+3]=l;p[i+6]=64;p[i+7]=32;p[i+13]=127;p[i+14]=1;p[i+15]=127;}
 pf::checksum(p);assert(pf::validRaw(p));
 auto m=frame("LM  0065MU",multi::wireSize,3);
 for(int l=0;l<16;l++){multi::put(m,l,0,0x10);multi::put(m,l,1,0xc0);multi::put(m,l,2,100);multi::put(m,l,3,64);multi::put(m,l,4,64);multi::put(m,l,5,32);}
 multi::put(m,1,1,0x81);multi::checksum(m);assert(multi::valid(m));
 auto stored=v;stored[30]=0;stored[31]=0;multi::checksum(stored);
 B archive=stored;archive.insert(archive.end(),p.begin(),p.end());
 assert(multi::dependencies::validArchive(archive));
 std::array<std::optional<ProgramSelect>,2> slots{ProgramSelect{false,2,17,3},ProgramSelect{true,0,1,2}};
 dump("voice",encodeProjectState(false,v));
 dump("voiceBridge",encodeProjectState(true,v));
 dump("performance",encodeStateWithSlots(encodeProjectState(true,v,p,true),slots));
 dump("multi",encodeProjectState(true,v,p,false,m,true));
 dump("multiArchiveSlots",encodeStateWithSlots(encodeProjectState(true,v,p,false,m,true,archive),slots));
}
