#include "StudioCore/AssetGraph.h"
#include <cassert>
using namespace sy85::studio;

int main(){
 Graph g;
 auto sample=g.add("Sample",Sample{"local.wav",44100,1000,Loop{100,900}});assert(sample);
 assert(!g.add("Bad loop",Sample{"local.wav",44100,100,Loop{20,101}}));
 auto wave=g.add("Wave",Waveform{{Zone{*sample,0,63,48},Zone{*sample,64,127,72}}});assert(wave);
 assert(!g.add("Wrong edge",Sound{*sample}));
 assert(!g.add("Missing edge",Sound{999}));
 auto sound=g.add("Sound",Sound{*wave},Origin{"SY85","I-A1",{0,127,255},true});assert(sound);
 Instrument i;i.layers[0]={*sound,true};i.layers[1]={*sound,false};
 auto first=g.add("First",i),other=g.add("Other",i);assert(first&&other);
 Arrangement a;a.tracks[0]={*first,true,1,127};a.tracks[1]={*other,true,2,100};
 auto song=g.add("Song",a);assert(song);
 assert(g.closure(*song).size()==6);
 assert(g.usedBy(*sample).size()==2&&g.usedBy(*sound).size()==4);
 assert(!g.erase(*sound,1));
 auto old=g;
 assert(!g.detachSound(*first,0,99,"Independent"));assert(g==old);
 auto independent=g.detachSound(*first,0,1,"Independent");assert(independent);
 assert(g.get<Instrument>(*first)->layers[0].sound==*independent);
 assert(g.get<Instrument>(*first)->layers[1].sound==*sound);
 assert(g.get<Instrument>(*other)->layers[0].sound==*sound);
 assert(g.get<Sound>(*independent)->waveform==*wave);
 assert(g.find(*independent)->origin==g.find(*sound)->origin);
 assert(g.usedBy(*sound).size()==3&&g.usedBy(*independent).size()==1);
 assert(!g.replace(*first,1,"Stale",i,{}));
 assert(!g.replace(*first,2,"Wrong kind",Sound{*wave},{}));
 auto updated=*g.get<Instrument>(*first);updated.layers[0].low=100;updated.layers[0].high=40;
 auto before=g;assert(!g.replace(*first,2,"Bad range",updated,{}));assert(g==before);
 assert(g.erase(*song,1));assert(g.erase(*other,1));assert(!g.erase(*sample,1));
 auto latest=g.nextId();auto copy=g.clone(*sample,"Second sample");assert(copy&&*copy==latest);
 auto nodes=g.nodes();nodes.at(*wave).asset=Waveform{{Zone{999,0,127,60}}};
 assert(!Graph::restore(nodes,g.nextId()));
 assert(!Graph::restore(g.nodes(),*copy));
}
