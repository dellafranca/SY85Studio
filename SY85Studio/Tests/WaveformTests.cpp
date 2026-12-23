#include "WaveformCatalog.h"
#include "AutomationVoice.h"
#include "NativeVoice.h"
#include <fstream>
#include <iostream>
#include <iterator>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
using namespace sy85;
void checksum(std::vector<uint8_t>& b){unsigned sum=0;for(size_t i=6;i<b.size()-2;++i)sum+=b[i];b[b.size()-2]=(128-sum%128)%128;}
bool refused(std::span<const uint8_t> b,int n){try{waves::stage(b,n);return false;}catch(...){return true;}}
int main(int argc,char** argv){
 CHECK(argc==2);std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> b{std::istreambuf_iterator<char>(in),{}};
 CHECK(b.size()==239);auto r=waves::reference(b);CHECK(r.preset()&&r.number==128);
 CHECK(waves::names[1]=="Piano"&&waves::names[128]=="Pad 2"&&waves::names[244]=="Sin");
 CHECK(waves::names[78]=="WoodBass"&&waves::names[97]=="SynBrs1"&&waves::names[151]=="BD1");
 CHECK(waves::search("").size()==244&&waves::search("  ").size()==244);
 CHECK(waves::search("pIaNo")==std::vector<int>{1});
 CHECK(waves::search("244")==std::vector<int>{244});
 CHECK(waves::search("synth pad 2")==std::vector<int>{128});
 CHECK(waves::search("nonexistent").empty());
 auto original=b;
 CHECK(waves::stage(b,128)==original);
 for(int n=1;n<=244;++n){
  auto v=waves::stage(b,n);CHECK(waves::reference(v).number==n);CHECK(v[152]==n/128&&v[153]==n%128);
  CHECK(v[151]==b[151]);CHECK(v[150]==b[150]);CHECK(v.size()==b.size());CHECK(decode(v)[0].checksum&&decode(v)[0].count);
  for(size_t j=0;j<b.size();++j)if(j!=152&&j!=153&&j!=237)CHECK(v[j]==b[j]);
  if(n!=128)CHECK(nativeVoice(v).wave!=nativeVoice(b).wave);
  CHECK(mappedValues(v)==mappedValues(b));
  auto outbound=editVoice(v,v[211]);CHECK(outbound[30]==127&&outbound[31]==0);CHECK(waves::reference(outbound).number==n);
 }
 CHECK(b==original);CHECK(refused(b,0)&&refused(b,245)&&refused(b,-1));
 auto flags=b;flags[151]=0x44;checksum(flags);auto staged=waves::stage(flags,244);CHECK(staged[151]==0x44&&waves::reference(staged).reverse());
 for(int bank:{1,2,3}){auto other=b;other[151]=uint8_t(bank);checksum(other);CHECK(refused(other,1));}
 auto invalid=b;invalid[152]=2;checksum(invalid);CHECK(refused(invalid,1));
 invalid=b;invalid[237]^=1;CHECK(refused(invalid,1));CHECK(refused({},1));
 // A stage adopts local data with no pending automation emissions.
 AutomationVoice session;CHECK(session.adopt(b));auto values=session.values();values[0]=42;CHECK(session.update(values,true));
 auto next=waves::stage(session.data(),244);CHECK(session.adopt(next));CHECK(session.take(100).empty());CHECK(session.values()[0]==42);
 CHECK(waves::reference(session.data()).number==244);
 std::cout<<"Waveform catalogue, packed bytes, flags, checksum and offline staging verified\n";
}
