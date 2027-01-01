# Studio 2.0-dev.16 — one graph-based editing workspace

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
- The main graph has no root dropdown. Tools > Advanced > Reports and snapshots > Local snapshots
  offers deliberate offline snapshot selection and Follow current hardware
  snapshot. Browser still selects patches using its existing hardware rules.
- Key and velocity endpoints use the already tested Performance live route,
  enforce ordered inclusive endpoints, and synchronize the typed draft ranges
  with preserved wire bytes. They use the existing edit history/coalescer.
- The Waveform inspector reuses the preset directory. For a verified active
  native Voice, Stage waveform changes local edit-buffer bytes only; Tools > Advanced > Hardware recovery >
  Send to Edit Buffer explicitly applies it, as in the original browser.
  Staging resets the existing parameter history and requires fresh confirmation
  for live edits. Nested and archived Voice waveforms are read-only here.

## Everyday graph tools (dev.16)

The normal Tools menu contains only Patch files, available Librarian/Sample
tools, and Advanced. Return to graph appears only outside the hierarchy.
Advanced holds reports/snapshots, MIDI diagnostics, explicit hardware
recovery/writes, legacy hardware editors and preferences. Unavailable
commands, duplicate graph actions and the checked home-view entry are
omitted. The existing mode-specific hardware paths remain available as a
fallback. Go offline remains available in Advanced during an active Song
transfer, so it can be cancelled.

Select the Arrangement or root Instrument for Read from SY85. When a Song
needs physical confirmation instead, Confirm Song N asks the user to confirm
the actual selected Song on the SY85. Read replaces the current local native
snapshot only on explicit confirmation. A pinned snapshot offers Follow
hardware (local navigation, no MIDI); offline drafts expose neither native
files nor native recovery actions while the graph is displayed.
The Synthesis/Performance inspector offers Attach patch backup only when a
missing unresolved source actually needs it. No archive is fabricated and
the existing validated backup chooser is used.

## Dependency data

Tools > Patch files > Project patch backup attaches a user-provided SYNTH ALL /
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

1. Start dev.16. Check the combined band, readable symbols, and gold routing
   for all tracks including any wrapped row. Verify Browser and Tools are
   the only main header actions; Graph returns from advanced tools.
2. Select a Track and try the relevant tabs: Track mix, Instrument
   or Synthesis (depending on assignment), Details. Click the Instrument,
   Layer, Sound, Waveform and Sample tiles and verify that the outline stays
   on the clicked tile even when changing tabs. Confirm navigation
   alone never changes the physical synth mode. Missing source data must
   be read-only. Inspect other saved roots only through Tools > Advanced > Reports and snapshots >
   Local snapshots; then follow the current hardware snapshot.
3. On a verified Performance, select Layer A, edit volume and then
   Key / velocity range. Play keys to verify split, undo/redo and restore.
   Existing FX-send/pan behaviour is unchanged.
4. On a verified Voice, select Layer A / Sound for live synthesis controls.
   Choose Waveform, optionally stage a different preset and confirm it is
   explicitly local until Send to Edit Buffer. Save the original patch first.
5. If an addressed patch backup is available, attach it through Tools > Patch files >
   Project patch backup and check dependency names without any audible
   or MIDI changes. Never assume a factory hint is the current stored patch.

## Walkthrough: SYnergy

1. Use Browser to select the matching Song; on a connected SY85 with the
   matching physical Song, the Arrangement shows the live track mixer.
   Select the Arrangement banner to see the active track summary. Confirm
   Song N or Read from SY85 is available here when needed and safe; read
   explicitly replaces the local current snapshot.
2. Click Track 1. The gold route now shows the assigned Instrument and
   selected Layer, Sound, Waveform and Sample. Track mix controls that
   actually belong to the Song (volume, pan, transpose/tune, FX routing)
   are editable in the verified live mixer. Move volume while playing,
   then Ctrl+Z and Ctrl+Y; wait for MIDI settlement. Restore the value.
3. Click Track 2; the route and inspector should follow that assignment.
   Click its Instrument; if an archived Performance is available, inspect
   its common parameters. Click a Layer for its mix and key/velocity range;
   select Synthesis for its referenced Voice. Do not confuse these local
   nested snapshots with the active hardware edit buffer.
4. If a patch name says "(factory)" or the Synthesis inspector says only
   its patch reference is known, the application has not received the
   actual stored patch. Use Attach patch backup with your own SYNTH ALL
   or memory-addressed VC/DR/PF .syx archive. A unique archived candidate
   is not a verified live patch. With no archive, leave the missing source
   read-only; the Song mix remains usable.
5. To edit a verified Voice live, use Advanced > Hardware editors > Sound
   parameters (Voice) if the hardware context is still Song/Performance.
   Select the physical Voice/browser patch; return via Tools > Return to
   graph, then click the Sound tile, choose Filter and sweep cutoff. The
   green LIVE VOICE EDIT BUFFER scope shows verified live authority.
   Waveform staging remains local until explicitly sent via Advanced >
   Hardware recovery > Send to Edit Buffer.
6. For changes to dependencies, use Details > Edit local draft. Select
   a Track or Layer; import a local bank/SYX if needed, select the
   assignment and press Assign. Shared sources may require Independent
   copy first. Save the .sy85graph via Details > Save draft. Nothing
   in a draft deploys to hardware; Discard draft returns to the original
   snapshot and discards unsaved local edits.

For the updated graph-first workflow, see [Sound popup and permanent Browser (dev.17)](Studio2-SoundPopup.md).
