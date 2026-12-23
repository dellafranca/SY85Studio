#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/BridgeSafety.h"
#include "../Source/ProgramSelect.h"
#include "../Source/PreviewCommand.h"
#include "../Source/HostKeyMonitor.h"
#include "../Source/KeyMonitorPacket.h"
#include "../Source/BridgeLocation.h"
#include "../Source/BridgeLifetime.h"
#include <cstring>
#include <vector>
#include "../Source/PortSelection.h"

// This application alone opens the hardware ports; never call it from the VST process.
class BridgePanel final : public juce::Component, private juce::MidiInputCallback, private juce::Timer {
 juce::ComboBox inputs,outputs,controller;
 juce::Label inLabel,outLabel,controllerLabel,status,controllerStatus;
 juce::TextButton connect{"Connect"}, disconnect{"Disconnect"}, refresh{"Refresh"}, hide{"Hide"};
 juce::Array<juce::MidiDeviceInfo> inDevices,outDevices;
 juce::CriticalSection lock;
 juce::Array<juce::MidiMessage> pending;
 // Do not open a second physical MIDI port: Live owns the A61.
 std::unique_ptr<juce::DatagramSocket> hostKeys;
 uint64_t lastKeys=0;
 bool hostKeysSeen=false,manualDisconnected=false;
 std::unique_ptr<juce::MidiInput> input;
 std::unique_ptr<juce::MidiOutput> output;
 std::unique_ptr<juce::DatagramSocket> socket;
 uint64_t lastHello=0,openedAt=0;
 bool ready=false;
 sy85::TimedPreview audition;
 void emitPreview(sy85::PreviewNote n,bool on){
  if(output)output->sendMessageNow(on?juce::MidiMessage::noteOn(n.channel,n.key,juce::uint8(n.velocity)):juce::MidiMessage::noteOff(n.channel,n.key));
 }
 void setStatus(const juce::String& s){status.setText(s,juce::dontSendNotification);}
 static uint64_t now(){return uint64_t(juce::Time::getMillisecondCounterHiRes());}
 juce::File config() const{return sy85::bridgeDirectory().getChildFile("bridge-ports.txt");}
 juce::File controllerConfig()const{return sy85::bridgeDirectory().getChildFile("bridge-controller.txt");}
 void stop(){
  stopTimer();audition.stop([this](auto n,bool on){emitPreview(n,on);});ready=false;lastHello=openedAt=0;socket.reset();
  hostKeys.reset();lastKeys=0;hostKeysSeen=false;
  if(input)input->stop();input.reset();output.reset();
  {juce::ScopedLock guard(lock);pending.clear();}
  inputs.setEnabled(true);outputs.setEnabled(true);controller.setEnabled(true);refresh.setEnabled(true);connect.setEnabled(true);disconnect.setEnabled(false);
 }
 void scan(){
  stop(); inputs.clear(juce::dontSendNotification);outputs.clear(juce::dontSendNotification);controller.clear(juce::dontSendNotification);
  controller.addItem("Off (default)",1);controller.addItem("Ableton MIDI monitor (UDP)",2);controller.setSelectedId(1,juce::dontSendNotification);
  inDevices=juce::MidiInput::getAvailableDevices();outDevices=juce::MidiOutput::getAvailableDevices();
  for(int i=0;i<inDevices.size();++i)inputs.addItem(inDevices[i].name,i+1);
  for(int i=0;i<outDevices.size();++i)outputs.addItem(outDevices[i].name,i+1);
  setStatus("Select your SY85 MIDI input and output.");
  controllerStatus.setText("Optional host monitor: no additional MIDI port.",juce::dontSendNotification);
 }
 bool selectSaved(){
  auto lines=juce::StringArray::fromLines(config().loadFileAsString());
  inputs.setSelectedId(0,juce::dontSendNotification);outputs.setSelectedId(0,juce::dontSendNotification);
  if(lines.size()<4)return false;
  auto select=[](juce::ComboBox& box,const juce::Array<juce::MidiDeviceInfo>& devices,const juce::String& id,const juce::String& name){
   std::vector<sy85::PortIdentity> ports;
   for(const auto& d:devices)ports.push_back({d.identifier.toStdString(),d.name.toStdString()});
   auto found=sy85::savedPort(ports,{id.toStdString(),name.toStdString()});
   if(found)box.setSelectedId(int(*found)+1,juce::dontSendNotification);
   return found.has_value();
  };
  bool in=select(inputs,inDevices,lines[0],lines[2]);
  bool out=select(outputs,outDevices,lines[1],lines[3]);
  // Old 0.88 controller-port selections are deliberately ignored.
  if(controllerConfig().loadFileAsString().trim()=="host-udp")
   controller.setSelectedId(2,juce::dontSendNotification);
  return in&&out;
 }
 void suggestUMC(juce::ComboBox& box,const juce::Array<juce::MidiDeviceInfo>& devices){
  if(box.getSelectedId()>0)return;
  int found=0;for(int i=0;i<devices.size();++i)if(devices[i].name.containsIgnoreCase("UMC404HD")){if(found)return;found=i+1;}
  if(found)box.setSelectedId(found,juce::dontSendNotification);
 }
 bool open(){
  stop();int i=inputs.getSelectedId()-1,o=outputs.getSelectedId()-1;
  if(i<0||i>=inDevices.size()||o<0||o>=outDevices.size()){setStatus("Choose both ports first.");return false;}
  try {
   socket=std::make_unique<juce::DatagramSocket>();
   if(!socket->bindToPort(45885,"127.0.0.1"))throw std::runtime_error("Bridge port busy. Stop the Python bridge or other helper.");
   input=juce::MidiInput::openDevice(inDevices[i].identifier,this);
   if(!input)throw std::runtime_error("Cannot open MIDI input. Check the driver and device.");
   output=juce::MidiOutput::openDevice(outDevices[o].identifier);
   if(!output)throw std::runtime_error("Cannot open MIDI output. Check the driver and device.");
   input->start();
   if(controller.getSelectedId()==2){
    controllerConfig().replaceWithText("host-udp\n");
    try {
     auto tap=std::make_unique<juce::DatagramSocket>();
     if(tap->bindToPort(sy85::hostKeyPort,"127.0.0.1"))hostKeys=std::move(tap);
    }catch(...){hostKeys.reset();}
    controllerStatus.setText(hostKeys?"Waiting for Ableton MIDI monitor":"Host monitor unavailable; SY85 connection unchanged.",juce::dontSendNotification);
   }else{
    controllerConfig().replaceWithText("off\n");
    controllerStatus.setText("Controller key monitor off.",juce::dontSendNotification);
   }

   if(!config().replaceWithText(inDevices[i].identifier+"\n"+outDevices[o].identifier+"\n"+inDevices[i].name+"\n"+outDevices[o].name+"\n"))
     setStatus("Connected; unable to save MIDI selection.");
   else setStatus("MIDI ports open - waiting for editor.");
   inputs.setEnabled(false);outputs.setEnabled(false);controller.setEnabled(false);refresh.setEnabled(false);connect.setEnabled(false);disconnect.setEnabled(true);
   openedAt=now();startTimerHz(100);return true;
  }catch(const std::exception& e){stop();setStatus(e.what());}
  catch(...){stop();setStatus("MIDI connection failed.");}
  return false;
 }
 void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& m) override {
  if(!sy85::monitorFrame({m.getRawData(),size_t(m.getRawDataSize())}))return;
  juce::ScopedLock guard(lock);if(pending.size()<256)pending.add(m);
 }
 void timerCallback() override {
  if(!socket||!output)return;
  try {
   for(int j=0;j<64 && socket->waitUntilReady(true,0)>0;++j){
    uint8_t b[4097];juce::String sender;int port=0;int n=socket->read(b,sizeof(b),false,sender,port);
    if(n<=0)break;if(sender!="127.0.0.1"||port!=45886)continue;
    if(n==5 && std::memcmp(b,"SY85?",5)==0){
     lastHello=now();socket->write("127.0.0.1",45886,"SY85!",5);continue;
    }
    if(lastHello && now()-lastHello<2000){
     if(auto selection=sy85::parseProgramPacket({b,size_t(n)})){
      for(auto& m:sy85::programMessages(*selection))output->sendMessageNow(juce::MidiMessage(m.data(),int(m.size())));
     }else if(auto note=sy85::parsePreviewPacket({b,size_t(n)})){
      audition.start(*note,now(),[this](auto n,bool on){emitPreview(n,on);});
     }else if(sy85::allowedBridgeTx({b,size_t(n)}))output->sendMessageNow(juce::MidiMessage(b,n));
     else setStatus("Rejected unsupported command.");
    }else setStatus("Rejected out-of-session command.");
   }
   audition.tick(now(),[this](auto n,bool on){emitPreview(n,on);});
   bool active=lastHello&&now()-lastHello<2000;
   if(active!=ready){
    ready=active;setStatus(ready?"Editor connected - SysEx, patch selection and preview.":"MIDI ports open - waiting for editor.");
    if(!active){lastKeys=0;hostKeysSeen=false;}
   }
   // Only retire a hidden connected helper after the editor heartbeat stops.
   // A visible setup window or manual Disconnect remains under user control.
   if(!active&&!isShowing()&&sy85::bridgeIdleExpired(openedAt,lastHello,now())){
    stop();
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
    return;
   }
   // The optional socket is independent from hardware MIDI. Malformed or
   // unavailable monitor data cannot enter the MIDI transmit path.
   if(hostKeys){
    try {
     for(int j=0;j<32&&hostKeys->waitUntilReady(true,0)>0;++j){
      uint8_t b[256];juce::String sender;int port=0;
      int n=hostKeys->read(b,sizeof(b),false,sender,port);
      if(n<=0)break;if(sender!="127.0.0.1"||!active)continue;
      if(auto keys=sy85::parseHostKeys({b,size_t(n)})){
       lastKeys=now();auto wire=sy85::keyMonitorPacket(*keys);
       socket->write("127.0.0.1",45886,wire.data(),int(wire.size()));
      }
     }
     const bool seen=active&&sy85::keyMonitorFresh(lastKeys,now());
     if(seen!=hostKeysSeen){hostKeysSeen=seen;controllerStatus.setText(seen?"Ableton key monitor active (display only)":"Waiting for Ableton MIDI monitor",juce::dontSendNotification);}
    }catch(...){hostKeys.reset();controllerStatus.setText("Host monitor unavailable; SY85 connection unchanged.",juce::dontSendNotification);}
   }
   juce::Array<juce::MidiMessage> batch;{juce::ScopedLock guard(lock);batch.swapWith(pending);}
   if(active)for(const auto& m:batch)socket->write("127.0.0.1",45886,m.getRawData(),m.getRawDataSize());
  }catch(...){stop();setStatus("MIDI/bridge I/O failed - reconnect manually.");}
 }
