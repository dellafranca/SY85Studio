#include "FineDrag.h"
#include "RangeTrack.h"
#include "MultiColumns.h"
#include "Multi.h"
#include "BridgeBundlePath.h"
#include "BridgeLifetime.h"
#include <cassert>
#include <iostream>
#include <numeric>
using namespace sy85;
using namespace sy85::ui;
int main(){
 assert(fineDragExtent(100,127)==800);
 assert(fineDragExtent(30,127)==508);
 assert(fineDragExtent(200,127,1)==1600);
 assert(fineDragExtent(70,1900,100)==560);
 assert(rangeDragMotion(20,100,127,false)==20);
 assert(rangeDragMotion(20,100,127,true)==2.5);
 RangeTrack r{1,40,90,0,60};
 assert(r.drag(true,40,rangeDragMotion(4,60,126,true))==41);
 assert(r.drag(false,90,rangeDragMotion(-4,60,126,true))==89);
 assert(r.drag(true,40,rangeDragMotion(-100000,60,126,true))==1);
 assert(r.drag(true,40,rangeDragMotion(100000,60,126,true))==90);
 assert(std::accumulate(multiColumnWeights.begin(),multiColumnWeights.end(),0)==100);
 assert(multiColumnWeights.back()*1000/100-2-40>=45);
 auto route=multi::routeDescription(0,0x0c);
 assert(route.find("1A off, 1B off, 2A on, 2B on")!=std::string::npos);
 assert(route.find("Dry1 off, Dry2 off")!=std::string::npos);
 assert(route.find("Individual outs: off/off/off/off")!=std::string::npos);
 assert(multi::routeDescription(0x90,0x7c).find("Dry1 on, Dry2 on | Individual outs: on/off/off/on | Patch FX inherited")!=std::string::npos);
 const auto root=std::filesystem::absolute("Plugins");
 const auto contents=root/"SY85 Studio Audio.vst3"/"Contents";
 assert(bundledBridgePath(contents/"x86_64-win"/"SY85 Studio Audio.vst3")==contents/"Resources"/"SY85Bridge.exe");
 assert(bundledBridgePath(root/"DAW.exe").empty());
 assert(bundledBridgePath(root/"SY85 Studio Audio.vst3").empty());
 assert(bundledBridgePath("SY85 Studio Audio.vst3/Contents/x86_64-win/SY85 Studio Audio.vst3").empty());
 assert(!bridgeIdleExpired(100,500,15499)&&bridgeIdleExpired(100,500,15500));
 assert(bridgeIdleExpired(100,0,15100)&&!bridgeIdleExpired(100,0,999));
 assert(!bridgeIdleExpired(0,0,100000));
 std::cout<<"v0.93 precision, range and mixer geometry, read-only routes, bundled path and idle policy passed\n";
}
