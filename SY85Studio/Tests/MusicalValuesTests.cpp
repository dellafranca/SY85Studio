#include "RangeTrack.h"
#include "MusicalValues.h"
#include <iostream>
using namespace sy85::ui;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
 CHECK(noteName(0)=="C-2"&&noteName(60)=="C3"&&noteName(127)=="G8");
 for(int n=0;n<128;++n){CHECK(parseNote(noteName(n))==n);CHECK(parseNote(std::to_string(n))==n);}
 CHECK(parseNote("Db3")==61&&parseNote(" f#2 ")==54&&parseNote("C-1")==12);
 CHECK(parseNote("Cb3")==59&&parseNote("B#2")==60);
 for(auto bad:{"","H3","C9","C-3","C","C#","F2x","C+-3","128","-1","C9999999"})CHECK(!parseNote(bad));
 CHECK(formatValue(MusicalValue::pan,0)=="C");
 CHECK(formatValue(MusicalValue::pan,-31)=="L31");
 CHECK(formatValue(MusicalValue::pan,31)=="R31");
 for(int n=-31;n<=31;++n)CHECK(parseValue(MusicalValue::pan,formatValue(MusicalValue::pan,n),-31,31)==n);
 CHECK(parseValue(MusicalValue::pan,"center",-31,31)==0);
 CHECK(!parseValue(MusicalValue::pan,"R32",-31,31));
 CHECK(!parseValue(MusicalValue::pan,"L-2",-31,31));
 CHECK(formatValue(MusicalValue::semitones,12)=="+12 st");
 for(int n=-63;n<=63;++n)CHECK(parseValue(MusicalValue::semitones,formatValue(MusicalValue::semitones,n),-63,63)==n);
 CHECK(formatValue(MusicalValue::fineSteps,7)=="+7");
 CHECK(!parseValue(MusicalValue::fineSteps,"+8",-7,7));
 CHECK(!parseValue(MusicalValue::fineSteps,"2ct",-7,7));
 CHECK(!parseValue(MusicalValue::number,"abc",0,127));
 for(int n=0;n<128;++n){
  CHECK(rangeNote(noteBoundary(n,1024)+1,1024)==n);
  CHECK(rangeNote(noteBoundary(n+1,1024),1024,false)==n);
 }
 CHECK(rangeNote(-100,1024)==0&&rangeNote(1200,1024)==127);
 CHECK(rangeEndpoint(80,60,true)==60&&rangeEndpoint(20,60,false)==60);
 CHECK(rangeEndpoint(30,60,true)==30&&rangeEndpoint(100,60,false)==100);
 for(int minimum:{0,1})for(int lo=minimum;lo<=127;++lo)for(int hi=lo;hi<=127;++hi){
  sy85::ui::RangeTrack t{minimum,lo,hi,56.f,105.f};
  CHECK(t.grip(false)-t.grip(true)>=9.99f);
  CHECK(t.pickLow(t.grip(true))&&!t.pickLow(t.grip(false)));
  CHECK(t.drag(true,lo,0)==lo&&t.drag(false,hi,0)==hi);
  CHECK(t.drag(true,lo,500)==hi&&t.drag(false,hi,-500)==lo);
  CHECK(t.drag(true,lo,-500)==minimum&&t.drag(false,hi,500)==127);
  CHECK(t.drag(true,lo,t.x(hi)-t.x(lo))==hi);
 }
 std::cout<<"All 128 Yamaha notes, pan and transpose round trips, strict input validation and inclusive range geometry passed\n";
}
