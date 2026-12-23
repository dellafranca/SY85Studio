#include "EffectsWire.h"
#include "BridgeSafety.h"
#include "AutomationVoice.h"
#include <fstream>
#include <iterator>
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed line "<<__LINE__<<" " #x "\n";return 1;}}while(0)
using namespace sy85;
int main(int argc,char** argv){
 CHECK(argc==2);std::ifstream f(argv[1],std::ios::binary);pf::Bytes b((std::istreambuf_iterator<char>(f)),{});
 CHECK(fx::valid(b)&&fx::algorithms.size()==91);
 CHECK(fx::name(25)=="EG Chorus"&&fx::name(90)=="Phaser & Phaser"&&fx::name(91)=="Unknown");
 CHECK(fx::type(b,0)==25&&fx::type(b,1)==1);
 CHECK(fx::algorithms[1].parameters[2]=="Diffusion"&&fx::algorithms[23].parameters[1]=="Enhance [%]");
 auto values=mappedValues(b);CHECK(values[44]==2&&values[45]==25&&values[46]==1&&values[47]==71&&values[48]==82&&values[49]==63&&values[50]==54&&values[51]==47&&values[52]==36);
 // The synthetic fixture exercises Hall1 in FX2 with nonzero packed integer inputs.
 CHECK(fx::value(b,1,2)==7&&fx::value(b,1,3)==3&&fx::value(b,1,4)==42);
 CHECK(!fx::value(b,0,2)&&!fx::value(b,1,0)&&!fx::value(b,-1,3)&&!fx::value(b,2,3));
 for(auto c:fx::candidates){
  // synthetic second fixture exercises both unit offsets and all candidate bounds.
  for(int unit=0;unit<2;++unit){
   auto v=b;v[34+unit]=uint8_t(c.algorithm);auto at=42+26*unit+c.relative;
   for(int i=0;i<c.width;++i)v[at-i]=0;
   pf::checksum(v);CHECK(fx::value(v,unit,c.parameter)==0);
   auto changed=fx::stage(v,unit,c.parameter,c.maximum);CHECK(changed&&fx::value(*changed,unit,c.parameter)==c.maximum&&fx::valid(*changed)&&fx::candidateEdit(v,*changed));
   auto other=*changed;other[36]^=1;pf::checksum(other);CHECK(!fx::candidateEdit(v,other));
   for(size_t i=0;i<v.size();++i)if(i!=size_t(at)&&i!=v.size()-2)CHECK(v[i]==(*changed)[i]);
   CHECK(!fx::stage(v,unit,c.parameter,c.maximum+1));CHECK(!fx::stage(v,unit,c.parameter,-1));
   v[at-1]=1;pf::checksum(v);CHECK(!fx::stage(v,unit,c.parameter,0));
  }
 }
 for(int d=0;d<16;++d)for(bool pf:{false,true})for(int u:{0,1})for(int a=0;a<=90;++a){
  auto m=fx::typePacket(pf,u,a,d);CHECK(fx::isTypePacket(m,d)&&allowedBridgeTx(m));
  m[9]=91;CHECK(!allowedBridgeTx(m));m[9]=90;m[8]=1;CHECK(!allowedBridgeTx(m));
 }
 CHECK(fx::typePacket(false,2,5).empty()&&fx::typePacket(true,0,91).empty());
 auto c=fx::stage(b,1,3,2);CHECK(c&&allowedBridgeTx(editVoice(*c,(*c)[211])));auto permanent=*c;permanent[30]=1;pf::checksum(permanent);CHECK(!allowedBridgeTx(permanent));
 // Synthetic Performance with a valid layer layout; exercise stage only (no
 // learned algorithm data shipped). Full packet still requires edit-buffer address.
 pf::Bytes performance(pf::wireSize,0);performance[0]=240;performance[1]=67;performance[3]=122;performance[4]=2;performance[5]=26;performance.back()=247;
 std::string id="LM  0065PF";std::copy(id.begin(),id.end(),performance.begin()+6);performance[34]=1;performance[35]=23;
 for(int l=0;l<4;++l){auto at=pf::layerOffset(l);performance[at+6]=64;performance[at+7]=32;performance[at+13]=127;performance[at+14]=1;performance[at+15]=127;}
 pf::checksum(performance);CHECK(pf::layout(performance)&&!allowedBridgeTx(performance));
 auto stagedPerformance=fx::stage(performance,0,2,7);CHECK(stagedPerformance&&fx::candidateEdit(performance,*stagedPerformance)&&!allowedBridgeTx(*stagedPerformance));
 CHECK(allowedBridgeTx(pf::editBuffer(*stagedPerformance)));
 AutomationVoice automation;CHECK(automation.adopt(b));auto changedValues=automation.values();changedValues[45]=1;changedValues[46]=25;CHECK(!automation.update(changedValues,true)&&automation.data()==b&&automation.take(4).empty());CHECK(!automation.receive(45,1));
 return 0;
}
