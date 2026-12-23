#include "PatchLibrary.h"
#include "BridgeSafety.h"
#include "AutomationVoice.h"
#include <fstream>
#include <iostream>
#include <iterator>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
using namespace sy85;
using namespace sy85::library;
Bytes load(const char* path){std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};}
void fix(Bytes& b){auto n=b.size()-8;b[4]=uint8_t(n>>7);b[5]=uint8_t(n&127);unsigned sum=0;for(size_t i=6;i<b.size()-2;++i)sum+=b[i];b[b.size()-2]=(128-sum%128)%128;}
template<class F>bool fails(F f){try{f();return false;}catch(...){return true;}}
int main(int argc,char** argv){
 CHECK(argc>=2);auto b=load(argv[1]);CHECK(validSessionVoice(b));auto old=b;
 // A memory-addressed voice is archived unchanged. Only explicit editVoice
 // creates a bridge-allowed edit-buffer message.
 b[30]=3;b[31]=17;fix(b);CHECK(!allowedBridgeTx(b));
 Bytes longVoice=b;longVoice.insert(longVoice.end()-2,123);fix(longVoice);
 Bytes perf=b;perf[14]='P';perf[15]='F';fix(perf);
 Bytes corrupt=b;corrupt[237]^=1;
 Bytes wrongCount=b;wrongCount[5]^=1;
 Bytes mixed;for(auto& raw:{b,longVoice,perf,corrupt,wrongCount})mixed.insert(mixed.end(),raw.begin(),raw.end());
 Collection c;auto custom=c.create("My voices");auto bank=c.import("Factory test",mixed);
 CHECK(c.entryCount()==5&&c.banks().size()==2&&c.byteCount()==mixed.size());
 CHECK(exportBank(c.banks()[bank])==mixed);CHECK(c.at({bank,0}).raw==b&&c.at({bank,0}).editable);
 CHECK(c.at({bank,0}).address=="3:17"&&c.at({bank,0}).name=="SP Test1");
 CHECK(c.at({bank,1}).raw==longVoice&&!c.at({bank,1}).editable);
 CHECK(!c.at({bank,2}).editable&&!c.at({bank,3}).editable&&!c.at({bank,4}).editable);
 CHECK(c.search("factory test1").size()==5);CHECK(c.search("performance").size()==1);
 CHECK(c.search("pad 2").size()==2);CHECK(c.search("3:17").size()==5);
 CHECK(c.search("does-not-exist").empty());CHECK(c.search("",int(custom)).empty());
 c.add(custom,old);c.copy({bank,0},custom);CHECK(c.banks()[custom].entries.size()==2);CHECK(c.at({custom,1}).raw==b);
 auto saved=c.serialize();auto reopened=Collection::deserialize(saved);
 CHECK(reopened.serialize()==saved);CHECK(exportBank(reopened.banks()[bank])==mixed);
 reopened.remove({custom,0});CHECK(reopened.at({custom,0}).raw==b);CHECK(c.entryCount()==7);
 reopened.merge(c);CHECK(reopened.entryCount()==13&&reopened.banks().size()==4);
 CHECK(reopened.banks()[2].name=="My voices (2)");
 // malformed or non-bulk input never partially changes the collection
 auto before=c.serialize();auto truncated=mixed;truncated.pop_back();CHECK(fails([&]{c.import("Bad",truncated);}));
 CHECK(c.serialize()==before);CHECK(fails([&]{c.import("Bad",Bytes{0xf0,0x7e,0xf7});}));
 auto request=requestVoice();CHECK(fails([&]{c.import("Request",request);}));
 auto damaged=saved;damaged.pop_back();CHECK(fails([&]{Collection::deserialize(damaged);}));
 damaged=saved;damaged.push_back(0);CHECK(fails([&]{Collection::deserialize(damaged);}));
 damaged=saved;damaged[7]=2;CHECK(fails([&]{Collection::deserialize(damaged);}));
 CHECK(fails([&]{c.create("");}));CHECK(fails([&]{c.create(std::string(121,'a'));}));
 CHECK(c.serialize()==before);
 // Local staging adopts exact raw snapshot and clears pending edits.
 AutomationVoice session;CHECK(session.adopt(old));auto params=session.values();params[0]=10;session.update(params,true);
 CHECK(session.adopt(c.at({bank,0}).raw));CHECK(session.data()==b&&session.take(100).empty());
 auto command=editVoice(session.data(),session.data()[211]);CHECK(allowedBridgeTx(command)&&command[30]==127&&command[31]==0);
 for(size_t i=0;i<b.size();++i)if(i!=2&&i!=30&&i!=31&&i!=237)CHECK(command[i]==b[i]);
 CHECK(c.at({bank,0}).raw==b);
 // Actual user-owned files optional, never distributed with the source.
 for(int a=2;a<argc;++a){
  auto actual=load(argv[a]);CHECK(!actual.empty());Collection real;auto i=real.import("Actual bank",actual);
  CHECK(exportBank(real.banks()[i])==actual);auto reload=Collection::deserialize(real.serialize());
  CHECK(exportBank(reload.banks()[i])==actual);
  size_t editable=0,exceptions=0;
  for(auto& e:real.banks()[i].entries){editable+=e.editable;exceptions+=e.status.find("checksum")!=std::string::npos||e.status.find("length")!=std::string::npos;CHECK(e.editable==pf::layout(e.raw));}
  std::cout<<"Actual bank: "<<real.entryCount()<<" frames, "<<editable<<" editable, "<<exceptions<<" checksum/length exceptions, exact roundtrip\n";
 }
 std::cout<<"Library import, search, copy, persistence, malformed input, offline stage and edit-buffer guard verified\n";
}
