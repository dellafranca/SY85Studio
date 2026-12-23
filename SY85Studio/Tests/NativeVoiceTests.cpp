#include "NativeVoice.h"
#include "audition.hpp"
#include <fstream>
#include <iterator>
int main(int argc,char**argv){using namespace sy85;using namespace sy85::sds;
 if(argc!=2)return 1;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto original=b;auto v=nativeVoice(b);if(v.cutoff!=b[211]||v.level!=b[148]||b!=original)return 2;
 if(v.wave!=WaveReference{b[151],b[152],b[153]})return 7;
 updateParameter(b,parameters[0],0);if(nativeVoice(b).cutoff!=0||nativeVoice(b).wave!=v.wave)return 3;
 Bytes h{240,126,2,1,1,0,16,0,122,1,4,0,0,0,0,0,0,0,0,127,247};Receiver r(h,2,1);Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[126]=247;for(int i=5;i<125;i+=3)p[i]=96;for(int i=1;i<125;++i)p[125]^=p[i];r.accept(p);
 Audition low(r,31250,60),high(r,31250,60);low.apply({0,127});high.apply({127,127});low.on(60,127);high.on(60,127);if(!(high.next()>low.next()))return 4;high.apply({127,0});if(high.next()!=0)return 5;
 if(!matchesManualAssociation(v.wave,b))return 8; b[153]^=1; unsigned sum=0;for(size_t i=6;i<b.size()-2;++i)sum+=b[i];b[b.size()-2]=(128-sum%128)%128;if(matchesManualAssociation(v.wave,b))return 9;
 b[211]^=1;try{nativeVoice(b);return 6;}catch(const std::invalid_argument&){}return 0;}
