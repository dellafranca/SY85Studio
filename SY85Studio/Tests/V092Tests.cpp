#include "EditHistory.h"
#include "SongCatalog.h"
#include "EffectsWire.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
using namespace sy85::multi;
static Bytes fixture(int song){
 Bytes b(wireSize,0);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(wireSize-8)/128;b[5]=(wireSize-8)%128;
 std::string id="LM  0065MU";std::copy(id.begin(),id.end(),b.begin()+6);b[31]=song;b.back()=0xf7;
 std::string name="TestSong";std::copy(name.begin(),name.end(),b.begin()+nameOffset);
 for(int p=0;p<parts;++p){put(b,p,0,16);put(b,p,1,192|p);put(b,p,2,100);put(b,p,3,64);put(b,p,4,64);put(b,p,5,32);put(b,p,6,15);put(b,p,7,30);}
 checksum(b);assert(valid(b));return b;
}
int main(int argc,char** argv){
 EditHistory h; Bytes a{1},b{2},c{3},d{4},current=a;
 bool safe=false;
 auto apply=[&](const Bytes& expected,const Bytes& target,bool live){assert(current==expected);current=target;safe=live;return true;};
 h.begin();assert(h.record(a,b,1,true));assert(h.record(b,c,1,true));current=c;
 assert(!h.can(current,1,false));h.end();
 assert(!h.can(current,2,false)&&!h.can(b,1,false));
 assert(!h.step(current,1,false,[](auto&,auto&,bool){return false;}));
 assert(h.step(current,1,false,apply)&&current==a&&safe);
 assert(h.step(current,1,true,apply)&&current==c&&safe);
 assert(h.step(current,1,false,apply));assert(h.record(a,d,1,false));current=d;
 assert(!h.can(current,1,true)&&h.step(current,1,false,apply)&&!safe&&current==a);
 h.clear();h.begin();h.record(a,b,1,true);h.record(b,a,1,true);h.end();assert(!h.can(a,1,false));
 h.record(a,b,1,true);h.record(c,d,1,true);assert(h.can(d,1,false));current=d;assert(h.step(current,1,false,apply)&&current==c&&!h.can(current,1,false));
 h.clear();current={0};for(int i=1;i<=70;++i){Bytes next{uint8_t(i)};assert(h.record(current,next,1,true));current=next;}
 int n=0;while(h.step(current,1,false,apply))++n;assert(n==64&&current==Bytes{6});
 h.clear();h.record(a,b,1,true);current=b;
 assert(h.step(current,1,false,[&](auto&,auto&,bool){h.clear();current=a;return true;}));assert(!h.can(a,1,true));
 SongCatalog cat;auto first=fixture(0),third=fixture(2);assert(cat.capture(first)&&cat.capture(third));
 cat.begin(100,true);assert(cat.next(100)==1);assert(cat.sent(1,100));assert(!cat.receive(fixture(4),120));assert(cat.receive(fixture(1),120));
 assert(!cat.next(319)&&cat.next(320)==3);uint64_t t=320;
 for(int i=3;i<songs;++i){assert(cat.next(t)==i&&cat.sent(i,t));assert(cat.receive(fixture(i),t+1));t+=201;}
 assert(cat.complete()&&!cat.active());cat.begin(t,true);assert(!cat.active()&&cat.complete());cat.begin(t);assert(cat.next(t)==0&&!cat.complete());
 assert(cat.sent(0,t)&&cat.receive(first,t+1));cat.cancel();assert(cat.entries()[0]&&!cat.entries()[1]);
 auto left=change(first,0,Field::pan,-31),right=change(first,0,Field::pan,31);
 auto report=panReport(left,right);assert(report.find("L31 -> R31 | raw 01 -> 3F")!=std::string::npos);
 assert(report.find("Mixer field differences: 1")!=std::string::npos);
 auto inherited=change(right,0,Field::pan,32);report=panReport(inherited,inherited);assert(report.find("VCE -> VCE | raw 7F -> 7F")!=std::string::npos);
 assert(panReport(first,third).empty()&&panReport(first,{}).empty());
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);Bytes voice((std::istreambuf_iterator<char>(f)),{});assert(fx::valid(voice));
 voice[34]=2;for(int i=42;i<66;++i)voice[i]=0;pf::checksum(voice);
 for(int p:{2,5,7}){auto candidate=fx::candidate(2,p);assert(candidate&&!candidate->shared);auto staged=fx::stage(voice,0,p,1);assert(staged&&fx::candidateEdit(voice,*staged,true));}
 auto shared=fx::stage(voice,0,1,1);assert(shared&&fx::candidateEdit(voice,*shared)&&!fx::candidateEdit(voice,*shared,true));
 std::cout<<"v0.92: bounded grouped history, stale snapshots and branching, missing-only Song reads, pan diagnostics, promoted FX guards passed\n";
}
