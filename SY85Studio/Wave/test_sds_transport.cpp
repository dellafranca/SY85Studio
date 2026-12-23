#include "sds_receive.hpp"
#include <cassert>
using namespace sy85::sds;
Bytes makeHeader(unsigned n){return {240,126,2,1,1,1,16,0,1,0,uint8_t(n&127),uint8_t((n>>7)&127),uint8_t(n>>14),0,0,0,0,0,0,127,247};}
Bytes makePacket(unsigned seq,int value){Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[4]=seq;p[126]=247;unsigned u=value+32768;for(int i=5;i<125;i+=3){p[i]=u>>9;p[i+1]=(u>>2)&127;p[i+2]=(u&3)<<5;}for(int i=1;i<125;++i)p[125]^=p[i];return p;}
#include "sds_transport.hpp"
int main(){std::vector<Bytes> out;sy85::SdsTransport t(2,129,[&](const Bytes& b){out.push_back(b);},100,1);t.start(0);assert(out.back()==request(2,129));auto h=makeHeader(41);t.input(h.data(),5,1);assert(out.size()==1);t.input(h.data()+5,h.size()-5,2);assert(out.back()[3]==127);auto p=makePacket(0,42);p.insert(p.begin()+10,248);t.input(p.data(),p.size(),3);assert(out.back()[4]==0);t.tick(103);assert(out.back()[3]==126);auto q=makePacket(1,-42);t.input(q.data(),q.size(),104);assert(t.state()==Session::State::complete);assert(t.result().samples().size()==41);assert(t.result().samples().back()==-42);auto n=out.size();t.tick(1000);assert(out.size()==n);}
