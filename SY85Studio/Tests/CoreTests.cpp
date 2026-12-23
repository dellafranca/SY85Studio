#include "Codec.h"
#include <iostream>
#include <fstream>
#include <iterator>
int main(int argc,char** argv){try{
 for(auto kind:{"VC","PF"}){size_t n=std::string(kind)=="VC"?239:290;std::vector<uint8_t> b(n);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(n-8)/128;b[5]=(n-8)%128;std::string id=std::string("LM  0065")+kind;std::copy(id.begin(),id.end(),b.begin()+6);std::string name="TestName";std::copy(name.begin(),name.end(),b.begin()+105);unsigned sum=0;for(size_t i=6;i<n-2;++i)sum+=b[i];b[n-2]=(128-sum%128)%128;b.back()=0xf7;auto f=sy85::decode(b).at(0);if(!f.checksum||!f.count||f.name!=name||f.kind!=kind)return 1;b[50]^=1;if(sy85::decode(b).at(0).checksum)return 2;b[5]^=1;if(sy85::decode(b).at(0).count)return 3;}
 bool rejected=false;try{sy85::decode(std::vector<uint8_t>{0xf0});}catch(...){rejected=true;}if(!rejected)return 4;
 for(int i=1;i<argc;++i){std::ifstream in(argv[i],std::ios::binary);if(!in)return 5;std::vector<uint8_t>b((std::istreambuf_iterator<char>(in)),{});auto fs=sy85::decode(b);size_t ok=0;for(auto& f:fs){if(f.kind=="VC"||f.kind=="PF"){if(!f.checksum||!f.count)return 6;++ok;}}std::cout<<argv[i]<<": "<<ok<<" voice/performance frames verified\n";}return 0;}catch(const std::exception& e){std::cerr<<e.what();return 7;}}
