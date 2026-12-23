#include "pcm.hpp"
int main(){using namespace sy85;std::vector<int16_t> data(64,16384);PCM p(data,32000,32000,60,Loop{0,64},Envelope{0,0,1,2});p.on(60,127);p.on(64,127);if(p.next()<.9f)return 1;p.off(60);if(p.next()<.9f)return 2;p.panic();for(int i=0;i<100;++i)if(p.next()!=0)return 3;p.on(60,127);if(p.next()!=.5f)return 4;return 0;}
