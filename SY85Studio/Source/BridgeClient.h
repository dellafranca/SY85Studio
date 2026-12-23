#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "BridgeSafety.h"
#include "ProgramSelect.h"
#include "PreviewCommand.h"
#include "KeyMonitorPacket.h"
#include <atomic>
#include <cstring>
#include <functional>
#include <deque>
namespace sy85 {
// Worker owns socket and named mutex on one thread for the entire connection.
// No direct MIDI device access or network operations occur on the audio thread.
class BridgeClient final : private juce::Thread {
public:
 enum class Status {off,waiting,connected,busy,unavailable};
 using Tick = std::function<void(juce::DatagramSocket*,bool,bool)>;
private:
 inline static std::atomic<bool> owns{false};
 std::atomic<bool> wanted{false}, listening{false}, transactionListening{false};
 std::atomic<unsigned> generation{0};
 std::atomic<Status> status{Status::off};
 juce::CriticalSection queueLock;
 std::deque<std::vector<uint8_t>> tx;
 std::deque<juce::MidiMessage> rx;
 KeyMonitorSnapshot controllerKeys;std::array<bool,128> controllerPulses{};uint64_t controllerStamp=0;uint32_t controllerSourceEvent=0,controllerEvent=0;
 Tick tick;
 static uint64_t now(){return uint64_t(juce::Time::getMillisecondCounterHiRes());}
 void clearQueues(){juce::ScopedLock g(queueLock);tx.clear();rx.clear();controllerKeys={};controllerPulses={};controllerStamp=0;controllerSourceEvent=0;}
 void run() override {
  std::unique_ptr<juce::DatagramSocket> socket;
  std::unique_ptr<juce::InterProcessLock> lease;
  unsigned seenGeneration=0;
  uint64_t lastHello=0,ping=0,lastTick=0;
  bool previous=false;
  auto close=[&]{
   status.store(Status::off);socket.reset();
   if(lease){lease->exit();lease.reset();owns.store(false);}
   lastHello=ping=0;clearQueues();
  };
  while(!threadShouldExit()){
   const auto gen=generation.load();
   if(gen!=seenGeneration){
    close();seenGeneration=gen;
    if(wanted.load()){
     if(owns.exchange(true))status.store(Status::busy);
     else {
      auto candidate=std::make_unique<juce::InterProcessLock>("SY85Studio-BridgeClient-45886");
      if(!candidate->enter(0)){owns.store(false);status.store(Status::busy);}
      else {
       lease=std::move(candidate);socket=std::make_unique<juce::DatagramSocket>();
       if(!socket->bindToPort(45886,"127.0.0.1")){close();status.store(Status::unavailable);}
       else status.store(Status::waiting);
      }
     }
    }
   }
   bool connected=false;
   if(socket&&wanted.load()){
    auto t=now();
    if(!ping||t-ping>=100){socket->write("127.0.0.1",45885,"SY85?",5);ping=t;}
    for(int i=0;i<64&&socket->waitUntilReady(true,0)>0;++i){
     uint8_t buf[4097];juce::String sender;int port=0;
     int n=socket->read(buf,sizeof(buf),false,sender,port);
     if(n<=0)break;if(sender!="127.0.0.1"||port!=45885)continue;
     if(n==5&&std::memcmp(buf,"SY85!",5)==0){lastHello=now();continue;}
     if(lastHello&&now()-lastHello<1500&&isListening()){
      if(auto keys=parseKeyMonitorPacket({buf,size_t(n)})){
       juce::ScopedLock g(queueLock);const auto t=now();
       if(keyMonitorFresh(controllerStamp,t)&&keys->event!=controllerSourceEvent&&(keys->event&128u))
        controllerEvent=((controllerEvent+256u)&0xffffff00u)|(keys->event&255u);
       controllerSourceEvent=keys->event;
       for(size_t k=0;k<128;++k)controllerPulses[k]=controllerPulses[k]||keys->keys[k];
       controllerKeys=*keys;controllerStamp=t;
      }else if(monitorFrame({buf,size_t(n)})){
       juce::ScopedLock g(queueLock);if(rx.size()<256)rx.emplace_back(buf,n);
      }
     }
    }
    connected=lastHello&&now()-lastHello<1500;
    status.store(connected?Status::connected:Status::waiting);
    if(!connected)clearQueues();
    else {
     // Explicit UI commands are queued in order. Drop on disconnect; never retry old edits.
     juce::ScopedLock g(queueLock);
     for(int i=0;i<8&&!tx.empty()&&wanted.load()&&generation.load()==gen;++i){
      const auto& m=tx.front();
      if(socket->write("127.0.0.1",45885,m.data(),int(m.size()))!=int(m.size())){
       tx.clear();rx.clear();connected=false;lastHello=0;status.store(Status::waiting);break;
      }
      tx.pop_front();
     }
    }
   }
   if(tick&&(!lastTick||now()-lastTick>=25||(previous&&!connected))){lastTick=now();tick(socket.get(),connected,previous&&!connected);}
   previous=connected;wait(25);
  }
  close();
 }
public:
 explicit BridgeClient(Tick fn):Thread("SY85 bridge / automation"),tick(std::move(fn)){}
 ~BridgeClient() override{stopThread(-1);}
 void start(){startThread();}
 void shutdown(){stopThread(-1);}
 void configure(bool enabled){wanted=enabled;status=enabled?Status::waiting:Status::off;++generation;notify();}
 bool requested()const{return wanted.load();}
 bool isListening()const{return listening.load()||transactionListening.load();}
 bool isUiListening()const{return listening.load();}
 void setTransactionListening(bool b){transactionListening=b;if(!isListening()){juce::ScopedLock g(queueLock);rx.clear();}}
 Status getStatus()const{return status.load();}
 bool ready()const{return wanted.load()&&getStatus()==Status::connected;}
 void setListening(bool b){listening=b;if(!isListening()){juce::ScopedLock g(queueLock);rx.clear();}}
 KeyMonitorSnapshot controllerSnapshot(){
  juce::ScopedLock g(queueLock);
  KeyMonitorSnapshot result;
  if(ready()&&keyMonitorFresh(controllerStamp,now())){
   result=controllerKeys;for(size_t k=0;k<128;++k)result.keys[k]=result.keys[k]||controllerPulses[k];
  }
  controllerPulses={};result.event=controllerEvent;return result;
 }
 bool hasPendingUiCommands(){juce::ScopedLock g(queueLock);return !tx.empty();}
 void discardReceived(){juce::ScopedLock g(queueLock);rx.clear();}
 void discardCommands(){juce::ScopedLock g(queueLock);tx.clear();}
 void clearCommands(){clearQueues();}
 void flushUiCommands(){
  for(int j=0;j<20;++j){{juce::ScopedLock g(queueLock);if(tx.empty())return;}juce::Thread::sleep(5);}
 }
 bool send(const juce::MidiMessage& m){
  if(!ready()||!allowedBridgeTx({m.getRawData(),size_t(m.getRawDataSize())}))return false;
  return enqueue(std::vector<uint8_t>(m.getRawData(),m.getRawData()+m.getRawDataSize()));
 }
 bool preview(PreviewNote note){auto packet=previewPacket(note);return !packet.empty()&&enqueue(std::move(packet));}
 bool selectProgram(ProgramSelect selection){auto packet=programPacket(selection);return !packet.empty()&&enqueue(std::move(packet));}
private:
 bool enqueue(std::vector<uint8_t> packet){juce::ScopedLock g(queueLock);if(tx.size()>=64||!ready())return false;tx.push_back(std::move(packet));notify();return true;}
public:
 void drain(juce::Array<juce::MidiMessage>& dest){
  juce::ScopedLock g(queueLock);while(!rx.empty()){dest.add(rx.front());rx.pop_front();}
 }
};
}
