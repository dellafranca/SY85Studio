// Node-only harness exercises the Max script's pure MIDI byte parser.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const messages=[];
const context=vm.createContext({outlet:(n, m)=>{assert.equal(n,0);messages.push(Array.from(m));}});
vm.runInContext(fs.readFileSync(path.join(__dirname,'../Ableton/SY85KeyMonitor.js'),'utf8'),context);
const midi=(...bytes)=>bytes.forEach(b=>context.msg_int(b));
const last=()=>messages.at(-1);
const held=(k)=>!!(last()[1+(k>>3)]&(1<<(k&7)));
midi(0x90,60,100);assert(held(60));assert.equal(last()[0],'/sy85/keys');assert.equal(last().length,18);
midi(64,90);assert(held(60)&&held(64)); // running status
midi(0x91,60,90,0x80,60,0);assert(held(60)); // two separate channels
midi(0x91,60,0);assert(!held(60)&&held(64));
midi(0xb0,123,0);assert(!held(64));
midi(0x90,69,0xf8,100);assert(held(69)); // MIDI clock interleaved
midi(0xf0,0x43,0x12,0xf7,60,90);assert(!held(60)&&held(69)); // system exclusive ignored
context.clear();for(let k=0;k<128;k++)assert(!held(k));
const event=last().at(-1);context.bang();assert.equal(last().at(-1),event);
console.log('PASS Max host tap MIDI byte parser and snapshot heartbeat');
