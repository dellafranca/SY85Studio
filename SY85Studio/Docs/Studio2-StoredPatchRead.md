# Studio 2.0-dev.18 — direct stored-patch read (hardware acceptance)

The previous Sound popup identified a referenced patch correctly, but an
unresolved internal slot required an imported archive. The popup now offers
**Read from SY85** for supported unresolved internal Voice slots; an
Instrument inspector can similarly read a referenced internal Performance.

## Wire and safety

Yamaha SY85 MIDI Data Format, section 3.1.1 (printed pp. 3–4):
https://data.yamaha.com/files/download/other_assets/0/317140/SY85E3.pdf

Use the documented bulk dump *request* (device 2n; 31 bytes), not a bulk
write. Select the exact format (VC or PF), stored internal bank type and
program number. Do not send a remote mode key, program change, edit-buffer
write or store operation. H8 drum, aliases and external/card references
remain unsupported by this read path. The address is derived from the
selected native Multi/Performance wire fields, never a factory name.

Only one request may be in flight, with an idle, confirmed native context,
an unchanged serialized state and MIDI epoch, a selected graph inspector
and an exact target address. A matching normal Voice/Performance frame
must have the expected device, format, internal bank, program, supported
layout, byte count and checksum. A changed context, wrong reply or timeout
cannot modify the native edit buffer. Addressed dumps are kept out of the
native edit-buffer consumer, even if unsolicited or late. Existing archive
records are not replaced or made ambiguous.

A successful read appends the addressed frame as ordinary project backup
metadata. The selected graph refreshes in place. The value is a stored
patch snapshot, not a verified live edit-buffer lease: inspection and
local-draft editing are supported, not live nested patch writes.
An attached archived Performance provides layer reference data for its
graph; an old archive is not evidence of current hardware assignments.

This development build deliberately requires one explicit button click
to demonstrate physical SY85 behaviour before automating reads on
selection. No new hardware write or mode-change path was added.

## Test on standalone Windows

1. Stop Song playback on the SY85. Open SYnergy in the graph, confirm
   the Song and wait until **Live Multi editing** appears and catalogue
   reads settle.
2. Select Track 1, click Sound (AP Grand), and press **Read from SY85**.
   The popup should show the actual returned patch name, synthesis
   parameter groups and a waveform reference if present. The Song,
   track selection, Browser and graph must remain in place. The
   selected Sound is still a read-only snapshot.
3. Close the popup. Select Track 2 and its Sound (BA Fingr); repeat.
4. If a track uses a Performance, click that Instrument and read it
   first, then choose a layer and its Sound. Only supported internal
   references are offered.
5. Play the same Song/notes again and confirm nothing has been selected
   or overwritten on the physical synth. Test a live track volume edit
   and undo/redo; restore the original value.
6. If no response arrives, wait for the timeout. Do not switch mode,
   store anything or disable bulk protection. Open Tools > Advanced >
   MIDI diagnostics and copy the diagnostic lines beginning
   "TX stored patch read", "RX stored patch", or "Stored patch read".
   The backup attachment path remains available.

The regression suite checks the exact read allow-list (stored writes
still rejected), address selection, mismatched and invalid replies,
unsupported aliases, archive conflict protection and graph identity.
Native Windows compilation and actual hardware replies remain acceptance
tests; support in SONG mode is documented as a protocol possibility, not
yet a hardware-verified result.
