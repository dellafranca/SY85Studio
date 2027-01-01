# Studio 2.0-dev.20 — hardware mode round-trip acceptance

The graph is the user-facing model; the physical synthesis mode is a
transport detail. In dev.19, the owner confirmed the Song graph can obtain
addressed Voice and Performance parameters without replacing the Song or
opening another application workspace.

Yamaha's SY85 MIDI Data Format describes mode-dependent parameter groups
(Multi, Performance, Voice, Drum) and layer-Voice editing within Performance
mode. There is no documented direct nested Voice/Performance write address
inside a Song. The next milestone therefore checks a temporary mode change
on the physical device before enabling any nested live edit session.

## Test

1. Use standalone Studio, connect the SY85, select a Song and wait until
   the graph indicates a live mixer. Stop playback and preserve any important
   unsaved physical edit-buffer work before proceeding.
2. Select an internal Sound in the graph; wait for its stored parameters.
   Click **Test live edit session** in the Sound popup. For a Performance,
   select its Instrument node and use the same button in the inspector.
3. Confirm the test prompt. Watch the hardware LCD: the app reads the
   current Song number (SS) and exact mixer (MU), presses/releases the Voice
   or Performance mode key, requests the respective edit buffer, waits five
   seconds, presses/releases SONG, and reads SS and MU again.
4. The graph stays on the original Arrangement throughout. Confirm the final
   prompt only if the hardware actually entered the requested mode and
   returned to the original Song. A returned addressed SS/MU/VC/PF dump is
   not alone proof of panel mode. Studio disarms live mixer control before
   asking, then reads the mixer again when the operator confirms.
5. If interrupted, timed out, or mismatched, return to the original Song
   manually, confirm the Song and receive the mixer. No recovery write is
   attempted automatically.

There is no patch selection, note audition, parameter write, Song bulk write,
or bank store in this test. The edit buffer read is not necessarily the
selected graph patch: don't judge its name or sound yet. The actual selected
patch staging, backup/restoration of edit buffers, continuous control and
undo/redo will follow only once both hardware mode transitions are verified.
Existing mixer undo/redo history is cleared when disarming for confirmation.
External and unresolved memory references remain unavailable.
