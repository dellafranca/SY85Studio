#include "Codec.h"
#include <fstream>
#include <iterator>
int main(int argc,char** argv){if(argc!=2)return 1;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> original((std::istreambuf_iterator<char>(f)),{});for(auto p:sy85::parameters){for(int v=p.minimum;v<=p.maximum;++v){auto b=original;sy85::updateParameter(b,p,v);if(!sy85::decode(b)[0].checksum||b[p.offset]!=v)return 2;for(size_t i=0;i<b.size();++i)if(i!=size_t(p.offset)&&i!=237&&b[i]!=original[i])return 3;auto m=sy85::parameterChange(p,v);if(m[6]*128+m[7]!=p.number||m[9]!=v)return 4;}}return 0;}
