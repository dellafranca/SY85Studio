# 2.0-dev.25 — graph-directed Browser

The left Browser now follows the selected graph object. Track/Instrument shows
available local Performance and single-Voice instruments; Layer shows normal
Voices; Sound shows the 244 preset waveform references; Waveform/Sample
identifies the current sample-data limitation. At the root, existing hardware
browsing remains available until a draft exists, when local roots are listed.

Select a row to assign it. The first successful assignment creates a local
draft automatically. Import, copy-on-write and assignment are a single history
transaction. The selected track/layer is isolated from other references; native
memory addresses and original legacy bytes are retained as provenance, not
deployment instructions. Ctrl-Z/Ctrl-Y or the inspector history controls undo
and redo. The right inspector follows the selected node. Save the portable
.sy85graph draft; discard requires confirmation. The Browser accepts the user's
existing library and attached addressed backup; it does not imply factory names
are verified patch data. An imported SYX bank remains local.

Preview: native browsing and verified live parameter preview retain their
existing paths. A local normal-Voice substitution or preset waveform change
can automatically invoke the existing guarded temporary Voice audition in
standalone Voice mode. In Song/Performance mode replacements are **project-only**;
the audible arrangement remains unchanged until a future verified deployment.
No assignment in this iteration writes a stored bank, and no missing PCM is
synthesised or fetched.

## 2.0 product direction
- One graph, permanent contextual Browser, right inspector, clear paths and
  direct manipulation; retain the old editors solely for capabilities still to migrate.
- Project-first storage and DAW state: save graph assets and references, with
  local project/library capacity independent of physical patch slots. The
  device is the sound engine and a managed, verified working set.
- Next: allocation and safe automatic temporary deployment, full-context
  previews, restore/reconciliation, shared asset semantics, full DAW project
  recall; only explicitly requested exports program permanent hardware banks.
- Add a master audio/output bus in the graph mapped to the DAW's audio routing
  and metering, including external audio input configuration.
- Factory Voice, Performance and Song starter content requires verified
  redistribution rights; factory name metadata alone is not a patch library.
- TG500 device profile and macOS Audio Unit are release requirements, not
  claims of current compatibility. Verify native layouts, routing, and host
  recall separately before enabling device transport.
