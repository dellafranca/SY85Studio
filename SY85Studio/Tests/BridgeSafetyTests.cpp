#include "BridgeSafety.h"
#include "../Wave/sds.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed: " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 CHECK(argc==2);
 std::ifstream f(argv[1],std::ios::binary);
 std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
 for(int d=0;d<16;++d){
  CHECK(allowedBridgeTx(requestVoice(d)));
  auto setup=songsetup::request(d);
  CHECK(setup.size()==31&&setup[12]=='S'&&setup[13]=='S'&&setup[28]==0&&setup[29]==0);
  CHECK(allowedBridgeTx(setup));
  for(int i:{28,29}){auto wrong=setup;wrong[i]=1;CHECK(!allowedBridgeTx(wrong));}
  auto invalidSetup=setup;invalidSetup[13]='X';CHECK(!allowedBridgeTx(invalidSetup));
  CHECK(allowedBridgeTx(remoteExit(true,d)));CHECK(allowedBridgeTx(remoteExit(false,d)));
  CHECK(allowedBridgeTx(remoteSong(true,d)));CHECK(allowedBridgeTx(remoteSong(false,d)));
  for(bool inc:{false,true})for(bool press:{false,true})CHECK(allowedBridgeTx(remoteSongStep(inc,press,d)));
  for(int key=0;key<128;++key){auto remote=remoteSong(true,d);remote[7]=uint8_t(key);CHECK(allowedBridgeTx(remote)==(key==4||key==11||key==12||key==13||key==25||key==32||key==33));}
  auto invalidRemote=remoteSong(true,d);invalidRemote[9]=63;CHECK(!allowedBridgeTx(invalidRemote));
  for(const auto& p:parameters) {
   CHECK(allowedBridgeTx(parameterChange(p,p.minimum,d)));
   CHECK(allowedBridgeTx(parameterChange(p,p.maximum,d)));
   if(p.minimum>0){auto invalid=parameterChange(p,p.minimum,d);invalid[9]=p.minimum-1;CHECK(!allowedBridgeTx(invalid));}
   if(p.maximum<127){auto invalid=parameterChange(p,p.minimum,d);invalid[9]=p.maximum+1;CHECK(!allowedBridgeTx(invalid));}
  }
  auto edit=editVoice(b,65,d);CHECK(allowedBridgeTx(edit));
  // Recompute checksum after changing address; permanent destination must still fail.
  edit[30]=0;edit[31]=1;unsigned sum=0;for(size_t i=6;i<edit.size()-2;++i)sum+=edit[i];edit[237]=(128-sum%128)%128;
  CHECK(!allowedBridgeTx(edit));
  edit=editVoice(b,65,d);edit[100]^=1;CHECK(!allowedBridgeTx(edit));
 }
 auto req=requestVoice();req[28]=0;CHECK(allowedBridgeTx(req));
 // Exact addressed reads are supported, not arbitrary addresses or writes.
 for(int bank=0;bank<4;++bank)for(int program=0;program<64;++program){
  using namespace sy85::multi::dependencies;
  for(auto kind:{Kind::voice,Kind::performance}){
   const Slot target{kind,bank,program};auto r=storedRequest(target);
   CHECK(!r.empty()==readableSlot(target));
   if(r.empty())continue;
   CHECK(allowedBridgeTx(r));CHECK(r[28]==bank*3&&r[29]==program);
   auto wrong=r;wrong[15]=1;CHECK(!allowedBridgeTx(wrong));
   wrong=r;wrong[28]=1;CHECK(!allowedBridgeTx(wrong));
   wrong=r;wrong[2]=0;CHECK(!allowedBridgeTx(wrong));
  }
 }
 CHECK(allowedBridgeTx(sds::request(0,0)));
 for(auto c:{0x7d,0x7e,0x7f})CHECK(allowedBridgeTx(std::vector<uint8_t>{240,126,0,uint8_t(c),0,247}));
 CHECK(!allowedBridgeTx(std::vector<uint8_t>{240,126,0,1,0,247}));
 CHECK(!allowedBridgeTx(std::vector<uint8_t>{240,126,0,2,0,247}));
 CHECK(!allowedBridgeTx(std::vector<uint8_t>{240,67,0,247}));
 CHECK(!allowedBridgeTx(std::vector<uint8_t>{144,60,100}));
 CHECK(!allowedBridgeTx(std::vector<uint8_t>{240,67,247}));
 return 0;
}
