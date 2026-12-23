#include "sds_receive.hpp"
#include "wav_export.hpp"
#include <cassert>
using namespace sy85::sds;
Bytes makeHeader(unsigned n){return {240,126,2,1,1,1,16,0,1,0,uint8_t(n&127),uint8_t((n>>7)&127),uint8_t(n>>14),0,0,0,0,0,0,127,247};}
Bytes makePacket(unsigned seq,int value){Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[4]=seq;p[126]=247;unsigned u=value+32768;for(int i=5;i<125;i+=3){p[i]=u>>9;p[i+1]=(u>>2)&127;p[i+2]=(u&3)<<5;}for(int i=1;i<125;++i)p[125]^=p[i];return p;}
int main(){Receiver r(makeHeader(2),2,129);try{wav(r);return 1;}catch(const std::logic_error&){}r.accept(makePacket(0,-123));auto b=wav(r);assert(b.size()==48);assert(b[0]=='R'&&b[8]=='W'&&b[36]=='d');assert(b[4]==40&&b[40]==4);assert(b[44]==133&&b[45]==255&&b[46]==133&&b[47]==255);assert((unsigned(b[24])|(unsigned(b[25])<<8)|(unsigned(b[26])<<16)|(unsigned(b[27])<<24))==7812500);}
