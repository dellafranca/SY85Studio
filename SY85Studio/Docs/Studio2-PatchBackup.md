# Studio 2.0-dev.15 — one graph-based editing workspace

Hardware acceptance of dev.13: realtime controls and undo/redo confirmed by
Sean on the connected SY85. Previous audible pan behaviour depends on FX
send and dry routing; no change to pan encoding in this pass.

## Graph-first interface

- Arrangement and Tracks share a band: a full-width Arrangement banner feeds
  the strips below through an orthogonal bus. The selected path remains
  gold. Colour, labels and vector icons are complementary cues, not substitutes.
- The main header is Browser and Tools. The former Hardware Editor, Librarian,
  Sample Tools, MIDI Diagnostics, dependency report, allocation preview,
  report copy, refresh and backup management are accessible through Tools.
  Graph returns from any secondary tool. The advanced hardware editor remains
  a fallback until the graph offers equivalent capability.
- Click a graph tile to select it and open its primary inspector. The gold
  path follows dependencies, while the outlined tile identifies the actual
  selection. Only applicable inspector tabs appear: Track mix / Instrument
  or Synthesis / Details; Layer mix / Key and velocity / Synthesis / Details.
  Click Waveform or Sample directly for that dependency's inspector.
  Voice synthesis has a labelled parameter-group selector only when native
  data exists. Neither selecting a tile nor switching tabs changes native mode.
- The main graph has no root dropdown. Tools > Graph tools > Local snapshots
  offers deliberate offline snapshot selection and Follow current hardware
  snapshot. Browser still selects patches using its existing hardware rules.
- Key and velocity endpoints use the already tested Performance live route,
  enforce ordered inclusive endpoints, and synchronize the typed draft ranges
  with preserved wire bytes. They use the existing edit history/coalescer.
- The Waveform inspector reuses the preset directory. For a verified active
  native Voice, Stage waveform changes local edit-buffer bytes only; Tools >
  Send to Edit Buffer explicitly applies it, as in the original browser.
  Staging resets the existing parameter history and requires fresh confirmation
  for live edits. Nested and archived Voice waveforms are read-only here.

## Dependency data

Tools > Graph tools > Patch backup attaches a user-provided SYNTH ALL /
memory-addressed VC/DR/PF SYX archive to the project, exports the archive or
removes it. It requires unchanged local serialized state and MIDI epoch,
no pending edit/draft, and a validated address index. It never sends MIDI
or changes the device mode, patch assignments or current edit buffer.
Save the project to retain the archive. Existing edit-buffer captures
are not memory-addressed patch backups. Unique archive records are
candidates, not proof of current hardware contents. Missing records may show
factory-directory names marked '(factory)' and unverified; ambiguous and
unsupported aliases remain unresolved. No missing native data is fabricated.

## Remaining roadmap

Nested Instruments / Voices can be inspected and edited as local drafts
when the addressed source data exists (subject to shared-asset protection).
Live editing while a Song or Performance remains the active hardware mode
requires a separate verified, non-destructive patch-addressing workflow.
Do not silently switch mode or write stored slots to fake it. Remaining
assignment, FX, special waveform/sample and advanced parameters should move
into contextual graph tools before removing the fallback.

## Windows + SY85 acceptance

1. Start dev.15. Check the combined band, readable symbols, and gold routing
   for all tracks including any wrapped row. Verify Browser and Tools are
   the only main header actions; Graph returns from advanced tools.
2. Select a Track and try the relevant tabs: Track mix, Instrument
   or Synthesis (depending on assignment), Details. Click the Instrument,
   Layer, Sound, Waveform and Sample tiles and verify that the outline stays
   on the clicked tile even when changing tabs. Confirm navigation
   alone never changes the physical synth mode. Missing source data must
   be read-only. Inspect other saved roots only through Tools > Graph tools >
   Local snapshots; then follow the current hardware snapshot.
3. On a verified Performance, select Layer A, edit volume and then
   Key / velocity range. Play keys to verify split, undo/redo and restore.
   Existing FX-send/pan behaviour is unchanged.
4. On a verified Voice, select Layer A / Sound for live synthesis controls.
   Choose Waveform, optionally stage a different preset and confirm it is
   explicitly local until Send to Edit Buffer. Save the original patch first.
5. If an addressed patch backup is available, attach it through Tools >
   Graph tools > Patch backup and check dependency names without any audible
   or MIDI changes. Never assume a factory hint is the current stored patch.
