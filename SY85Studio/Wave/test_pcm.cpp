#include "pcm.hpp"
#include <cassert>
int main(){std::vector<int16_t> d{0,8192,16384,24576};sy85::PCM p(d,24000,48000,60,sy85::Loop{1,3});p.on(60,127);for(float x:{0.f,.125f,.25f,.375f,.5f,.375f,.25f,.375f})assert(p.next()==x);p.off(60);assert(p.next()==0);sy85::PCM q(d,48000,48000,60);q.on(72,127);assert(q.next()==0);assert(q.next()==.5f);assert(q.next()==0);q.on(60,127);q.on(60,127);assert(q.next()==0);assert(q.next()==.5f);try{sy85::PCM bad(d,48000,48000,60,sy85::Loop{2,5});return 1;}catch(const std::invalid_argument&){} }
