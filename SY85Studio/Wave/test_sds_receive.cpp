#include "sds_receive.hpp"
#include <cassert>
using namespace sy85::sds;
Bytes makeHeader(unsigned n){return {240,126,2,1,1,1,16,0,1,0,uint8_t(n&127),uint8_t((n>>7)&127),uint8_t(n>>14),0,0,0,0,0,0,127,247};}
Bytes makePacket(unsigned seq,int value){Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[4]=seq;p[126]=247;unsigned u=value+32768;for(int i=5;i<125;i+=3){p[i]=u>>9;p[i+1]=(u>>2)&127;p[i+2]=(u&3)<<5;}for(int i=1;i<125;++i)p[125]^=p[i];return p;}
int main(){Receiver r(makeHeader(5121),2,129);try{r.samples();return 1;}catch(const std::logic_error&){} auto p=makePacket(0,-123);assert(r.accept(p)==Bytes({240,126,2,127,0,247}));assert(r.accept(p)==Bytes({240,126,2,127,0,247}));auto bad=makePacket(1,5);bad[125]^=1;try{r.accept(bad);return 2;}catch(const std::invalid_argument&){}try{r.accept(makePacket(2,5));return 3;}catch(const std::invalid_argument&){}for(unsigned i=1;i<129;++i)r.accept(makePacket(i%128,int(i)));assert(r.complete());auto& s=r.samples();assert(s.size()==5121&&s[39]==-123&&s[40]==1&&s.back()==128);assert(r.accept(makePacket(0,128))[4]==0);try{r.accept(makePacket(1,0));return 4;}catch(const std::logic_error&){} }
