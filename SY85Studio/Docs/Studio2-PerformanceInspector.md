# Studio 2.0-dev.11 — Instrument and Layer editing

The Graph remains the primary workspace. A Performance's mixer belongs to
the Instrument and Layer nodes, not its Voice/Sound parameters. Clicking
the Instrument card of a supported Performance opens its common mix
inspector. Clicking a Layer card opens that layer's controls. Clicking
the purple Sound card still opens the existing Sound inspector. Use
**Details** to return to dependency information and draft assignment actions.

## Controls and scope

- **Instrument:** total level, FX 1/2 levels A/B, FX mix and balance.
- **Layer A–D:** enable/disable, volume, pan, fine tune, transpose and
  FX send. A disabled layer retains its values but its faders are disabled.
  A one-Voice wrapper has no native Performance mix fields; it retains
  the existing dependency and Sound inspectors.
- The live controls are enabled only on the current verified native
  Performance root, with an established live mixer, exact matching bytes,
  matching connection/recall/selection identity, and no active transfer,
  preview or mute/solo override. A Performance can have missing Voice/PCM
  dependencies and still have a verified editable native mix.
- Live faders stage changes during the drag through the existing
  Performance LiveStream, which coalesces outgoing MIDI parameter messages.
  One complete sweep is one undo entry. Release commits the final desired
  value, subject to existing incoming/transport authority guards.
  Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z and inline history operate within the
  selected live Performance or the active offline draft.
- The existing tested layer enable/disable path uses the verified
  Performance edit-buffer transfer (not the unreliable packed layer
  switch live parameter or a stored bank write). Its undo/redo uses the
  same transfer and normal settling/auto EXIT guard.
- Archived and nested Performances have local draft controls only, even
  when the native bytes are complete. A shared Instrument must be made
  independent via the track's Details before editing. Draft edits preserve
  original state bytes, all Sound references and unaffected native fields;
  an enable change updates both the graph layer and native metadata.
  The allocation planner continues to require mapping for edited assets.
- Effect algorithm selection/routing, bank assignment, note/velocity
  ranges, and track mixer editing remain in their existing tools.
  No navigation action changes the SY85 device mode or writes a slot.

## Physical Windows acceptance

1. Close the standalone and DAWs, build the development branch and launch.
2. In Hardware Editor, enter Performance, select/receive a known Performance
   with at least two enabled layers, and wait for existing live readiness.
3. Return to Graph. Click its Instrument card. Verify total level and
   FX controls match the native editor. Sweep total level while holding a
   note; check undo and redo, and compare the final native value.
4. Click Layer A. Check the five controls and enable button. Hold a note
   and sweep volume/pan/fine tune; check FX send and transpose. Verify one
   undo/redo action restores the complete sweep. The gold path must remain
   visible. Repeat on Layer B to check that the correct layer is targeted.
5. Toggle a layer off and on; verify the native state and audible result.
   Wait for the existing bulk-transfer guard between layer switches.
   Check Undo/Redo for layer switching, then switch back to Sound and
   confirm previous filter sweeps and history still work.
6. Verify an archived Performance is read-only until local draft creation;
   adjust a mix value, toggle a layer, undo/redo, save/reopen. No MIDI
   should be sent. Check independent copy protection and missing backup.
7. During a slow drag, change the hardware patch/connection; no further
   value from the stale gesture should target the new edit buffer.

Portable coverage extends the existing graph / Performance LiveStream
tests with mapped common and layer field changes, unknown-byte preservation,
ticket checks, coalescing and grouped history, draft transactions, shared
Instrument protection and retained original project state. Dev.10
real-time Voice filter and accelerated undo/redo were confirmed on the
physical SY85. Dev.11 JUCE/Windows build and hardware testing are pending.

## Dev.12 follow-up

- Keep a live Performance's exact identity during transport settling, but
  disable new parameter edits until ready. Undo/Redo can be queued for up
  to 3.5 seconds, then applied only if the same snapshot, connection,
  selection, inspector and history entry still match. Cancel on a context
  change rather than sending stale edits. The inspector reports waiting.
- The Pan control now displays L31/C/R31, accepts the same signed/labelled
  values as the native editor, and double-clicks to centre. The layer
  toggle uses ASCII text to eliminate Windows source-encoding corruption.
- The graph pan test checks subgroup 1..4, parameter 5, raw 1 and 63,
  and the undo/redo sequence through LiveStream. This is a wire-level
  check, not proof of acoustic panning. On a layered stereo/effected patch
  other layers and FX can mask a layer's pan. Test a single active layer
  with both physical stereo channels; compare native Performance pan.
  If needed, after the sweep settles use Patch Actions > Receive
  Performance, open MIDI Diagnostics, and inspect the "RX Performance pan
  readback" line. It compares local against received values for the same
  named Performance (not a stored-slot selection). Receive replaces local
  state with the hardware's reply and may clear incompatible history.
  No speculative change to the MIDI pan encoding or FX routing is made.

Hardware confirmation (dev.12): the maintainer confirmed undo/redo now
works. He also confirmed the previously established FX-send interaction
with audible pan. Retain the verified pan mapping; stereo/dry routing
must be configured explicitly, not silently changed by a pan edit.
