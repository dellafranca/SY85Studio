#include "BridgeSafety.h"
#include "Monitor.h"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<__LINE__<<" failed: " #x "\n";return 1;}}while(0)
using namespace sy85;
static info::Bytes frame(char kind,int n){
 auto q=kind=='Y'?info::systemRequest():songsetup::request();
 info::Bytes b{240,67,0,122,uint8_t((n+26)/128),uint8_t((n+26)%128)};
 b.insert(b.end(),q.begin()+4,q.end()-1);
 b.resize(34+n);b.back()=247;multi::checksum(b);return b;
}
int main(){
 for(int d=0;d<16;++d){
  auto q=info::systemRequest(d);
  CHECK(q.size()==31&&q[2]==32+d&&q[12]=='S'&&q[13]=='Y'&&q[28]==0&&q[29]==0);
  CHECK(allowedBridgeTx(q));q[29]=1;CHECK(!allowedBridgeTx(q));
 }
 CHECK(info::systemRequest(16).empty());
 auto q=info::inquiry();CHECK(allowedBridgeTx(q));q[2]=127;CHECK(!allowedBridgeTx(q));
 info::Bytes id{240,126,0,6,2,67,1,2,3,4,5,6,7,8,247};
 CHECK(info::identity(id)&&!allowedBridgeTx(id));
 CHECK(info::describe(id).find("05 06 07 08")!=std::string::npos);
 for(int i:{0,1,2,3,4,5,14}){auto bad=id;bad[i]^=1;CHECK(!info::identity(bad));}
 auto sy=frame('Y',224);sy[32]=64;sy[33]=63;sy[35]=16;sy[37]=17;sy[39]=2;sy[40]=121;
 sy[253]=12;sy[254]=23;sy[255]=45;multi::checksum(sy);
 CHECK(info::setup(sy,'Y')&&!info::setup(sy,'S')&&!allowedBridgeTx(sy));
 auto a=info::describe(sy);
 for(auto t:{"Omni","Direct","Aftertouch","64       12","23","45"})CHECK(a.find(t)!=std::string::npos);
 auto ss=frame('S',34);ss[37]=9;ss[57]=1;ss[58]=0;multi::checksum(ss);
 CHECK(info::setup(ss,'S')&&songsetup::selected(ss)==9&&!allowedBridgeTx(ss));
 CHECK(info::describe(ss).find("Keyboard")!=std::string::npos);
 CHECK(info::describe(ss).find("10")!=std::string::npos);
 for(auto b:{ss,sy}){
  for(int i:{0,1,2,3,4,5,7,14,15,30,31,32,int(b.size()-2),int(b.size()-1)}){
   auto bad=b;bad[i]^=1;CHECK(!info::setup(bad,b[15]));
  }
  for(size_t i=0;i<b.size();++i)CHECK(!info::setup(info::View(b).first(i),b[15]));
 }
 CHECK(info::describe(sy).find("H8")!=std::string::npos);
 CHECK(!info::setup(frame('S',33),'S'));
 CHECK(!info::setup(frame('S',35),'S'));
 SlotHistory h;
 CHECK(initialModeAllowed(true,1,h,false));
 CHECK(!initialModeAllowed(false,1,h,false));
 CHECK(!initialModeAllowed(false,7,h,true));
 CHECK(initialModeAllowed(false,0,h,false));
 for(bool perf:{false,true}){
  auto first=modeRecallTarget(h,perf,true,false,3,true);CHECK(first&&first->slot==0&&first->bank==0);
  h.begin({perf,1,uint8_t(perf?6:4),3},9);CHECK(!initialModeAllowed(true,0,h,perf));CHECK(h.confirm(perf,9));CHECK(!initialModeAllowed(true,0,h,perf));
 }
 for(bool perf:{false,true}){
  h.begin({perf,0,1,3},9);CHECK(!h.confirm(perf,10));
  auto last=modeRecallTarget(h,perf,false,true,3,true);CHECK(last&&last->slot==(perf?6:4));
  CHECK(!modeRecallTarget(h,perf,false,false,3,true));
 }
}
