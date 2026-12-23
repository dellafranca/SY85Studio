#include "sds_encode.hpp"
#include "sds_receive.hpp"
#include <cassert>
using namespace sy85::sds;
int main(){std::vector<int16_t> pcm(5201);for(size_t i=0;i<pcm.size();++i)pcm[i]=int16_t(int(i*97%65536)-32768);pcm[1]=32767;pcm[2]=0;auto h=encodeHeader(2,129,45351,unsigned(pcm.size()));Receiver r(h,2,129);assert(r.metadata().period==45351);assert(r.metadata().loopType==127);for(size_t i=0;i<pcm.size();i+=40){auto seq=unsigned(i/40)%128;auto p=encodePacket(2,seq,std::span<const int16_t>(pcm).subspan(i,std::min<size_t>(40,pcm.size()-i)));assert(r.accept(p)[4]==seq);}assert(r.complete());assert(r.samples()==pcm);auto p=encodePacket(2,0,std::span<const int16_t>(pcm).first(3));assert(p[5]==0&&p[6]==0&&p[7]==0);assert(p[8]==127&&p[9]==127&&p[10]==96);assert(p[11]==64&&p[12]==0&&p[13]==0);try{encodeHeader(127,0,1,1);return 1;}catch(const std::invalid_argument&){}try{encodePacket(2,128,pcm);return 2;}catch(const std::invalid_argument&){} }
