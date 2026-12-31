# Studio 2.0-dev.8 — contextual Sound editing

The graph remains the primary workspace. Select a **Sound** card, or use
**Parameters** in its details, to open the parameter inspector beside the
graph. The hierarchy and highlighted connecting path stay visible. Return
to the dependency details with **Details**. No device-mode selection is
needed to browse the graph.

The inspector covers filter, output/tuning, amplitude envelope, filter
envelope rates and levels, pitch envelope rates and levels, LFO,
modulation wheel/foot, aftertouch, and assignable sliders. These are
explicitly mapped normal-Voice fields. Other native operations, including
effects algorithms and waveform replacement, stay in the existing tools.
Slider changes are committed on release (or a completed numeric edit), not
streamed during a drag.

## Editing scope

- A current, verified native Voice can be changed through the existing
  parameter/history/MIDI route. The selected Sound must identify the
  exact current Voice. The MIDI connection epoch, edit-buffer generation,
  bytes and existing transfer/automation guards are checked again before
  each commit. DAW bridge live editing requires automation already armed.
  This path never sends a program selection, mode activation or slot write.
  The inline Undo/Redo buttons use the existing native history path.
- Another Sound is read-only until a local draft is opened or started.
  Editing a draft changes only the chosen native parameter and its
  checksum; it does not send MIDI or overwrite the preserved legacy
  backup. Saving the draft does not save to a hardware slot. Draft
  Undo/Redo uses graph history.
- A Sound shared by multiple layers or by an Instrument shared across
  tracks cannot be edited in place; isolate the relevant branch with an
  independent copy first. An edited Sound is not considered an unchanged
  archived patch by the arrangement allocation planner.
- A normal Voice with missing or incompatible native/waveform data is not
  an editable candidate. No native bytes or missing waveform are invented.
- Audition remains limited to the existing dev.6 temporary, verified
  standalone Voice workflow. Graph navigation does not silently put the
  hardware into Voice mode for nested Sounds.

## Windows acceptance

Close the standalone application and DAWs before building the development
branch. From the SY85Studio subdirectory:

```powershell
powershell -ExecutionPolicy Bypass -File .\Build-Development.ps1 -Launch
```

1. With the SY85 connected, receive a known Voice and return to Graph.
   Select its Sound. Verify the highlighted branch and the parameter
   groups remain visible, the scope shows current verified Voice, and
   filter cutoff/resonance match the native editor.
2. Change cutoff and resonance, releasing each slider. Verify the synth
   responds, MIDI diagnostics show the same parameter route as the
   existing editor, and the native editor agrees. Verify inline Undo and
   Redo. In a DAW, verify the same mapped automation parameter with the
   bridge already armed; do not expect continuous drag automation yet.
3. In an archived or layered Voice, select Sound; verify no live parameter
   edits are possible, start a local draft, change one parameter, undo/redo
   and save/reopen. No MIDI or hardware mode change should result. Verify
   audition only in the already-supported verified Voice context.
4. Test shared-layer and shared-Instrument references, missing native
   data, hardware disconnection and changing the hardware Voice while
   dragging. Check the scope and rejection/readback messages; a stale
   graph selection must not edit a newly selected Voice.
5. Resize the Graph and open/close Parameters without changing its root.
   Confirm connectors remain unobstructed, controls fit, and navigation
   returns to ordinary dependency details.

All 68 portable tests passed, including the new Sound parameter suite.
The focused suite additionally verifies the edit ticket's generation and
epoch guard. JUCE/Windows compilation, visual acceptance and MIDI/
automation testing on the physical SY85 remain to be completed.
