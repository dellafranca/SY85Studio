#pragma once
#include "sds.hpp"
#include <algorithm>
namespace sy85::sds {
// Offline receiver. Caller owns MIDI I/O, timeout and retry policy.
class Receiver {
 Header h_; std::vector<int16_t> pcm_; unsigned seq_=0; Bytes last_;
public:
 explicit Receiver(const Bytes& message,unsigned device,unsigned sample):h_(header(message)) {
  if(h_.device!=device||h_.sample!=sample||h_.bits!=16||!h_.length) throw std::invalid_argument("unexpected SDS header");
  pcm_.reserve(h_.length);
 }
 bool complete() const {return pcm_.size()==h_.length;}
 const Header& metadata() const {return h_;}
 const std::vector<int16_t>& samples() const {if(!complete())throw std::logic_error("incomplete SDS");return pcm_;}
 // Returns ACK for valid packet or exact retransmission. Invalid packets throw without changing state.
 Bytes accept(const Bytes& message) {
  if(!last_.empty()&&message==last_)return ack((seq_+127)%128);
  if(complete())throw std::logic_error("SDS already complete");
  auto payload=packet(message,h_.device,seq_);
  auto count=std::min<size_t>(40,h_.length-pcm_.size());
  std::vector<int16_t> decoded; decoded.reserve(count);
  for(size_t i=0;i<count;++i)decoded.push_back(decode16(payload[3*i],payload[3*i+1],payload[3*i+2]));
  Bytes response=ack(seq_); last_=message;
  pcm_.insert(pcm_.end(),decoded.begin(),decoded.end()); seq_=(seq_+1)%128;
  return response;
 }
private:
 Bytes ack(unsigned n) const {return {0xf0,0x7e,uint8_t(h_.device),0x7f,uint8_t(n),0xf7};}
};
}
