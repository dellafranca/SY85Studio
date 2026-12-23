#include "audition.hpp"
#include <cassert>
int main(){using namespace sy85; using namespace sy85::sds;
 Bytes h{240,126,2,1,1,0,16,0,122,1,4,0,0,0,0,0,0,0,0,127,247}; // period 32000 ns
 Receiver r(h,2,1); Bytes p(127);p[0]=240;p[1]=126;p[2]=2;p[3]=2;p[126]=247;
 for(int i=5;i<125;i+=3)p[i]=96;for(int i=1;i<125;++i)p[125]^=p[i];r.accept(p);
 Audition a(r,31250,60);a.on(60,127);assert(a.next()==.5f);a.off(60);assert(a.next()==0);a.on(72,127);assert(a.next()==.5f);assert(a.next()==.5f);assert(a.next()==0);
}
