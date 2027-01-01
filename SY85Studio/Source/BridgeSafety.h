#pragma once
#include "BridgeFrame.h"
#include "Codec.h"
#include "PerformanceLive.h"
#include "EffectsWire.h"
#include "Multi.h"
#include "DeviceInfo.h"
#include "StoredPatchRead.h"
namespace sy85 {
// Only commands already emitted by the verified editor. No bank/store or SDS upload.
inline bool allowedBridgeTx(std::span<const uint8_t> b) noexcept {
 if(!bridgeFrame(b)) return false;
 try {
  if(b.size()==6 && std::ranges::equal(b,info::inquiry()))return true;
  if(b[1]==0x7e && b[2]<127)
   return (b.size()==7 && b[3]==3) ||
          (b.size()==6 && (b[3]==0x7d || b[3]==0x7e || b[3]==0x7f));
  if(b[1]!=0x43 || b.size()<5) return false;
  if(b.size()==239 && b[2]<16 && b[3]==0x7a && b[30]==127 && b[31]==0){
   auto f=decode(b);
   return f.size()==1 && f[0].kind=="VC" && f[0].checksum && f[0].count;
  }
  if(b.size()==pf::wireSize&&b[2]<16&&b[30]==127&&b[31]==0&&pf::layout(b))return true;
  const auto device=uint8_t(b[2]&15);
  auto same=[&](const auto& v){return b.size()==v.size() && std::equal(b.begin(),b.end(),v.begin());};
  if(b[2]==(0x20|device)) {
   if(multi::dependencies::isStoredRequest(b))return true;
   if(same(requestVoice(device))||same(pf::request(device))||same(songsetup::request(device))||same(info::systemRequest(device)))return true;
   for(int song=0;song<multi::songs;++song)if(same(multi::request(song,device)))return true;
   return false;
  }
  if(b[2]!=(0x10|device) || b.size()!=11) return false;
  if(same(remotePatchMode(true,true,device))||same(remotePatchMode(true,false,device))||same(remotePatchMode(false,true,device))||same(remotePatchMode(false,false,device)))return true;
  if(same(remoteStop(false,device))||same(remoteStop(true,device))||same(remoteExit(false,device))||same(remoteExit(true,device))||same(remoteSong(false,device))||same(remoteSong(true,device))||same(remoteSongStep(true,true,device))||same(remoteSongStep(true,false,device))||same(remoteSongStep(false,true,device))||same(remoteSongStep(false,false,device)))return true;
  if(fx::isTypePacket(b,device)||fx::isRoutingPacket(b,device))return true;
  if(b[3]==0x29 && b[4]==0)return multi::parse(b,device).has_value();
  if(b[3]==0x29 && b[4]==1)return pf::parseLive(b,device).has_value();
  if(b[3]!=0x29 || b[4]!=2 || b[5]!=0 || b[8]!=0)return false;
  for(const auto& p:parameters)if(p.number==b[6]*128+b[7])return b[9]>=p.minimum&&b[9]<=p.maximum;
 }catch(...){}
 return false;
}
}
