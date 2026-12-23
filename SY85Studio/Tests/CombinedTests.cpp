#include "Codec.h"
#include "sds_transport.hpp"
#include "pcm.hpp"
#include <iostream>
int main(){
 auto voice=sy85::requestVoice();
 std::vector<sy85::sds::Bytes> sent;
 sy85::SdsTransport t(0,0,[&](const auto& b){sent.push_back(b);});
 t.start(0); t.input(voice.data(),voice.size(),1);
 if(sent.size()!=1 || t.state()!=sy85::sds::Session::State::header)return 1;
 t.cancel(); if(sent.size()!=2)return 2;
 std::vector<int16_t> samples{16384,16384};sy85::PCM p(samples,32000,32000,60);p.on(60,127);
 if(p.next()!=0.5f)return 3;
 std::cout<<"Combined codec, SDS and PCM smoke test passed\n";
}
