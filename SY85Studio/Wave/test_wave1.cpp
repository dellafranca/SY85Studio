#include "wave1.hpp"
#include <cassert>
#include <algorithm>
int main(){std::vector<uint8_t> b(1031); std::string_view s="SY80 WAVE1"; std::copy(s.begin(),s.end(),b.begin()); b[18]=60;b[33]=2;b[1024]=128;b[1026]=127;b[1027]=255;b[1028]=255;b[1029]=255;b[1030]=42;auto w=sy85::readCandidate(b);assert(w.rootCandidate==60);assert((w.pcm==std::vector<int16_t>{-32768,32767,-1}));assert(w.original==b); b[33]=3;try{sy85::readCandidate(b);return 1;}catch(const std::runtime_error&){} b[0]=0;try{sy85::readCandidate(b);return 2;}catch(const std::runtime_error&){} }
