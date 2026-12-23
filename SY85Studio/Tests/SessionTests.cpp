#include "SessionVoice.h"
#include <fstream>
#include <iterator>
int main(int argc,char** argv){if(argc!=2)return 1;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});if(!sy85::validSessionVoice(b))return 2;auto original=b;sy85::updateParameter(b,sy85::parameters[0],42);if(!sy85::validSessionVoice(b)||b[211]!=42)return 3;for(size_t i=0;i<b.size();++i)if(i!=211&&i!=237&&b[i]!=original[i])return 4;b[100]^=1;if(sy85::validSessionVoice(b))return 5;b.pop_back();if(sy85::validSessionVoice(b)||sy85::validSessionVoice({}))return 6;return 0;}
