#include "PortSelection.h"
#include "MidiRouting.h"
#include "LiveEditGate.h"
#include <vector>
#include <iostream>
using namespace sy85;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
static_assert(defaultRouting(false)==MidiRouting::hybrid);
static_assert(defaultRouting(true)==MidiRouting::host);
static_assert(hostNotes(defaultRouting(false)));
static_assert(!allowPhysicalPorts(defaultRouting(false),false));
static_assert(restoredVstRouting(true,false)==MidiRouting::hybrid);
static_assert(restoredVstRouting(false,false)==MidiRouting::host);
static_assert(restoredVstRouting(false,true)==MidiRouting::hybrid);
int main(){
 PortIdentity saved{"2","UMC404HD MIDI Out"};
 std::vector<PortIdentity> ports{{"1","Other synth"},{"2","UMC404HD MIDI Out"},{"3","Other device"}};
 CHECK(savedPort(ports,saved)==1);
 ports[1].id="4";ports[2].id="2";
 CHECK(savedPort(ports,saved)==1);
 ports.push_back({"5",saved.name});
 CHECK(!savedPort(ports,saved));
 ports[3].id="2";CHECK(savedPort(ports,saved)==3);
 ports[1].id="2";CHECK(!savedPort(ports,saved));
 CHECK(!savedPort(ports,{"2","No longer attached"}));
 CHECK(!savedPort(ports,{"",""}));
 LiveEditGate gate;
 CHECK(!gate.active()); // defaults and connection alone are inert
 gate.synchronise(false,true,false);CHECK(!gate.active());
 gate.synchronise(true,false,false);CHECK(!gate.active());
 gate.synchronise(true,true,true);CHECK(!gate.active());
 gate.synchronise(true,true,false);CHECK(gate.active()); // explicit successful receive/send
 gate.reset();CHECK(!gate.active()); // recall, import, loss, SDS, device change
 gate.synchronise(true,true,false);CHECK(gate.active());
 gate.reset();CHECK(!gate.active());
 return 0;
}