public:
 BridgePanel(){
  for(auto* c:std::initializer_list<juce::Component*>{&inputs,&outputs,&controller,&inLabel,&outLabel,&controllerLabel,&controllerStatus,&status,&connect,&disconnect,&refresh,&hide})addAndMakeVisible(c);
  inLabel.setText("MIDI input",juce::dontSendNotification);outLabel.setText("MIDI output",juce::dontSendNotification);controllerLabel.setText("Key monitor",juce::dontSendNotification);
  inputs.setTextWhenNothingSelected("Select input");outputs.setTextWhenNothingSelected("Select output");
  status.setJustificationType(juce::Justification::centredLeft);
  connect.onClick=[this]{manualDisconnected=false;open();};disconnect.onClick=[this]{manualDisconnected=true;stop();controllerStatus.setText("Key monitor paused.",juce::dontSendNotification);setStatus("Disconnected manually. Click Connect to resume.");};
  refresh.onClick=[this]{scan();selectSaved();suggestUMC(inputs,inDevices);suggestUMC(outputs,outDevices);};
  hide.onClick=[this]{if(auto* top=findParentComponentOfClass<juce::DocumentWindow>())top->setVisible(false);};
  sy85::bridgeDirectory().createDirectory();scan();selectSaved();suggestUMC(inputs,inDevices);suggestUMC(outputs,outDevices);
 }
 ~BridgePanel() override{stop();}
 bool manuallyDisconnected()const{return manualDisconnected;}
 bool reconnectSaved(){
  if(manualDisconnected)return false;
  if(input&&output&&socket)return true;
  scan();
  if(selectSaved())return open();
  suggestUMC(inputs,inDevices);suggestUMC(outputs,outDevices);
  setStatus("Confirm your MIDI ports once. The selection will be remembered.");
  return false;
 }
 void resized() override {
  auto r=getLocalBounds().reduced(16);
  auto row=r.removeFromTop(42);inLabel.setBounds(row.removeFromLeft(100));inputs.setBounds(row.reduced(2));
  row=r.removeFromTop(42);outLabel.setBounds(row.removeFromLeft(100));outputs.setBounds(row.reduced(2));
  row=r.removeFromTop(42);controllerLabel.setBounds(row.removeFromLeft(100));controller.setBounds(row.reduced(2));
  controllerStatus.setBounds(r.removeFromTop(42));
  row=r.removeFromTop(42);int n=4;for(auto* b:{&connect,&disconnect,&refresh,&hide})b->setBounds(row.removeFromLeft(row.getWidth()/n--).reduced(2));
  status.setBounds(r);
 }
};
class BridgeWindow final : public juce::DocumentWindow {
public:
 BridgePanel* panel;
 BridgeWindow():DocumentWindow("SY85 MIDI Bridge",juce::Colour(0xff252b2e),juce::DocumentWindow::allButtons){
  setUsingNativeTitleBar(true);panel=new BridgePanel();setContentOwned(panel,true);centreWithSize(620,310);
 }
 void showSettings(){
  setVisible(true);setMinimised(false);setAlwaysOnTop(true);toFront(true);
  juce::Component::SafePointer<BridgeWindow> safe(this);
  juce::Timer::callAfterDelay(150,[safe]{if(safe)safe->setAlwaysOnTop(false);});
 }
 void closeButtonPressed() override{juce::JUCEApplication::getInstance()->systemRequestedQuit();}
};
class BridgeApp final : public juce::JUCEApplication {
 std::unique_ptr<BridgeWindow> window;
public:
 const juce::String getApplicationName() override{return "SY85 MIDI Bridge";}
 const juce::String getApplicationVersion() override{return SY85_STUDIO_VERSION;}
 bool moreThanOneInstanceAllowed() override{return false;}
 void initialise(const juce::String& command) override{
  window=std::make_unique<BridgeWindow>();
  bool connected=window->panel->reconnectSaved();
  if(!command.contains("--auto")||!connected)window->showSettings();
 }
 void shutdown() override{window.reset();}
 void systemRequestedQuit() override{quit();}
 void anotherInstanceStarted(const juce::String& command) override{
  if(!window)return;
  if(command.contains("--auto")){
   if(window->panel->manuallyDisconnected()||window->panel->reconnectSaved())return;
  }
  window->showSettings();
 }
};
START_JUCE_APPLICATION(BridgeApp)
