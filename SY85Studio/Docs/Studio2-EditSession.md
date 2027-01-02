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

## Studio 2.0-dev.21 — temporary live editing

Both physical mode round trips were confirmed on the owner's SY85 with
dev.20. In dev.21 the graph's Sound, Instrument and Performance Layer
inspectors offer **Edit live on SY85** for resolved, internally addressed
patches under the current live Song. The application graph and browser
stay in place. A contextual editor overlay owns the temporary session.

- Stop the sequencer, release any notes, and preserve important unsaved
  hardware edits before starting. Do not change programs or manipulate
  the hardware panel during the session; play notes to hear the changes.
- Before any temporary write, fresh SS/MU reads must exactly match the
  current Arrangement, and a fresh addressed read must exactly match the
  selected graph patch. For a Voice referenced by a Performance layer, the
  Performance's addressed bytes must also match, guarding the layer mapping.
- Switch physical mode, read and preserve the original edit buffer in
  `%APPDATA%\SY85Studio\Recovered Patches`. Stage the selected Voice or
  Performance at edit-buffer address 127/0 only; require exact readback
  before opening editable controls.
- Live Sound parameter groups, or Performance common/layer mix and key/
  velocity ranges, reuse the existing proven parameter codecs. A slider
  gesture is one undo step; Ctrl+Z/Ctrl+Y and visible buttons use the session's
  own bounded history. Layer enable/assignment, waveform replacement and
  unsupported addresses are not changed in this first session implementation.
- **Return to Song** (release keys first) settles pending edits and reads
  back the entire temporary buffer. If identical, an edited copy (when
  changed) is saved as an edit-buffer SYX in the recovery folder. Restore
  the original edit buffer, verify it, press/release SONG, and compare
  SS/MU exactly. Only matching readback resumes the live Song mixer.
- The edited SYX is a local copy, not an assigned graph asset or bank
  store. In Song mode the original stored patch still sounds; assigning
  edited copies and explicitly committing them to hardware is a later
  workflow. No bank write or Song mixer write is made here.
- On a timeout, changed route, external selection/edit, failed backup or
  mismatch, stop further writes, leave the live mixer offline and report
  any recovery paths. Never blindly write a backup into a changed buffer.
  If Studio is closed before normal return, the original recovery file
  remains; return to the original mode/Song manually and verify before
  resuming. The hardware mode is not itself encoded in addressed dumps;
  the confirmed physical transitions in dev.20 support this test build.

Portable simulations cover direct and nested patch binding, successful
Voice/Performance sessions, gesture history, exact candidate/restore checks,
changed stored address data, backup failures and changed mixer verification.
The actual temporary bulk staging and live edit controls require Windows/
hardware acceptance.

## Studio 2.0-dev.22 — final Voice readback verification

The owner confirmed a successful live Performance round trip in dev.21,
and audible realtime Sound cutoff/resonance edits including undo/redo.
However, the final Voice dump differed from Studio's predicted bytes.
The original recovery file was retained and there was no blind restore.

After draining live edits, dev.22 allows at most two fresh read-only
requests spaced by 900 ms if the first close readback does not match.
Duplicate responses received before a new request cannot verify it.
Every byte still has to match before saving the edited copy and restoring
the original buffer. No corrective parameter or bulk writes are issued
as part of the retry. If a mismatch persists (or staging/restoration
verification fails), the warning offers **Copy diagnostic report**, and
Studio attempts to save a text copy in Recovered Patches. It includes the
exact expected and received frames, differing byte offsets, mapped Voice
parameter names, checksums, and recent transmitted packets. Paste this
report into the test conversation. Do not reapply the original recovery
file blindly. Return to the original Song manually and verify the mixer
before starting another session.

## Studio 2.0-dev.23 — preview and keyboard mapping

The graph is the workspace. Reuse the legacy graphical keyboard mapper
instead of presenting only separate low/high note values.

- In a verified live Song, select an enabled Track and click **Preview**
  to hear a short note on its MIDI channel. A verified current standalone
  Sound also has a **Preview** action. These do not change any patch data.
- Start **Edit live on SY85** for a resolved Performance. The contextual
  editor shows all four coloured layer ranges aligned with a playable
  keyboard. Drag an edge to adjust a split, or the body to move its range.
  Shift-drag for fine adjustment. Double-click an edge and play or click a
  key to learn that endpoint. Ctrl-double-click resets the range.
- Each live range gesture is one undo/redo entry. The paired endpoints
  are validated together, and any hardware delta is ordered so no
  intermediate range has its low note above its high note.
- Click the keyboard to hear that note; change **Preview velocity** to
  test the layer velocity response. A Sound edit session likewise has
  a playable keyboard. Release notes before returning to the Song.
- On a root Performance's Layer **Key / vel** inspector, the same
  mapper is available. A standalone verified live Performance applies
  a split on release, through the native guarded editor. Draft mapping
  is local and atomic. Archived mappings are read-only; an unverified
  reference cannot send a preview or change a patch.
- Return to Song still uses exact buffer and mixer verification. An edited
  copy is saved locally; it is not automatically assigned or stored in a
  hardware bank.

The old hardware editors remain available during feature migration.
Next parity work includes graphical filter/amp/pitch envelopes, fuller
effects editing and routing, mute/solo and richer browser audition,
waveform/sample tooling, and explicit assignment/commit workflows.

## Studio 2.0-dev.24 — automatic preview

Preview defaults to on. Explicit clicks on a live enabled Track or the
verified current Voice/Performance audition a short note exactly once.
Selecting a Voice or Performance in the graph's always-visible Browser
waits for the actual selected edit buffer and settled transport before
auditioning; a superseded, expired or unverified selection stays silent.
The first enabled Performance layer's note and velocity range determines
the automatic note. Entering an explicitly requested temporary live edit
session auditions the verified staged patch once, without a bank write.

A graph navigation click never starts a temporary edit session. Archived,
unassigned or offline sounds in the graph, disabled tracks, drafts, and
passive refreshes (including startup, hardware follow, and undo/redo) stay
silent. Manual Preview and the clickable keyboard remain available as
before. Turn off **Tools > Advanced > Preferences > Automatic preview**
for silent browsing; the preference is saved locally, not in patch data.
