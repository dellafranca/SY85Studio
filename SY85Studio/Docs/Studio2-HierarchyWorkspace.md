# Studio 2.0 — hierarchy workspace (A08 / #9)

28 December 2026 | development build **2.0-dev.1**.

The prior arrangement planner commit (92020cd) built on Windows, passed
64/64 CTest targets and the maintainer confirmed the read-only Multi
allocation workflow works. This increment expands the same local inspector
into a navigable hierarchy. It does not change the binary version or
plug-in identity (still 1.0.0, Syst/SyFx); the editor and Device Information
report a separate development label so they cannot be mistaken for the
installed stable release.

## How to use

Open **Patch actions > Inspect asset dependencies (read-only)** in Voice
or Performance, or **Multi > Dependencies > Inspect asset dependencies
(read-only)**. The Asset workspace opens on its new Hierarchy page. The
existing Dependency tree and, for Multi, Allocation preview remain
available as page tabs. Copy report copies the selected page's report.

- In Multi, all sixteen tracks occupy one horizontal row; + identifies
  an enabled track and - a disabled one. Select either; the selected
  logical channel does not cause hardware selection or a note.
- The selected native Instrument has four indexed Layers (A-D). A Voice
  becomes a one-layer Instrument with the remaining layers off. Voice
  and Performance snapshots have no fabricated Arrangement/Track.
- Select any layer to inspect its Sound, then Waveform and known sample
  mapping. The zone selector lists actual local model zones by MIDI key
  range and root note. The selected sample inspector exposes real model
  metadata (rate, frame count, loop, local locator), if present.
- The selected asset details show its project-local ID, revision, source,
  preserved byte count, unresolved state and **Used by** references
  (including disabled positions). Identical IDs indicate shared assets;
  browsing a shared Sound does not clone it or edit other layers.
- Native SY85 import has **no decoded PCM/zone mapping** yet. Missing,
  opaque and nonpreset dependencies stay explicit; no fabricated sample,
  waveform display, audio meter or allocation decision.
- Use keyboard Tab and activation keys to navigate the controls as well
  as the mouse. Reopen the window after changing a patch/backup: for the
  same root kind it remembers the previous track/layer/zone position and
  page within the editor instance, while the snapshot itself is refreshed.
  A different root kind starts on Hierarchy. Nothing is persisted to the
  DAW host-state blob or global preferences.

## Core contract

Source/StudioCore/HierarchyView.h owns the immutable graph snapshot and
projects a selected branch through Arrangement -> Track -> Instrument ->
Layer -> Sound -> Waveform -> Zone -> Sample. Track/layer/zone navigation
is positional and bounded, not interpreted as patch memory addresses.
Missing children have an explicit absent state. Initial selection prefers
the first enabled assigned position, then assigned, then an empty slot.
Invalid selections do not mutate existing state; restored out-of-range
positions are safely clamped. The report lists the total reverse-reference
count and at most 32 detailed references. No filesystem access, MIDI
commands, hardware handles or Processor reference is available to the
navigator or hierarchy panel.

The existing editor snapshot acquisition and authority checks are unchanged.
The allocation preview uses the same immutable source. This is read-only
navigation, not the final editable hierarchy canvas or DAW arrangement
designer. Graph transactions, drag/drop assignments, undo/redo, live
parameter inspectors, sample audition and firmware-specific writes remain
future increments. A08 stays open.

## Validation

studio_hierarchy is a portable and CTest regression target. It exercises
all sixteen tracks, sparse enabled selection, disabled positions, four layers,
shared Sounds, distinct roots, two sample zones and exact metadata, missing
references, invalid indices, snapshot reopen, same-position focus and
round-trip graph persistence, imported native Voice without PCM, empty
project, and immutability. The synthetic test adds no protected bank or PCM.

Final Linux C++20 run: **63/63 portable tests passed**. Focused hierarchy
test also passed ASan/UBSan (leak detection disabled due to container
limitations). JUCE is not installed in this environment; the Windows GUI
compile is not yet verified.

User acceptance: build Release in the separate development checkout with
-SkipPackage (not -Install). Confirm label 2.0-dev.1 and open the new
Hierarchy page in Multi, Voice and Performance. Select two tracks, inspect
all four layer rows, click Sound and Waveform, copy a report including
Used by, and toggle the original tree/allocation tabs. Close/reopen and
check selection; inspect with/without a user-owned backup. Resize to the
supported range and confirm controls, labels and scrollable inspector remain
usable. Confirm no MIDI Tx or mixer/patch changes from these navigation
actions. Windows GUI and physical-device results will be recorded separately.
