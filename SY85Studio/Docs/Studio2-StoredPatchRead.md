# Studio 2.0-dev.19 — automatic stored-patch read

The previous Sound popup identified a referenced patch correctly, but an
unresolved internal slot required an imported archive. Selecting the Sound now automatically requests a supported unresolved
internal Voice; the Instrument inspector similarly requests a referenced
internal Performance. The **Read from SY85** button remains a manual retry
when the request cannot run or does not succeed.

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

The dev.18 manual read was hardware-confirmed for AP Grand and BA Fingr
in SYnergy on the physical SY85 while the Song mixer remained active.
Dev.19 uses that same read-only path automatically after 200 ms of stable
selection, waiting up to 10 seconds for existing MIDI authority. There is
at most one automatic attempt per inspector visit; navigation invalidates
requests to a different patch, and cached records are never re-requested.
No new hardware write or mode-change path was added.

## Test on standalone Windows

1. Stop Song playback on the SY85. Open SYnergy in the graph, confirm
   the Song and wait until **Live Multi editing** appears and catalogue
   reads settle.
2. Choose an unresolved Voice not already retrieved or archived. Click
   its Sound without pressing **Read from SY85**. The popup should show
   the returned patch name, synthesis parameters and waveform reference
   if present. The Song, track, Browser and graph must remain in place.
   The selected Sound is still a read-only snapshot.
3. Close the popup and pick a different unresolved Sound; repeat. Reopen
   a previously retrieved Sound and verify no new request is sent.
4. If a track uses an unresolved Performance, click that Instrument
   first, then choose a layer and its Sound. Only supported internal
   references are offered. Navigate rapidly between unresolved Sounds
   and check that the displayed result always belongs to the selected
   patch.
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
unsupported aliases, archive conflict protection, graph identity,
selection debounce, busy wait, single attempt, manual-read suppression
and expiry. Native Windows compilation and the automatic trigger on
real hardware remain acceptance tests.
