#include "AutomationVoice.h"
#include "BridgeSafety.h"
#include <fstream>
#include <set>
#include <iostream>
using namespace sy85;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 CHECK(argc==2);std::ifstream f(argv[1],std::ios::binary);
 std::vector<uint8_t> original((std::istreambuf_iterator<char>(f)),{});
 CHECK(validSessionVoice(original));CHECK(automationCount==70);
 std::set<int> ids,offsets;for(const auto& p:parameters){CHECK(ids.insert(p.number).second);CHECK(offsets.insert(p.offset).second);}
 AutomationVoice v;CHECK(v.adopt(original));CHECK(v.data()==original);CHECK(v.take(automationCount).empty());
 auto values=v.values();CHECK(!v.update(values,false));CHECK(v.data()==original);
 values[0]=42;CHECK(v.update(values,false));CHECK(v.data()[211]==42);CHECK(v.take(automationCount).empty());CHECK(validSessionVoice(v.data()));
 for(size_t i=0;i<original.size();++i)if(i!=211&&i!=237)CHECK(v.data()[i]==original[i]);
 CHECK(!v.update(values,true));CHECK(v.take(automationCount).empty()); // arm never replays offline edits
 values[0]=43;CHECK(v.update(values,true));values[0]=44;CHECK(v.update(values,true));
 auto batch=v.take(3);CHECK(batch.size()==1&&batch[0].index==0&&batch[0].value==44);
 CHECK(allowedBridgeTx(parameterChange(parameters[batch[0].index],batch[0].value)));
 CHECK(v.take(3).empty());
 for(size_t i=0;i<automationCount;++i)values[i]=values[i]!=parameters[i].minimum?parameters[i].minimum:parameters[i].maximum;
 CHECK(v.update(values,true));
 std::set<size_t> sent;for(size_t n=0;n<automationCount;++n){auto b=v.take(3);CHECK(b.size()<=3);if(b.empty())break;for(auto c:b)CHECK(sent.insert(c.index).second);}
 CHECK(sent.size()==automationCount-2);CHECK(v.data()[34]==original[34]&&v.data()[35]==original[35]);CHECK(validSessionVoice(v.data()));
 values[0]=77;CHECK(v.update(values,true));CHECK(v.receive(0,66));CHECK(v.take(3).empty());CHECK(v.data()[211]==66);
 values=v.values();values[0]=88;CHECK(v.update(values,true));v.clearPending();CHECK(v.take(automationCount).empty());
 CHECK(v.adopt(original));CHECK(v.data()==original);CHECK(v.take(automationCount).empty()); // patch reload clears pending
 // A raw byte outside an editor's mapped maximum must survive unless explicitly edited.
 auto unusual=original;unusual[parameters[1].offset]=127;unsigned sum=0;for(size_t i=6;i<unusual.size()-2;++i)sum+=unusual[i];unusual[237]=(128-sum%128)%128;
 CHECK(v.adopt(unusual));values=v.values();CHECK(values[1]==99);CHECK(!v.update(values,true));CHECK(v.data()==unusual);
 values[0]=values[0]==0?1:0;CHECK(v.update(values,true));CHECK(v.data()[parameters[1].offset]==127);CHECK(validSessionVoice(v.data()));
 auto corrupt=original;corrupt[100]^=1;CHECK(!v.adopt(corrupt));CHECK(v.loaded());
 CHECK(v.adopt({}));CHECK(v.data().empty());CHECK(!v.update(values,true));CHECK(v.take(automationCount).empty());
 return 0;
}
