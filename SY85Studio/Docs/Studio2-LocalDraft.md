# Studio 2.0 development — offline graph drafts (dev.2)

Open Asset workspace from a Voice, Performance or Multi. Click **Edit local draft** to start
from its local snapshot, or **Open draft** to load a previously saved .sy85graph file.
The draft is separate from both the host project and the synthesizer.

* Select a track or layer. Choose an existing Instrument or Sound from the dropdown and
  click Assign. IDs indicate sharing; incomplete nodes remain incomplete.
* Enable/disable a track or layer explicitly. Disable before clearing its assignment.
* Independent copy forks the selected track's Instrument or the selected layer's Sound.
  This is shallow: the underlying Sounds or Waveform remain shared, respectively.
  Shared Instruments (including disabled references) cannot have their layers changed
  until an independent Instrument is made for the track.
* Undo/Redo are local: up to 24 transactions per stack, bounded by 64 MiB per stack.
  Detached IDs are not recycled in the session. A new edit clears redo.
* Dependency tree and Allocation preview follow the draft. Changed Instrument closures
  need fresh native mapping; preserved native bytes are source evidence, not new patch data.
* Save draft writes the versioned standalone graph format (.sy85graph), not SysEx or
  a DAW state file. Open draft validates the format and starts a new history.
  Saved files contain the original legacy snapshot and source metadata; they are not
  sample audio exports. Closing the window hides it; opening Asset workspace again
  restores the draft. Discard draft requires a second click and returns to the snapshot.
  Closing the application/plugin editor without saving loses unsaved draft changes.

No MIDI, hardware writes, patch edits, audio changes, or DAW state updates are performed.
The candidate list contains only assets in the snapshot or loaded graph. No full bank
import, native patch synthesis, sample import or automatic slot allocation is attempted.
