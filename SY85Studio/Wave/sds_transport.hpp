#pragma once
#include "sds_session.hpp"
#include "midi_framer.hpp"
#include <functional>
namespace sy85 {
// Call on one serialized worker, never from an audio callback. Send must not reenter.
class SdsTransport {
 sds::Session session_; MidiFramer framer_; std::function<void(const sds::Bytes&)> send_;
 void emit(const sds::Bytes& b){if(!b.empty())send_(b);}
public:
 SdsTransport(unsigned device,unsigned sample,std::function<void(const sds::Bytes&)> send,unsigned timeout=2000,unsigned retries=2):session_(device,sample,timeout,retries),framer_(127),send_(std::move(send)){if(!send_)throw std::invalid_argument("missing transport");}
 void start(uint64_t now){emit(session_.start(now));}
 void input(const uint8_t* p,size_t n,uint64_t now){framer_.feed(p,n,[&](const auto& b){emit(session_.receive(b,now));});}
 void tick(uint64_t now){emit(session_.tick(now));}
 void cancel(){emit(session_.cancel());framer_.reset();}
 auto state() const{return session_.state();}
 const auto& result() const{return session_.result();}
};
}
