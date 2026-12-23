#include "midi_framer.hpp"
#include <cassert>
using namespace sy85;
int main(){MidiFramer f(8);std::vector<sds::Bytes> out;auto feed=[&](sds::Bytes b){f.feed(b.data(),b.size(),[&](auto x){out.push_back(x);});};
feed({0x90,60,100,240,126});feed({248,2,3,1,1,247,240,1,247});assert(out.size()==2);assert(out[0]==sds::request(2,129));
feed({240,1,0x90,247});assert(out.size()==2);feed({240,1,240,2,247});assert(out.back()==sds::Bytes({240,2,247}));
feed({240,1,2,3,4,5,6,7,247});assert(out.size()==3);feed({240,1});f.reset();feed({247});assert(out.size()==3);feed({240,1,2,3,4,5,6,247});assert(out.size()==4);}
