# Studio 2.0-dev.7 — graph-first workspace

31 December 2026 — development branch only. The graph is now the main
editor surface on launch, not a separate dependency window or a command
buried under Patch actions. The native Voice, Performance and Song/Multi
editors remain available, but they are secondary tools rather than modes
that the user must navigate to understand the sound.

## Navigation

- The five tiers remain Arrangement → Track → Instrument → Layer →
  Sound / Waveform / Sample. A single Sound or Instrument can be inspected
  independently; no fake arrangement is added.
- Wider gutters expose the actual connecting lines. A neutral branching bus
  shows all track/layer positions; the thick, continuous gold route and
  directional endpoints show the selected branch. Missing dependencies end
  the route; unavailable samples are not fabricated. Two-row track/layer
  layouts route through side rails and gaps, not across sibling cards.
- The root picker lists available local arrangements and instruments,
  including the stand-alone sound's one-layer instrument. Selecting roots,
  tracks, layers or zones never selects a hardware program or changes the
  device mode. Use Follow current hardware snapshot to unpin a root.
- Local snapshots refresh from existing processor state when it changes,
  at most once per second, or via Refresh. No MIDI request is issued by
  this refresh; the existing startup and hardware-readback behaviour
  continues independently. Root and position are preserved across changes
  when the same logical root is available.
- Use Edit sound / Edit instrument / Open mixer on the current root to
  open its existing native parameter editor without switching hardware
  mode. The action is disabled for offline drafts or non-current roots.
  It rechecks the local state before opening; if it changed, refresh and
  select again. Graph returns to the workspace.
- Hardware editor opens the original editors via explicit, existing mode
  activation workflows (or opens the already-current editor without
  activation). Their established confirmation/recall gates are unchanged.
- Library, Browser, MIDI diagnostics and hardware-specific Patch actions
  remain available.

## Drafts

Start or open a local graph draft to change its assignments, import banks,
make independent copies, or undo/redo. Roots can be browsed within the
same draft without creating history entries; undo/redo preserves the
viewed root whenever it remains available. Automatic snapshot refresh never
replaces a draft, including during a file chooser. The selected root is
saved in the existing .sy85graph format. Ctrl+Z / Ctrl+Y in Graph affect
the draft only, never the hardware editor's edit history.

Temporary, verified Sound audition remains subject to the dev.6 safeguards.
It still requires a synchronised standalone Voice edit buffer; nested
Sounds are not automatically promoted into physical Voice mode. Native
parameter editing is still provided by the existing native editors, not
a new in-graph live parameter command path. Assignment/dependency edits
remain offline until a future verified hardware deployment workflow.

The graph, draft format, legacy state format, plug-in identity, audio
path, MIDI transport and native editor operations are preserved.

## Windows acceptance

Build the existing development branch only; close standalone and DAWs
first. From the SY85Studio subdirectory:
```powershell
powershell -ExecutionPolicy Bypass -File .\Build-Development.ps1 -Launch
```

1. On launch, verify Graph is visible inside the application, even before
   a patch arrives. The original startup readback should populate it.
2. Receive or select existing Voice, Performance and Multi snapshots using
   the native editors. Return to Graph; inspect cached roots in the picker
   without external MIDI traffic. Verify Follow current hardware snapshot.
3. In a Multi, select distant tracks (1 and 16), then layers A–D; judge the
   neutral branch bus and gold path. Resize the window and verify the
   scrollable workspace, labels, disabled positions and unobstructed lines.
   On a known preset waveform verify the route ends at the waveform,
   without a fabricated sample.
4. Edit the current root's native parameters, return to Graph and confirm
   the refreshed snapshot and selected branch. Verify no native mode
   activation occurs on merely opening the current root editor.
5. Start a draft, browse available roots, change a layer assignment, switch
   roots and undo/redo. Verify draft data/history survives Graph →
   Hardware editor → Graph and that saving/opening still works.
6. Confirm diagnostics and the existing dev.6 audition acceptance on the
   physically connected SY85. Repeat graph navigation with the standalone
   device disconnected: no MIDI request, mode or patch change should be
   triggered solely by graph operations.

Portable tests cover the root navigation, snapshot identity, draft undo/
redo, preserved graph/native bytes, and orthogonal route geometry in wide
and narrow, mapped and unmapped layouts. Actual JUCE rendering and MIDI
hardware acceptance require the maintainer's Windows build.
