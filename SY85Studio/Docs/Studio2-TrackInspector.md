# Studio 2.0-dev.13 — Arrangement and Track editing

Click the Arrangement node for the active-track overview. Click one of
its 16 Track cards to edit that part in the same graph. The separate
Instrument, Layer and Sound cards remain available for their own
properties. "Details" returns to dependency inspection and offline
assignment, copy and draft actions.

The Track inspector exposes the existing Song/Multi mixer controls:
- Enable/disable, volume, pan, fine tune, transpose.
- Inherit patch pan (VCE) or edit explicit track pan (L31/C/R31).
- Patch FX or Multi FX; per-track FX send, Dry 1 and Dry 2 when using Multi
  FX. Inherited values are preserved, not overwritten.

The physical SY85's FX-send and dry-routing configuration affects
audible pan; this was already established in hardware testing. Pan does
not change FX send, FX source or dry switches behind the user's back.
Drum tune/transpose and disabled-track faders retain the native editor's
restrictions. No undocumented Arrangement master level is invented.

Live edits require the current confirmed Song, matching native Multi
bytes, connection/recall/selection identity, normal MIDI readiness, and
no temporary monitor/preview/transfer. The existing Multi Live coalescer
is the only transport. A sweep is one history entry; early Undo/Redo can
wait up to 3.5 seconds for the previous transmission, with exact context
and snapshot checks. No additional bank write, Song selection, patch
activation or recall is issued by graph navigation.

An offline draft with matching native mixer metadata can also be edited.
Native bytes, typed track enabled/volume and original V1 state are
preserved consistently; unrelated assignments and unknown bits stay
untouched. Native assignment changes remain separate draft actions and
allocation remains a preview. Arbitrarily remapped channel/part graphs
do not gain native mixer authority.

## Windows + connected SY85 acceptance

1. Select and verify an existing multi-track Song in the Hardware
   Editor, wait until it reports Live, and return to Graph.
2. Click Arrangement to check active-track names and levels. Click Track
   1 and check volume, pan mode, FX source, send and dry switches match
   the hardware editor. Use two stereo outputs.
3. Hold/play a note on the selected channel and sweep volume. Undo then
   immediately redo; compare the corresponding native mixer values.
4. Test explicit track pan with Multi FX and the appropriate dry routing,
   then select Patch FX and verify the dormant switches/send are preserved.
   Restore the original mix using Undo.
5. Click Track 2 and verify edits address only Track 2. Test on/off and
   undo/redo. Check that an inactive track cannot edit other faders.
6. With the device disconnected or a local draft, verify that graph
   navigation sends no MIDI and draft edits are saved locally only.

Portable tests cover all sixteen track addresses, exact pan packets,
FX source/dry switch preservation, disabled/drum field restrictions,
one-sweep history, queued redo, draft revision guards and round trip.
Only physical hardware testing can confirm acoustic behaviour.
