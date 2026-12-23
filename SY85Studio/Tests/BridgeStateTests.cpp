#include "BridgeState.h"
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed: " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 CHECK(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
 CHECK(validSessionVoice(b));
 auto old=decodeProjectState(b);CHECK(old&&!old->bridge&&old->voice==b);CHECK(encodeProjectState(false,b)==b);
 auto saved=encodeProjectState(true,b);CHECK(saved.size()==247);
 auto recalled=decodeProjectState(saved);CHECK(recalled&&recalled->bridge&&recalled->voice==b);
 auto empty=decodeProjectState({});CHECK(empty&&!empty->bridge&&empty->voice.empty());
 auto noVoice=decodeProjectState(encodeProjectState(true,{}));CHECK(noVoice&&noVoice->bridge&&noVoice->voice.empty());
 saved.back()^=1;CHECK(!decodeProjectState(saved));saved=encodeProjectState(true,b);saved[6]=2;CHECK(!decodeProjectState(saved));
 saved=encodeProjectState(true,b);saved.pop_back();CHECK(!decodeProjectState(saved));
 auto invalid=b;invalid[100]^=1;
 for(bool bridge:{false,true})for(bool active:{false,true})CHECK(encodeProjectState(bridge,invalid,{},active).empty());
 for(bool bridge:{false,true})for(bool active:{false,true}){auto state=decodeProjectState(encodeProjectState(bridge,b,{},active));CHECK(state&&state->bridge==bridge&&state->performanceActive==active&&state->voice==b);}
 CHECK(!decodeProjectState(std::vector<uint8_t>(maxProjectState+1,0)));
 CHECK(encodeProjectState(false,b,std::vector<uint8_t>(pf::maxRawSize+1,0)).empty());
 return 0;
}
