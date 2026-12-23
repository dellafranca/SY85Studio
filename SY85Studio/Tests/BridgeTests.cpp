#include "BridgeFrame.h"
#include <array>
using sy85::bridgeFrame;
int main(){return !(bridgeFrame(std::array<uint8_t,3>{240,67,247}) && !bridgeFrame(std::array<uint8_t,3>{240,128,247}) && !bridgeFrame(std::array<uint8_t,3>{144,60,100}) && !bridgeFrame(std::array<uint8_t,2>{240,247}) && !bridgeFrame(std::array<uint8_t,4097>{}));}
