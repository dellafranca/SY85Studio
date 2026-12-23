#include "pcm.hpp"
#include <cassert>
int main(){std::vector<int16_t> d{16384};sy85::PCM p(d,100,100,60,sy85::Loop{0,1},sy85::Envelope{.02,.02,.5,.02});p.on(60,127);assert(p.next()==.25f);assert(p.next()==.5f);assert(p.next()==.375f);assert(p.next()==.25f);assert(p.next()==.25f);p.off(60);assert(p.next()==.125f);p.off(60);assert(p.next()==0);assert(p.next()==0);p.on(60,0);assert(p.next()==0);try{sy85::PCM bad(d,100,100,60,{},sy85::Envelope{0,0,2,0});return 1;}catch(const std::invalid_argument&){} }
