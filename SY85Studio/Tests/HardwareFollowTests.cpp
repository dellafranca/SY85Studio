#include "HardwareFollow.h"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace sy85;
int main(){
 HardwareFollow follow;
 auto feed=[&](std::initializer_list<uint8_t> bytes,uint64_t now=100,uint8_t ch=1){return follow.input({bytes.begin(),bytes.size()},ch,now);};
 auto program=[&](ProgramSelect p,uint64_t t){std::optional<HardwareSelection> event;for(auto& m:programMessages(p))event=follow.input(m,p.channel,t++);return event;};
 auto a=program({false,0,1,1},10);CHECK(a&&a->program&&!a->program->performance&&a->program->bank==0&&a->program->slot==1);
 a=program({false,2,8,1},30);CHECK(a&&a->program&&!a->program->performance&&a->program->bank==2&&a->program->slot==8);
 a=program({true,0,1,1},50);CHECK(a&&a->program&&a->program->performance&&a->program->slot==1);
 a=program({true,0,0,1},60);CHECK(a&&a->program&&a->program->performance&&a->program->slot==0);
 CHECK(!feed({0xc0,1}));
 CHECK(!feed({0xb0,0,0},100));CHECK(!feed({0xb0,32,0},1200));CHECK(!feed({0xc0,1},1201));
 CHECK(!feed({0xb0,0,0},1300));CHECK(!feed({0xb1,32,64},1301));CHECK(!feed({0xc0,1},1302));
 CHECK(!feed({0xb0,0,0},1400));CHECK(!feed({0xb0,32,1},1401));a=feed({0xc0,1},1402);CHECK(a&&!a->program);
 a=program({false,0,63,1},1500);CHECK(a&&!a->program);
 CHECK(!feed({0xb0,0,1},1600));CHECK(!feed({0xb0,32,0},1601));a=feed({0xc0,1},1602);CHECK(a&&!a->program);
 CHECK(!feed({0xb0,0,0},1700));CHECK(!feed({0xb0,32,64},1701));a=feed({0xc0,64},1702);CHECK(a&&!a->program);
 follow.expectEcho({true,0,1,1},2000);CHECK(!program({true,0,1,1},2050));CHECK(program({true,0,1,1},2060));
 follow.expectEcho({true,0,1,1},2100);a=program({true,1,8,1},2150);CHECK(a&&a->program&&a->program->bank==1);
 follow.expectEcho({true,0,1,1},2200);CHECK(program({true,0,1,1},4000));
 follow.expectEcho({true,0,1,1},4500);follow.reset();CHECK(program({true,0,1,1},4510));
 CHECK(followReadDue(1000,0,0,0)==1350);
 CHECK(followReadDue(1000,0,3000,0)==3100);
 CHECK(followReadDue(1100,3100,0,0)==3100);
 CHECK(followReadDue(3000,3100,0,0)==3350);
 CHECK(followReadDue(1000,0,0,3300)==3400);
 CHECK(!selectionByte(std::array<uint8_t,3>{0x90,60,100}));
 CHECK(!selectionByte(std::array<uint8_t,3>{0xb0,1,100}));
 std::cout<<"Captured Voice/Performance bank triples, channel guard, unsupported slots, echo suppression and readback quarantine verified\n";
}
