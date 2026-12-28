# Studio 2.0-dev.4 — human-readable hierarchy

Replaces the all-uppercase, unlabeled hierarchy buttons and large diagnostic
text region with a purpose-built visual workspace. The existing Voice,
Performance, Multi, Librarian and device controls retain their original looks.

* Arrangement (indigo), Tracks (cyan), Instrument (gold), Layers (green),
  Sound (violet), Waveform (coral), Sample (blue) each occupy one evenly
  spaced labelled tier. Voice/Performance omit the two Multi-only tiers.
* Selected path uses coloured connectors and clear outlines. On/off states
  are textual (compact tracks use + / -); unavailable and unassigned assets
  aren't invented. A layer with incomplete dependency data has a warning
  marker and full tooltip. Colour alone never conveys the state.
* Patch cards use normal mixed-case typography, concise names, secondary
  status and ellipsis rather than squeezing a long technical string into
  a small button. Full name, address and warnings remain in the tooltip.
* A dedicated right sidebar shows selected asset details, source, reference
  count and focused position; assignment/search controls and document
  actions are grouped below. No mapped zones means no dead zone selector.
* Copy report still returns the original full hierarchy report.
  Undo/redo, bank import, save/open, native dependency/plan views and keyboard
  selection use the same existing graph transactions. No MIDI or writes.
* At narrower windows tracks and layers use two rows. Resize geometry is
  portable and regression-tested; default window is 960x660, min 650x620.

## Windows acceptance

Verify Multi, Performance and Voice hierarchy layouts in both snapshot and
draft modes; resizing, 16 tracks and 4 layers, selection and tooltip, zone
selector if mapped, read-only details, assign/search, independent copy,
undo/redo, library import, save/open and report tabs. Check both 100% and
scaled display if available. The full GUI requires JUCE and is not rendered
or built in the portable Linux environment.

![Illustrative geometry-based preview](Studio2-HierarchyDesign-preview.png)

This is an illustrative render of the tested layout geometry, using example
asset names and equivalent system typography; it is not a captured JUCE or
Windows screenshot.
