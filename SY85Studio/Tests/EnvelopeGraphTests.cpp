#include "EnvelopeModel.h"
#include "AutomationVoice.h"
#include "BridgeSafety.h"
#include <fstream>
#include <iostream>
#include <set>
using namespace sy85;
using namespace sy85::eg;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed: " #x "\n";return 1;}}while(0)
static_assert(index(92)==20&&index(140)==37&&index(115)==29);
static_assert(index(96)==65&&index(100)==69);
static_assert(forPage(0)==Kind::filter&&forPage(9)==Kind::filter&&forPage(10)==Kind::filter);
static_assert(forPage(1)==Kind::amplitude&&forPage(2)==Kind::pitch&&forPage(3)==Kind::none);
static_assert(!initiallyOpen(0)&&initiallyOpen(1)&&initiallyOpen(2));
int main(int argc,char** argv){
 CHECK(argc==2);
 std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> source((std::istreambuf_iterator<char>(f)),{});
 CHECK(validSessionVoice(source));CHECK(automationCount==70);
 for(int id=96;id<=100;++id){
  auto p=parameters[index(id)];CHECK(p.offset==161+id-96);CHECK(p.minimum==1&&p.maximum==127);
  bool rejected=false;try{parameterChange(p,0);}catch(...){rejected=true;}CHECK(rejected);
  auto invalid=parameterChange(p,1);invalid[9]=0;CHECK(!allowedBridgeTx(invalid));
 }
 CHECK(!shape(Kind::filter,{}));CHECK(!shape(Kind::none,source));
 auto a=shape(Kind::amplitude,source),p=shape(Kind::pitch,source),b=shape(Kind::filter,source);
 CHECK(a&&p&&b);
 CHECK(a->held.points.size()==5&&a->held.rates.size()==4&&a->release.rates.size()==1);
 CHECK(a->held.points[0].raw==0&&a->held.points[1].raw==63&&a->held.points[4].raw==0);
 CHECK(a->held.points[2].parameter==index(120)&&a->release.rates[0].parameter==index(119));
 CHECK(!a->release.points[0].editable()&&!a->release.points[1].editable());
 CHECK(p->held.points.size()==4&&p->release.points.size()==2&&p->release.rates.size()==1);
 CHECK(p->held.points[0].parameter==index(96)&&p->release.points[1].parameter==index(100));
 CHECK(b->held.points.size()==5&&b->release.points.size()==3&&b->release.rates.size()==2);
 CHECK(b->held.points[4].parameter==index(150)&&b->release.points[2].parameter==index(152));
 const auto before=source;
 std::set<int> all;
 for(auto* model:{&*a,&*p,&*b})for(auto* phase:{&model->held,&model->release}){
  auto x=positions(*phase);
  CHECK(x.size()==phase->points.size());CHECK(x.front()==0&&x.back()==1);
  for(std::size_t i=1;i<x.size();++i)CHECK(x[i]>x[i-1]);
  for(const auto& point:phase->points)if(point.editable()){
   CHECK(all.insert(point.parameter).second);
   auto field=parameters[point.parameter];
   CHECK(point.raw==source[field.offset]&&point.level()>=0&&point.level()<=1);
  }
  for(auto rate:phase->rates){
   CHECK(all.insert(rate.parameter).second);
   CHECK(rate.raw==source[parameters[rate.parameter].offset]);
  }
 }
 CHECK(source==before);CHECK(all.size()==29); // 7 amp + 9 pitch + 13 filter parameters
 auto fast=b->held;for(auto& r:fast.rates)r.raw=0;auto x=positions(fast);fast.rates[0].raw=63;CHECK(positions(fast)[1]<x[1]);
 CHECK(dragValue(index(140),30,80,80)==0&&dragValue(index(140),30,-80,80)==63);
 CHECK(dragValue(index(96),64,100,100)==1&&dragValue(index(96),64,-100,100)==127);
 // Test each graph control through the same automation model (host gesture path).
 for(int i:all){
  AutomationVoice voice;CHECK(voice.adopt(source));
  auto values=voice.values();auto field=parameters[i];
  int changed=values[i]==field.minimum?field.maximum:field.minimum;
  values[i]=changed;CHECK(voice.update(values,true));
  auto changes=voice.take(3);CHECK(changes.size()==1&&changes[0].index==std::size_t(i)&&changes[0].value==changed);
  auto msg=parameterChange(field,changed);CHECK(allowedBridgeTx(msg)&&msg[6]*128+msg[7]==field.number);
  CHECK(validSessionVoice(voice.data()));
  for(std::size_t j=0;j<source.size();++j)if(j!=std::size_t(field.offset)&&j!=237)CHECK(voice.data()[j]==source[j]);
 }
 // Legacy dump containing raw 0 in a newly mapped pitch level stays untouched on
 // adopt, offline recall and unrelated edit; 0 is never emitted as a parameter.
 auto unusual=source;unusual[161]=0;
 unsigned sum=0;for(std::size_t j=6;j<unusual.size()-2;++j)sum+=unusual[j];unusual[237]=(128-sum%128)%128;
 AutomationVoice voice;CHECK(voice.adopt(unusual));auto values=voice.values();
 CHECK(values[index(96)]==1);
 CHECK(!voice.update(values,false)&&voice.data()==unusual&&voice.take(70).empty());
 values[0]=values[0]?0:1;CHECK(voice.update(values,true));CHECK(voice.data()[161]==0);
 CHECK(voice.take(70).size()==1);CHECK(!voice.receive(index(96),0));
 CHECK(voice.adopt(unusual));CHECK(!voice.update(voice.values(),true));CHECK(voice.take(70).empty());
 return 0;
}
