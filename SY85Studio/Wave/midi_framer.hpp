#pragma once
#include "sds.hpp"
namespace sy85 {
// Bounded stream parser for fragmented MIDI input. Realtime bytes may interleave.
class MidiFramer {
 sds::Bytes pending_; size_t limit_;
public:
 explicit MidiFramer(size_t limit=65536):limit_(limit){if(limit<2)throw std::invalid_argument("frame limit");}
 void reset(){pending_.clear();}
 template<class Emit> void feed(const uint8_t* data,size_t size,Emit emit){
  for(size_t i=0;i<size;++i){auto b=data[i];
   if(b>=0xf8)continue;
   if(b==0xf0){pending_.assign(1,b);continue;}
   if(pending_.empty())continue;
   if(b==0xf7){if(pending_.size()<limit_){pending_.push_back(b);auto frame=std::move(pending_);pending_.clear();emit(frame);}else reset();continue;}
   if(b>=0x80||pending_.size()>=limit_-1){reset();continue;}
   pending_.push_back(b);
  }
 }
};
}
