# Studio 2.0-dev.17 — Sound popup and permanent Browser

The graph is the editing workspace. Clicking a Sound or explicitly selecting
Synthesis opens its editor inside the existing window, over the right side
of the graph. It does not enter another native editor mode. A single-Sound
Layer or Instrument also opens the popup when selected. Multi-layer
Instruments retain their contextual mix and key/velocity controls.
Close (or Esc with focus in the popup) returns to Details on the same node.
Click another graph object to change context. The gold dependency path and
selected tile stay in place. The existing parameter groups, live slider
gestures, undo/redo, local draft and shared-source protections are reused.

The hardware Browser is always docked at the left, including after opening
old projects/settings that previously hid or detached it. Its original
patch-selection semantics are unchanged. The Browser header toggle and the
independent adjoining panel option are removed. Diagnostics can still be
opened via Tools > Advanced.

## Real data, exact identity

The old hardware Voice editor shows the device's last/current edit buffer,
not the Voice referenced by a Song or Performance layer. In SYnergy, for
example, selecting AP Grand must not display the cached SP Makro parameters.
The popup's source is the selected graph Sound, not the legacy editor.

- Verified current native Voice: live synthesis controls, no bank write,
  with the existing MIDI gesture/history pipeline.
- Addressed archived Voice: inspect the selected source; edit an independent
  local draft without switching device modes.
- Name-only/missing/ambiguous/unsupported patch: no invented parameter
  values. Attach a matching memory-addressed patch backup when available.
- No stored-Voice bank writes or speculative bulk requests are introduced.
  Reading referenced Voice data directly from the connected SY85 without
  leaving Song/Performance mode, then establishing safe editing authority,
  remains a separate hardware milestone.

The advanced legacy hardware mode options are explicitly labelled as mode
switches, not editors for the selected graph object. Temporary Voice-buffer
audition is not offered while the hardware context is Song or Performance.

## Acceptance on Windows + connected SY85

1. Launch dev.17. Confirm the left Browser is present immediately; Tools is
   the only persistent utility button in the graph header.
2. Select SYnergy (Song 1). Click Track 1 and its Sound. Confirm that the
   popup title is AP Grand (or the exact name from your attached backup),
   not SP Makro. If marked factory-only, the popup should say the data is
   unavailable and offer attachment of a valid patch backup.
3. Close the popup. The selected Song, track, layer and gold path should
   be unchanged. Select Track 2 and its Sound. Check BA Fingr or the exact
   backed-up name. No front-panel mode change or unrelated note should occur.
4. Select a verified current Voice in the Browser from Voice mode. Click
   its Sound in the graph, choose Filter, hold a note and sweep cutoff.
   Test Ctrl+Z and Ctrl+Y (allow MIDI to settle); Close should leave the
   graph and Browser visible. Restore the original cutoff.
5. If available, attach the user's own addressed SYX backup and repeat
   steps 2–3 to inspect the actual archived parameters. Confirm they are
   read-only until a local draft is opened. Never deploy a test draft.
6. Restart and confirm that Browser remains visible. Check normal window
   resize and reopen in a DAW if applicable.

The portable regression suite covers popup geometry, preference migration,
and selecting a missing/archived Sound inside an Arrangement while an
unrelated live Voice is cached. Windows rendering, native compilation and
physical MIDI behaviour are acceptance tests for the connected machine.

For the direct stored-patch read test, see [dev.18](Studio2-StoredPatchRead.md).
