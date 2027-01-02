#include "Multi.h"
#include "SongCatalog.h"
#include "BridgeState.h"
#include "BridgeSafety.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
using namespace sy85;
using namespace sy85::multi;
static Bytes fixture(int song=0){
 // Synthetic, manual-derived data. Not a hardware dump.
 Bytes b(wireSize,0);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(wireSize-8)/128;b[5]=(wireSize-8)%128;
 std::string id="LM  0065MU";std::copy(id.begin(),id.end(),b.begin()+6);b[31]=song;b.back()=0xf7;
 std::string name="TestSong";std::copy(name.begin(),name.end(),b.begin()+nameOffset);
 for(int p=0;p<16;++p){put(b,p,0,0x10|(p%2));put(b,p,1,0xc0|p);put(b,p,2,100);put(b,p,3,64);put(b,p,4,64);put(b,p,5,32);put(b,p,6,15);put(b,p,7,30);}multi::checksum(b);return b;
}
int main(int argc,char** argv){
 // Synthetic SS envelopes only: neither the payload offset nor active mode is hardware-proven.
 for(int song=0;song<songs;++song){
  Bytes ss(50,0);ss[0]=0xf0;ss[1]=0x43;ss[3]=0x7a;ss[5]=42;
  std::string id="LM  0065SS";std::copy(id.begin(),id.end(),ss.begin()+6);
  ss[37]=uint8_t(song);ss.back()=0xf7;checksum(ss);
  assert(songsetup::valid(ss)&&songsetup::candidate(ss)==song&&!allowedBridgeTx(ss));
  auto bad=ss;bad[37]=10;checksum(bad);assert(songsetup::valid(bad)&&!songsetup::candidate(bad));
  bad=ss;bad[6]^=1;assert(!songsetup::valid(bad));
  bad=ss;bad[37]^=1;assert(!songsetup::candidate(bad));
  bad=ss;bad[2]=1;assert(!songsetup::valid(bad)&&songsetup::valid(bad,1));
  bad=ss;bad[31]=1;checksum(bad);assert(!songsetup::valid(bad));
  assert(!songsetup::valid(std::span<const uint8_t>(ss).first(39)));
 }
 auto local=fixture(1), modified=change(local,0,Field::volume,45);
 assert(browseMayReplace({}, {},false,false));
 assert(browseMayReplace(local,local,false,false));
 assert(!browseMayReplace(modified,local,false,true));
 assert(!browseMayReplace(local,{},false,true));
 assert(!browseMayReplace(modified,local,true,false));
 assert(browseMayReplace(modified,local,true,true));
 for(auto intent:{ReadIntent::receive,ReadIntent::apply,ReadIntent::verify}){
  assert(readIntentAuthority(intent,true,1,1,true,true));
  assert(!readIntentAuthority(intent,false,1,1,true,true));
 }
 assert(readIntentAuthority(ReadIntent::browse,false,1,1,true,true));
 assert(!readIntentAuthority(ReadIntent::browse,true,1,1,true,true));
 assert(!readIntentAuthority(ReadIntent::browse,false,1,2,true,true));
 assert(!readIntentAuthority(ReadIntent::browse,false,1,1,false,true));
 assert(!readIntentAuthority(ReadIntent::browse,false,1,1,true,false));
 // Catalog scanning never arms or changes the live mixer.
 SongCatalog directory;directory.begin(100);
 assert(directory.next(100)==0&&!directory.sent(1,100));
 for(int s=0;s<songs;++s){
  uint64_t t=100+300*s;assert(directory.next(t)==s&&directory.sent(s,t));
  auto source=fixture(s);source[nameOffset+7]=uint8_t('0'+s);checksum(source);
  auto bad=source;bad[100]^=1;assert(!directory.receive(bad,t+10));
  auto wrong=fixture((s+1)%songs);assert(!directory.receive(wrong,t+10));
  auto device=source;device[2]=1;assert(!directory.receive(device,t+10));
  assert(!directory.receive(source,t+3001));
  assert(directory.receive(source,t+20));assert(directory.snapshots()[s]==source);assert(directory.entries()[s]==std::string("TestSon")+char('0'+s));
  assert(!directory.receive(source,t+21));
 }
 assert(!directory.active());directory.begin(4000);assert(directory.sent(0,4000));
 assert(directory.expired(7001));assert(directory.quarantine(7001)>=7201);directory.cancel();assert(!directory.next(8000));
 auto odd=fixture(3);put(odd,0,3,0);checksum(odd);assert(!valid(odd)&&directory.capture(odd));assert(directory.entries()[3]=="TestSong");
 auto blank=fixture(4);std::fill_n(blank.begin()+nameOffset,8,32);checksum(blank);assert(directory.capture(blank)&&directory.entries()[4]&&directory.entries()[4]->empty());
 assert(directory.snapshots()[3]==odd);
 directory.clear();assert(!directory.entries()[3]&&!directory.entries()[4]&&directory.snapshots()[3].empty());
 auto b=fixture(2);assert(valid(b));assert(b[126]==0&&wire(b,15,1)==207);
 assert(matches(b,2,100,99)&&!matches(b,1,100,99)&&!matches(b,2,100,101));
 auto r=request(2);assert(r.size()==31&&r[12]=='M'&&r[13]=='U'&&r[28]==0&&r[29]==2&&allowedBridgeTx(r));assert(request(10).empty());
 r[28]=127;assert(!allowedBridgeTx(r));assert(!allowedBridgeTx(b)); // no Song bulk transmission
 auto n=change(b,15,Field::volume,127);assert(valid(n)&&wire(n,15,2)==127&&wire(n,14,2)==100);assert(change(b,16,Field::volume,127).empty());
 n=change(n,15,Field::pan,-31);assert(wire(n,15,5)==1);n=change(n,15,Field::pan,32);assert(wire(n,15,5)==65);
 n=change(n,15,Field::performance,1);assert(value(n,15,Field::performance)==1&&value(n,15,Field::enabled)==1);
 n=change(n,15,Field::enabled,0);assert(value(n,15,Field::program)==15&&wire(n,15,1)==15);
 n=change(n,15,Field::bank,0);assert(wire(n,15,0)==16);
 n=change(n,15,Field::sendSource,1);assert(wire(n,15,6)==79);
 const auto m=packet(15,1,192);assert(m==Bytes({0xf0,0x43,0x10,0x29,0,16,0,1,1,64,0xf7})&&allowedBridgeTx(m));assert(parse(m)->part==15);
 assert(!allowedBridgeTx(packet(16,2,100)));auto unsupported=m;unsupported[5]=0;assert(!allowedBridgeTx(unsupported));
 assert(!allowedBridgeTx(packet(0,8,1)));assert(!allowedBridgeTx(packet(0,3,0)));
 Live stream;assert(stream.arm(b));std::vector<Bytes> sent;
 auto send=[&](const Bytes& v){sent.push_back(v);return allowedBridgeTx(v);};
 assert(stream.flush(n,1,send)==0); // bank/program pair stays together
 assert(stream.flush(n,3,send)==3);assert(sent[0][7]==0&&sent[1][7]==1&&sent[2][7]==2);
 while(stream.flush(n,3,send)){};assert(stream.active());assert(stream.flush(n,3,send)==0);
 auto incoming=packet(15,2,89);assert(stream.receive(n,incoming,1000)&&value(n,15,Field::volume)==89);
 auto off=change(n,15,Field::volume,42);assert(!stream.receive(off,packet(15,2,92))&&!stream.active());
 auto hw=fixture(2);put(hw,15,0,0x30);put(hw,15,6,0x22);multi::checksum(hw);auto merged=mergeMixer(hw,n);
 assert(valid(merged)&&wire(merged,15,0)==0x30&&wire(merged,15,6)==0x62);
 assert(mergeMixer(fixture(1),n).empty());
 auto alt=change(n,15,Field::pan,32);assert(alt==n); // preserve dormant pan bits
 auto same=n;put(same,15,5,64);put(same,15,0,wire(n,15,0)|0x20);put(same,15,6,wire(n,15,6)^0x10);multi::checksum(same);
 assert(differences(n,same)->empty());auto changed=change(same,0,Field::volume,11);
 auto diff=differences(n,changed);assert(diff&&diff->size()==1&&diff->front().part==0&&diff->front().actual==11);
 assert(!differences(n,fixture(1)));
 auto ext=b;put(ext,0,0,0x14);multi::checksum(ext);assert(mergeMixer(b,ext).empty()&&mergeMixer(ext,b).empty());
 assert(change(ext,0,Field::bank,1).empty());assert(mergeMixer(ext,change(ext,0,Field::volume,57)).size()==wireSize);
 Live echo;assert(echo.arm(b));auto e=change(b,0,Field::volume,22);assert(!echo.settled(e));
 assert(echo.flush(e,3,send,1000)==1&&echo.settled(e));auto e2=change(e,0,Field::volume,55);
 assert(echo.flush(e2,3,send,1010)==1);assert(!echo.receive(e2,packet(0,2,22),1020)&&!echo.active()&&value(e2,0,Field::volume)==55);
 Live foreign;assert(foreign.arm(b));auto unknown=b;unknown[90]^=1;multi::checksum(unknown);
 assert(foreign.flush(unknown,3,send)==0&&!foreign.active());
 auto drums=change(b,0,Field::program,63);assert(drum(drums,0)&&change(drums,0,Field::shift,20).empty()&&change(drums,0,Field::tune,20).empty());
 auto dormant=change(change(b,0,Field::send,99),0,Field::sendSource,1);assert(change(dormant,0,Field::send,88).empty());
 auto target=mergeMixer(b,dormant);assert(value(target,0,Field::send)==value(b,0,Field::send)&&differences(target,dormant)->empty());
 Live dormantStream;assert(dormantStream.arm(b));sent.clear();assert(dormantStream.flush(dormant,3,send)==1&&sent.front()[7]==6);
 assert(dormantStream.settled(dormant));
 assert(readAuthority(true,2,2,true,true));assert(!readAuthority(false,2,2,true,true));assert(!readAuthority(true,1,2,true,true));
 assert(!readAuthority(true,2,2,false,true));assert(!readAuthority(true,2,2,true,false));
assert(merged[90]==hw[90]);
 auto corrupted=n;corrupted[137]^=1;assert(!valid(corrupted));
 auto state=encodeProjectState(true,{}, {},false,n,true);auto parsed=decodeProjectState(state);assert(parsed&&parsed->bridge&&parsed->multi==n&&parsed->multiActive&&!parsed->performanceActive);
 assert(!decodeProjectState(std::span<const uint8_t>(state).first(state.size()-1)));
 assert(encodeProjectState(true,{}, {},true,n,true).empty());
 auto empty=decodeProjectState(encodeProjectState(true,{}, {},false,{},true));assert(empty&&empty->multiActive&&empty->multi.empty());
 if(argc==2){std::ifstream input(argv[1],std::ios::binary);Bytes voice((std::istreambuf_iterator<char>(input)),{});assert(validSessionVoice(voice));auto base=encodeProjectState(true,voice,{},false,n,false);auto old=decodeProjectState(base);assert(old&&old->voice==voice&&old->multi==n&&!old->multiActive);}
 std::cout<<"Multi: synthetic wire, part boundaries, guard, coalescing, readback, state passed\n";
}
