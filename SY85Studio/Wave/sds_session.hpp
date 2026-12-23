#pragma once
#include "sds_receive.hpp"
#include <optional>
namespace sy85::sds {
// Single-threaded, transport-independent receive session. Times are monotonic ms.
class Session {
public:
 enum class State { idle, header, data, complete, failed };
private:
 State state_=State::idle; unsigned device_,sample_,timeout_,limit_,retries_=0,seq_=0;
 uint64_t last_=0; std::optional<Receiver> receiver_; Bytes header_,lastPacket_;
 Bytes control(unsigned cmd,unsigned seq) const {return {240,126,uint8_t(device_),uint8_t(cmd),uint8_t(seq),247};}
public:
 Session(unsigned device,unsigned sample,unsigned timeout=2000,unsigned retries=2):device_(device),sample_(sample),timeout_(timeout),limit_(retries){if(device>=127||!timeout)throw std::invalid_argument("session configuration");request(device,sample);}
 State state() const{return state_;}
 Bytes start(uint64_t now){if(state_!=State::idle)throw std::logic_error("session already started");last_=now;state_=State::header;return request(device_,sample_);}
 Bytes cancel(){if(state_!=State::header&&state_!=State::data)return {};state_=State::failed;return control(0x7d,seq_);}
 Bytes tick(uint64_t now){if((state_!=State::header&&state_!=State::data)||now<last_||now-last_<timeout_)return {};last_=now;if(retries_++>=limit_)return cancel();return state_==State::header?request(device_,sample_):control(0x7e,seq_);}
 Bytes receive(const Bytes& b,uint64_t now){
  if(b.size()<5||b[0]!=240||b[1]!=126||b[2]!=device_||b.back()!=247)return {};
  if(state_==State::complete){if(b==lastPacket_)return control(0x7f,(seq_+127)%128);return {};}
  if(state_!=State::header&&state_!=State::data)return {};
  if(b[3]==0x7d&&b.size()==6){state_=State::failed;return {};}
  if(state_==State::header&&b[3]==1){try{receiver_.emplace(b,device_,sample_);}catch(const std::invalid_argument&){return {};}header_=b;state_=State::data;last_=now;retries_=0;return control(0x7f,0);}
  if(state_!=State::data)return {};
  if(b==header_&&lastPacket_.empty())return control(0x7f,0);
  if(b[3]!=2)return {};
  if(b==lastPacket_)return control(0x7f,(seq_+127)%128);
  Bytes ack;try{ack=receiver_->accept(b);}catch(const std::invalid_argument&){if(retries_++>=limit_)return cancel();last_=now;return control(0x7e,seq_);}
  lastPacket_=b;seq_=(seq_+1)%128;last_=now;retries_=0;if(receiver_->complete())state_=State::complete;return ack;
 }
 const Receiver& result() const {if(state_!=State::complete)throw std::logic_error("session incomplete");return *receiver_;}
};
}
