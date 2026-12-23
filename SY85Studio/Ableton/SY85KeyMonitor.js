// Max for Live JS: read only the data copied from midiin. The actual MIDI
// stream is passed directly to midiout by the patch, never by this script.
inlets = 1;
outlets = 1;
var held = [];
var status = 0, pending = [], needed = 0, event = 0, sysex = false;
for (var i = 0; i < 128; ++i) held[i] = 0;
function snapshot() {
    var m = ["/sy85/keys"];
    for (var j = 0; j < 16; ++j) {
        var bits = 0;
        for (var k = 0; k < 8; ++k) if (held[j*8+k]) bits |= (1 << k);
        m.push(bits);
    }
    m.push(event);
    outlet(0, m);
}
function bang() { snapshot(); }
function clear() {
    for (var j = 0; j < 128; ++j) held[j] = 0;
    pending = []; status = 0; needed = 0; sysex = false;
    snapshot();
}
function msg_int(b) {
    if (b < 0 || b > 255 || b !== Math.floor(b)) return;
    if (b >= 248) return; // realtime bytes can appear between data bytes
    if (b >= 128) {
        pending = [];
        if (b === 240) { sysex = true; status = 0; return; }
        if (b >= 240) { sysex = false; status = 0; needed = 0; return; }
        sysex = false; status = b;
        needed = ((b & 240) === 192 || (b & 240) === 208) ? 1 : 2;
        return;
    }
    if (sysex || !status || !needed) return;
    pending.push(b);
    if (pending.length < needed) return;
    var kind = status & 240, channel = 1 << (status & 15);
    var note = pending[0], value = pending[1];
    pending = [];
    if (kind === 144 && value > 0) {
        held[note] |= channel;
        event = ((event + 256) & 0x7fffff00) | 128 | note;
        snapshot();
    } else if (kind === 128 || (kind === 144 && value === 0)) {
        held[note] &= ~channel;
        snapshot();
    } else if (kind === 176 && (note === 120 || note === 123)) {
        for (var j = 0; j < 128; ++j) held[j] &= ~channel;
        snapshot();
    }
}
