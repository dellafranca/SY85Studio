#include "sds_receive.hpp"
#include <cassert>
using namespace sy85::sds;
Bytes makeHeader(unsigned n){return {240,126,2,1,1,1,16,0,1,0,uint8_t(n&127),uint8_t((n>>7)&127),uint8_t(n>>14),0,0,0,0,0,0,127,247};}
Bytes makePacket(unsigned seq,int value){Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[4]=seq;p[126]=247;unsigned u=value+32768;for(int i=5;i<125;i+=3){p[i]=u>>9;p[i+1]=(u>>2)&127;p[i+2]=(u&3)<<5;}for(int i=1;i<125;++i)p[125]^=p[i];return p;}
#include "sds_session.hpp"
int main(){using S=Session::State;Session s(2,129,100,2);assert(s.start(0)==request(2,129));assert(s.tick(99).empty());assert(s.tick(100)==request(2,129));auto h=makeHeader(41);auto other=h;other[2]=3;assert(s.receive(other,110).empty());assert(s.receive(h,120)[3]==127);assert(s.receive(h,121)[3]==127);assert(s.tick(220)[3]==126);auto p=makePacket(0,42);auto bad=p;bad[125]^=1;assert(s.receive(bad,221)[3]==126);assert(s.receive(p,222)[3]==127);assert(s.receive(p,223)[4]==0);assert(s.receive(makePacket(1,-42),224)[4]==1);assert(s.state()==S::complete);assert(s.result().samples().back()==-42);assert(s.receive(makePacket(1,-42),225)[3]==127);assert(s.tick(1000).empty());Session t(2,129,10,1);t.start(0);assert(t.tick(10)[3]==3);assert(t.tick(20)[3]==125);assert(t.state()==S::failed);Session c(2,129);c.start(0);assert(c.cancel()[3]==125);assert(c.receive(h,1).empty());}
