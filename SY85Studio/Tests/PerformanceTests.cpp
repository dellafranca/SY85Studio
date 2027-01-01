#include "Performance.h"
#include "PerformanceVoiceNames.h"
#include "BridgeSafety.h"
#include "BridgeState.h"
#include "PatchLibrary.h"
#include <iostream>
#include <fstream>
#include <iterator>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
using namespace sy85;
using namespace sy85::pf;
template<class F>bool rejected(F fn){try{fn();return false;}catch(...){return true;}}
Bytes load(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
// Synthetic frame constructed using externally corroborated field positions;
// not a proprietary factory patch and not a hardware capture.
Bytes fixture(){
 Bytes b(wireSize,0);b[0]=240;b[1]=67;b[3]=122;b[4]=2;b[5]=26;b.back()=247;std::string id="LM  0065PF";std::copy(id.begin(),id.end(),b.begin()+6);
 b[30]=0;b[31]=12;b[33]=2;b[34]=50;b[35]=64;std::string name="Test PF ";std::copy(name.begin(),name.end(),b.begin()+105);b[115]=100;
 for(int l=0;l<4;++l){size_t i=layerOffset(l);b[i+1]=uint8_t(l);b[i+2]=1;b[i+3]=uint8_t(2+l);b[i+4]=100;b[i+5]=0x32;b[i+6]=64;b[i+7]=32;b[i+9]=90;b[i+12]=0;b[i+13]=127;b[i+14]=1;b[i+15]=127;b[i+36]=12;}
 checksum(b);return b;
}
bool sameExcept(const Bytes& a,const Bytes& b,size_t offset){
 if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i)if(i!=offset&&i!=a.size()-2&&a[i]!=b[i])return false;return true;
}
int main(int argc,char** argv){
 const char* labels[]{"Internal 1 I","Internal 1 II","Internal 2 I","Internal 2 II"};
 for(int i=0;i<4;++i)CHECK(std::string(ui::voiceBankLabel(i))==labels[i]);
 CHECK(std::string(ui::voiceBankLabel(-1))=="Unmapped");
 CHECK(std::string(ui::voiceBankLabel(4))=="Unmapped");
 auto b=fixture();CHECK(layout(b));
 for(int layer=0;layer<4;++layer){
  CHECK(layerUiEditable(b,layer,false)&&!layerUiEditable(b,layer,true));
  auto off=change(b,layer,Field::enabled,0);
  CHECK(!layerUiEditable(off,layer,false)&&value(off,layer,Field::volume)==value(b,layer,Field::volume));
  CHECK(layerUiEditable(change(off,layer,Field::enabled,1),layer,false));
  for(int other=0;other<4;++other)if(other!=layer)CHECK(layerUiEditable(off,other,false));
 }
 CHECK(!layerUiEditable({},0,false)&&!layerUiEditable(b,-1,false)&&!layerUiEditable(b,4,false));
CHECK(!capture(b));CHECK(!allowedBridgeTx(b));
 for(int l=0;l<4;++l){auto* ref=layerFactoryVoice(b,l);CHECK(ref&&ref->bank==l&&ref->program==2+l&&!ref->performance);}
 CHECK(std::string(layerFactoryVoice(b,0)->name)=="SP SawSt");CHECK(factoryVoiceAt(0,2)==layerFactoryVoice(b,0));CHECK(!factoryVoiceAt(-1,2));CHECK(!factoryVoiceAt(0,63));CHECK(slotLabel(62)=="H7");
 auto renamed=change(b,0,Field::program,8);CHECK(std::string(layerFactoryVoice(renamed,0)->name)=="AP Grand");
 auto external=b;external[layerOffset(0)+1]|=8;checksum(external);CHECK(!layerFactoryVoice(external,0));CHECK(layerBankBytes(external,0)=="00:08");CHECK(layerReferenceDiagnostic(external,0)=="Layer A bank 00:08 voice 01:02 (A3) unresolved (read only)");CHECK(external[layerOffset(0)+1]==8);CHECK(!layerFactoryVoice({},0));CHECK(!layerFactoryVoice(b,4));
 // CO Dream, layer B. Only factory reference fields are reproduced.
 auto flagged=b;
 const auto pos=layerOffset(1);
 flagged[pos+3]=1;
 for(int low=0;low<128;++low){
  flagged[pos+1]=uint8_t(low);checksum(flagged);
  const bool alias=low>=16&&low<=19;
  CHECK(directoryBank(flagged,1)==((low<4||alias)?low%4:-1));
  CHECK(internalBank(flagged,1)==(low<4));
  CHECK(factoryReferenceBank(flagged,1)==alias);
  CHECK(assignableBank(flagged,1)==(low<4||alias));
  CHECK(displayedBankId(flagged,1)==((low<4||alias)?low%4+1:100));
  if(low<4||alias){
   CHECK(std::string(ui::voiceBankLabel(displayedBankId(flagged,1)-1))==labels[low%4]);
   for(int id=1;id<=4;++id){
    auto selected=selectDisplayedBank(flagged,1,id);
    if(id==low%4+1){
     CHECK(selected==flagged&&!aliasAssignmentEdit(flagged,selected));
    }else{
     CHECK(selected==selectInternalBank(flagged,1,id));
     CHECK(sameExcept(flagged,selected,pos+1));
     CHECK(aliasAssignmentEdit(flagged,selected)==alias);
    }
   }
   CHECK(rejected([&]{selectDisplayedBank(flagged,1,0);}));
   CHECK(rejected([&]{selectDisplayedBank(flagged,1,100);}));
  }else CHECK(rejected([&]{selectDisplayedBank(flagged,1,2);}));
  if(low>=4&&!alias){
   CHECK(rejected([&]{selectInternalBank(flagged,1,2);}));
   CHECK(rejected([&]{selectReferencedSlot(flagged,1,9);}));
  }
  if(!alias)continue;
  const auto original=flagged;
  CHECK(layerFactoryVoice(flagged,1)==factoryVoiceAt(low-16,1));
  CHECK(rejected([&]{change(flagged,1,Field::program,9);}));
  CHECK(rejected([&]{change(flagged,1,Field::bank,low==16?2:1);}));
  CHECK(sameExcept(flagged,change(flagged,1,Field::volume,114),pos+4));
  for(int bank=1;bank<=4;++bank){
   auto internal=selectInternalBank(flagged,1,bank);
   CHECK(layout(internal)&&internalBank(internal,1)&&internal[pos+1]==bank-1);
   CHECK(sameExcept(flagged,internal,pos+1)&&aliasAssignmentEdit(flagged,internal));
   CHECK(!allowedBridgeTx(internal)&&allowedBridgeTx(editBuffer(internal)));
  }
  for(int slot=0;slot<=62;++slot){
   auto selected=selectReferencedSlot(flagged,1,slot);
   CHECK(layout(selected)&&selected[pos+1]==low&&selected[pos+3]==slot);
   CHECK(sameExcept(flagged,selected,pos+3));
   CHECK(aliasAssignmentEdit(flagged,selected)==(slot!=1));
   CHECK(!allowedBridgeTx(selected)&&allowedBridgeTx(editBuffer(selected)));
  }
  CHECK(!aliasAssignmentEdit(flagged,change(flagged,1,Field::volume,114)));
  CHECK(rejected([&]{selectInternalBank(flagged,1,0);}));
  CHECK(rejected([&]{selectInternalBank(flagged,1,5);}));
  CHECK(rejected([&]{selectReferencedSlot(flagged,1,-1);}));
  CHECK(rejected([&]{selectReferencedSlot(flagged,1,63);}));
  CHECK(rejected([&]{selectReferencedSlot(flagged,4,2);}));
  CHECK(editBuffer(flagged)[pos+1]==low);
  if(low==17){
   CHECK(std::string(layerFactoryVoice(flagged,1)->name)=="SP Space");
   CHECK(layerBankBytes(flagged,1)=="00:11");
   CHECK(layerReferenceDiagnostic(flagged,1).find("(A2) 110S factory reference (explicit assignment only)")!=std::string::npos);
  }
  CHECK(flagged==original);
  flagged[pos]=1;checksum(flagged);CHECK(!layerFactoryVoice(flagged,1));CHECK(displayedBankId(flagged,1)==100);CHECK(rejected([&]{selectDisplayedBank(flagged,1,2);}));flagged[pos]=0;
 }
 CHECK(directoryBank({},-1)==-1&&directoryBank(b,4)==-1);
 CHECK(displayedBankId({},0)==0&&displayedBankId(b,-1)==0&&displayedBankId(b,4)==0);
 auto req=request();CHECK(req.size()==31&&req[12]=='P'&&req[13]=='F'&&req[28]==127&&req[29]==0&&allowedBridgeTx(req));
 auto stored=req;stored[28]=0;CHECK(allowedBridgeTx(stored));
 auto bad=req;bad[28]=6;CHECK(!allowedBridgeTx(bad)); // no internal Performance bank 3
 FormatProof proof;CHECK(!proof.canSend(b));CHECK(!proof.verify(b));auto send=editBuffer(b);CHECK(capture(send));CHECK(proof.verify(send)&&proof.canSend(b));proof.reset();CHECK(!proof.canSend(b));CHECK(proof.verify(send));CHECK(allowedBridgeTx(send));CHECK(send[30]==127&&send[31]==0);
 for(size_t i=0;i<b.size();++i)if(i!=30&&i!=31&&i!=b.size()-2)CHECK(send[i]==b[i]);
 auto changed=change(b,2,Field::detune,-4);CHECK(value(changed,2,Field::detune)==-4);CHECK(changed[layerOffset(2)+5]==0x3c);CHECK(sameExcept(b,changed,layerOffset(2)+5));
 for(int l=0;l<4;++l){
  for(auto s:fields){int v=s.min;if(s.field==Field::noteHigh)v=60;if(s.field==Field::velHigh)v=64;
   auto n=change(b,l,s.field,v);CHECK(layout(n));CHECK(value(n,l,s.field)==v);
   size_t count=0;for(size_t i=0;i<b.size();++i)if(i!=b.size()-2&&b[i]!=n[i])++count;CHECK(count<=1);
   CHECK(rejected([&]{change(b,l,s.field,s.max+1);}));
  }
  CHECK(value(b,l,Field::bank)==l+1);
 }
 auto n=change(b,0,Field::noteLow,60);CHECK(rejected([&]{change(n,0,Field::noteHigh,59);}));
 auto card=b;card[layerOffset(0)+1]|=8;checksum(card);CHECK(layout(card));CHECK(!internalBank(card,0));CHECK(rejected([&]{change(card,0,Field::program,5);}));
 auto flag=b;flag[layerOffset(0)+2]=0x41;checksum(flag);auto off=change(flag,0,Field::enabled,0);CHECK(off[layerOffset(0)+2]==0x40);
 for(size_t k=0;k<std::size(common);++k){if(k==2||k==3){CHECK(rejected([&]{changeCommon(b,k,90);}));continue;}auto c=changeCommon(b,k,common[k].max);CHECK(layout(c));CHECK(sameExcept(b,c,common[k].offset));}
 auto malformed=send;malformed[50]^=1;CHECK(!allowedBridgeTx(malformed));CHECK(!layout(malformed));
 auto odd=b;odd.insert(odd.end()-2,0);odd[5]++;checksum(odd);CHECK(validRaw(odd)&&!layout(odd));CHECK(!proof.verify(odd)&&!proof.canSend(b));CHECK(!allowedBridgeTx(odd));CHECK(rejected([&]{editBuffer(odd);}));
 CHECK(argc>=2);auto voice=load(argv[1]);CHECK(validSessionVoice(voice));auto project=encodeProjectState(true,voice,b,true);auto state=decodeProjectState(project);CHECK(state&&state->voice==voice&&state->performance==b&&state->performanceActive&&state->bridge);
 auto legacy=encodeProjectState(false,voice);CHECK(legacy==voice&&decodeProjectState(legacy)->performance.empty());
 project.pop_back();CHECK(!decodeProjectState(project));CHECK(decodeProjectState(encodeProjectState(false,voice,odd,true))->performance==odd);
 library::Collection lib;auto bank=lib.import("Test performance",b);CHECK(lib.at({bank,0}).editable);CHECK(lib.at({bank,0}).raw==b);
 auto o=lib.import("Unknown layout",odd);CHECK(!lib.at({o,0}).editable);CHECK(library::Collection::deserialize(lib.serialize()).at({bank,0}).raw==b);
 // Optional real factory data: source file is private and not included.
 for(int a=2;a<argc;++a){auto bytes=load(argv[a]);auto frames=decode(bytes);size_t count=0;
  for(auto f:frames)if(f.kind=="PF"){auto raw=std::span<const uint8_t>(bytes).subspan(f.offset,f.length);CHECK(layout(raw));CHECK(!allowedBridgeTx(raw));for(int l=0;l<4;++l){CHECK(layerFactoryVoice(raw,l));if(count==0&&l==1)CHECK(std::string(layerFactoryVoice(raw,l)->name)=="SP Space");CHECK(value(raw,l,Field::noteLow)<=value(raw,l,Field::noteHigh));CHECK(value(raw,l,Field::velLow)<=value(raw,l,Field::velHigh));}
   for(auto k:common)CHECK(raw[k.offset]>=k.min&&raw[k.offset]<=k.max);
   auto edit=editBuffer(raw);CHECK(allowedBridgeTx(edit));++count;}
  CHECK(count==128);std::cout<<"128 actual factory PF frames match mapped layout and field ranges\n";}
 std::cout<<"Performance capture, layer edits, packed flags, common fields, project recall and edit-buffer-only transport verified\n";
}
