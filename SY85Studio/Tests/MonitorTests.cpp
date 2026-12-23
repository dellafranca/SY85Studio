#include "BridgeFrame.h"
#include "BridgeSafety.h"
#include <cassert>
#include <vector>
int main(){for(auto b:std::vector<std::vector<uint8_t>>{{0x90,60,100},{0x80,60,0},{0xb0,0,0},{0xb0,32,9},{0xc0,12},{0xe0,0,64}}){assert(sy85::monitorFrame(b));assert(!sy85::bridgeFrame(b));assert(!sy85::allowedBridgeTx(b));}for(auto b:std::vector<std::vector<uint8_t>>{{},{0xfe},{0xf8},{0xc0,1,2},{0x90,60},{0x90,128,1}})assert(!sy85::monitorFrame(b));}
