# Studio 2.0 — Native dependency resolution and inspector

27 December 2026 — incremental A03 / A04 (#4, #5), following the
Windows-validated A03/A04 graph foundation at abf6c89 (62/62 tests).

## How to inspect

From Voice, Performance or Multi, select **Patch actions > Inspect asset
dependencies (read-only)**. In Multi the same inspector is available from
**Dependencies**. Expand rows and select an asset to see its source details.
Use **Copy dependency tree** for a text snapshot including all on/off states.
Identical IDs in the tree indicate the same graph node, not duplicate assets.
Reopen the window to inspect a new local snapshot; it is deliberately not live.

To resolve addressed Performance/Voice/Drum candidates, first attach the
user's own valid SYNTH ALL / patch backup with the existing Multi Dependencies
import option. Without a backup, the graph still exposes assignments, ranges,
and missing-reference placeholders. No bank transfer is requested by the
inspector. No filesystem or external library search is performed automatically.

## Mapping

- A Multi becomes an Arrangement with all sixteen parts, including disabled
  parts and the decoded level. The channel field uses the existing editor's
  nominal part/channel labels, not additional hardware authority.
- Internal Performance slots use the same four layers, enable state, key and
  velocity ranges as the proven Performance codec. Unsupported layouts retain
  exact raw data without guessed mappings. External/factory bank encodings
  remain opaque; the resolver does not mask them into internal slots.
- A normal Voice becomes a one-layer Instrument referring to a Sound and its
  native waveform reference. Drum records and 240-byte alternate Voice
  records retain exact native bytes with an unresolved waveform layout.
- Identical native slot references resolve to the same project Sound or
  Instrument; the index deduplicates exact duplicate records. Multiple
  distinct candidate records are ambiguous, so nothing is selected. Missing
  slots are represented explicitly, even for disabled references.
- Preset wave references with identical raw three-byte identities share a
  waveform node within this one import. Panel labels use the existing
  244-entry catalogue. Nonpreset/unknown references are not merged merely
  because their raw IDs match. No PCM, sample-zone, ROM offset, SDS mapping,
  reverse-flag aliasing or TG500 mapping is invented.
- Saved edit-buffer snapshots remain separate from addressed archive records,
  even when a host slot hint appears to match. The entire original v1 host
  state and every accepted native snapshot remain losslessly preserved.
  Parent nodes may be marked incomplete due to unresolved dependencies.

This replaces the initial placeholder-only PF/MU imports documented in
Studio2-AssetGraph.md. Other legacy project and graph format guarantees remain
unchanged. The inspector is created only on explicit menu selection, from a
local state copy under the existing session snapshot lock, then rendered on
the message thread. Existing audio, hardware authority, host state serialization,
patch commands, bridge and installer identity are unchanged. No write or restore
action is exposed.

The embedded backup and preset catalogue are currently the only dependency
sources; the external Patch Library and PCM/sample editors are not yet linked.

## Validation

- 61/61 portable tests passed (GCC 14.2, C++20).
- New synthetic dependency test covers repeated Voice/Performance references,
  disabled layers/parts, separate edit-buffer snapshots, exact duplicate versus
  ambiguous backups, missing and external slots, alternate Voice/Drum records,
  key and velocity ranges, shared preset-wave identities, graph save/reopen,
  tree projection, and existing bridge write rejection.
- All five frozen v1 state fixtures continue to round-trip exactly.
- Linux syntax-only compile against the checked-in JUCE headers (generated
  asset declarations stubbed): inspector header and both standalone and audio-effect Plugin.cpp configurations.
- Windows GUI/runtime acceptance still required. No Windows/macOS binary
  was built in this environment.

## Windows acceptance

Build on develop/2.0 without packaging or installing over the stable release.
Launch the development standalone from the build output. Check Voice,
Performance and Multi inspector opening/closing, expansion, copy report,
and visibility of missing versus archived candidates. In Multi, inspect
an existing backup and a copy without one; check repeated references share
IDs and no MIDI Tx, patch changes or live-state changes are caused just by
opening or clicking the inspector. Close the editor while the inspector is
open and confirm it also closes. Test the VST in a copied Live Set separately.
