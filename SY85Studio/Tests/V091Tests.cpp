#include "EffectsWire.h"
#include "FxAutoGesture.h"
#include "DeferredBrowse.h"
#include "BrowserScope.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream f(argv[1],std::ios::binary);pf::Bytes voice((std::istreambuf_iterator<char>(f)),{});
 assert(fx::valid(voice));
 int shared=0,original=0;
 for(int a=0;a<int(fx::algorithms.size());++a)for(int p=0;p<8;++p){
  auto* c=fx::candidate(a,p);if(!c)continue;
  c->shared?++shared:++original;
  assert(c->relative==fx::lastByte[p]&&c->width==fx::slotWidth(p));
  for(int unit=0;unit<2;++unit){
   auto b=voice;b[34+unit]=uint8_t(a);
   const int offset=42+26*unit+c->relative;
   for(int i=0;i<c->width;++i)b[offset-i]=0;
   pf::checksum(b);
   for(int v=0;v<=c->maximum;++v){
    auto n=fx::stage(b,unit,p,v);
    assert(n&&fx::value(*n,unit,p)==v);
    if(v)assert(fx::candidateEdit(b,*n));
    for(size_t i=0;i<b.size();++i)if(i!=size_t(offset)&&i!=b.size()-2)assert(b[i]==(*n)[i]);
   }
   assert(!fx::stage(b,unit,p,-1)&&!fx::stage(b,unit,p,c->maximum+1));
   fx::AutoGesture gesture;
   assert(gesture.begin(b,unit,p,42)==!c->shared);
   auto increment=fx::stage(b,unit,p,1);assert(increment);
   assert(gesture.changed(b,*increment)==!c->shared);
   auto second=fx::stage(*increment,unit,p,2);assert(second);
   assert(gesture.changed(*increment,*second)==!c->shared);
   auto result=gesture.finish(*second);
   assert(bool(result)==!c->shared);if(result)assert(*result==42);
   assert(!gesture.finish(*second));
   b[offset-1]=1;pf::checksum(b);
   assert(!fx::value(b,unit,p)&&!fx::stage(b,unit,p,0));
  }
 }
 assert(original==18&&shared==188);
 auto b=voice;b[34]=1;for(int i=42;i<66;++i)b[i]=0;pf::checksum(b);
 fx::AutoGesture g;
 assert(g.begin(b,0,5,9));assert(!g.finish(b)); // no change
 assert(g.begin(b,0,5,9));auto wrong=fx::stage(b,0,6,1);assert(wrong&&!g.changed(b,*wrong)&&!g.finish(*wrong));
 assert(g.begin(b,0,5,9));auto ok=fx::stage(b,0,5,1);assert(ok&&g.changed(b,*ok));g.cancel();assert(!g.finish(*ok));
 assert(g.begin(b,0,5,9));assert(g.changed(b,*ok));assert(!g.finish(b));
 assert(!fx::candidate(1,0)&&!fx::candidate(38,0)&&!fx::candidate(38,3));
 DeferredBrowse d;using R=DeferredBrowse::Result;
 ProgramSelect perf{true,0,4,1};
 assert(!d.start({false,0,0,1},1,100)&&!d.start({true,2,0,1},1,100));
 assert(d.poll(1,100,true,true)==R::idle);
 assert(d.start(perf,1,100)&&!d.start(perf,1,101));
 assert(d.poll(1,110,true,false)==R::waiting);
 assert(d.poll(1,130,true,true)==R::waiting);
 assert(d.poll(1,200,true,false)==R::waiting);
 assert(d.poll(1,210,true,true)==R::waiting);
 assert(d.poll(1,359,true,true)==R::waiting);
 assert(d.poll(1,360,true,true)==R::ready);
 auto t=d.take();assert(t&&t->slot==4&&!d.take());
 assert(d.start(perf,1,400)&&d.poll(2,401,true,true)==R::cancelled&&!d.take());
 assert(d.start(perf,1,500)&&d.poll(1,510,false,true)==R::cancelled);
 assert(d.start(perf,1,600)&&d.poll(1,2600,true,true)==R::cancelled);
 // Filtered patch navigation, no wrap, skip unsupported drum slots.
 std::vector<size_t> rows;
 for(size_t i=0;i<std::size(patches::factory);++i)if(!patches::factory[i].performance)rows.push_back(i);
 assert(rows.size()==256);
 assert(patches::adjacentBrowserRow(rows,-1,1,false)==0);
 assert(patches::adjacentBrowserRow(rows,62,1,false)==64);
 assert(patches::adjacentBrowserRow(rows,64,-1,false)==62);
 assert(!patches::adjacentBrowserRow(rows,0,-1,false));
 assert(!patches::adjacentBrowserRow(rows,254,1,false));
 assert(patches::adjacentBrowserRow(rows,-1,-1,false)==254);
 const std::vector<size_t> drums{rows[63],rows[127]};
 assert(!patches::adjacentBrowserRow(drums,-1,1,false));
 const std::vector<size_t> songs{0,3,6};assert(patches::adjacentBrowserRow(songs,1,1,true)==2);
 assert(!patches::adjacentBrowserRow(songs,2,1,true));
 assert(!patches::adjacentBrowserRow(songs,0,0,true));
 std::cout<<"v0.91: "<<original<<" original and "<<shared<<" inferred shared FX mappings; gesture and deferred browse guards passed\n";
}
