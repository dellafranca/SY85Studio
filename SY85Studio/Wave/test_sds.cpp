#include "sds.hpp"
#include <cassert>
using namespace sy85::sds;
int main(){assert(request(2,129)==Bytes({240,126,2,3,1,1,247}));Bytes h{240,126,2,1,1,1,16,0,1,0,4,0,0,0,0,0,3,0,0,127,247};auto a=header(h);assert(a.sample==129&&a.period==128&&a.length==4&&a.loopEnd==3);Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[4]=0;p[126]=247;for(size_t i=1;i<125;++i)p[125]^=p[i];assert(packet(p,2,0).size()==120);p[5]^=1;try{packet(p,2,0);return 1;}catch(const std::invalid_argument&){} for(int n=-32768;n<=32767;++n){unsigned u=n+32768;assert(decode16(u>>9,(u>>2)&127,(u&3)<<5)==n);} }
