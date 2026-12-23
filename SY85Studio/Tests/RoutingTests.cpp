#include "MidiRouting.h"
#include <cassert>
using namespace sy85;
static_assert(hostNotes(MidiRouting::host) && !directPorts(MidiRouting::host));
static_assert(!hostNotes(MidiRouting::direct) && directPorts(MidiRouting::direct));
static_assert(hostNotes(MidiRouting::hybrid) && directPorts(MidiRouting::hybrid));
static_assert(!allowPhysicalPorts(MidiRouting::host,false));
static_assert(!allowPhysicalPorts(MidiRouting::direct,false));
static_assert(!allowPhysicalPorts(MidiRouting::hybrid,false));
static_assert(allowPhysicalPorts(MidiRouting::direct,true));
static_assert(!allowPhysicalPorts(MidiRouting::host,true));
int main() {
 for(int ch=0;ch<16;++ch){
  const std::array<uint8_t,3> note{uint8_t(0x90|ch),60,100},bank{uint8_t(0xb0|ch),32,0};
  const std::array<uint8_t,2> program{uint8_t(0xc0|ch),7};
  for(auto mode:{MidiRouting::host,MidiRouting::hybrid}){
   assert(passHostMessage(mode,true,true,true,ch+1,note));
   assert(passHostMessage(mode,true,true,true,ch+1,bank));
   assert(passHostMessage(mode,true,true,true,ch+1,program));
   assert(!passHostMessage(mode,true,false,true,ch+1,program));
   assert(!passHostMessage(mode,true,false,true,ch+1,bank));
   assert(passHostMessage(mode,false,false,true,ch+1,program));
  }
  assert(!passHostMessage(MidiRouting::direct,true,true,true,ch+1,note));
 }
 assert(!passHostMessage(MidiRouting::hybrid,false,true,true,1,std::array<uint8_t,3>{0xf0,0x43,0xf7}));
}
