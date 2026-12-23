#include "pcm.hpp"
#include <cassert>
#include <limits>
using namespace sy85;
double energy(double hz,double q,double cutoff){std::vector<int16_t> d(48000);for(size_t i=0;i<d.size();++i)d[i]=int16_t(16000*std::sin(2*std::acos(-1.)*hz*i/48000));PCM p(d,48000,48000,60,Loop{0,d.size()},Envelope{},Filter{cutoff,q});p.on(60,127);double e=0;for(int i=0;i<48000;++i){double y=p.next();assert(std::isfinite(y));if(i>24000)e+=y*y;}return e;}
int main(){assert(energy(100,0.707,1000)>100*energy(10000,0.707,1000));assert(energy(1000,4,1000)>10*energy(1000,0.707,1000));std::vector<int16_t>d{16384};PCM p(d,48000,48000,60,Loop{0,1},Envelope{},Filter{1000,.707});p.on(60,127);float first=p.next();assert(first>0&&first<.1);for(int i=0;i<10000;++i)p.next();assert(std::abs(p.next()-.5)<1e-5);p.off(60);p.on(60,127);assert(p.next()==first);try{PCM bad(d,48000,48000,60,{},Envelope{},Filter{24000,1});return 1;}catch(const std::invalid_argument&){} }
