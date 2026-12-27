# Studio 2.0 — offline asset graph foundation

27 December 2026. Development branch only; partial A03 / A04 (#4, #5).

## Model

The headless C++20 core is independent of JUCE and MIDI:

```
Arrangement -> Track[16] -> Instrument -> Layer[4] -> Sound -> Waveform
                                                            -> Zone[] -> Sample
```

Tracks, layers and zones are indexed value objects. Graph nodes have
project-local, monotonically assigned 64-bit IDs and optimistic revisions.
Multiple references can point to the same Sound, Waveform or Sample.
Deletion blocks if any reference (even a disabled layer) remains.
Shallow clone preserves dependency IDs; detachSound atomically makes a
separate Sound for one layer while keeping its Waveform shared.
Reverse references and transitive dependency closure are queryable.
Project state includes explicit active node selection. Native source bytes
and unresolved flags are retained separately from the editable model.

Samples can reference local assets and store frame count, sample rate and
an optional loop with exclusive end frame. No PCM or waveform mapping is
invented, and no path is opened by the core. Mapping zones validate MIDI
note bounds; loops validate against frame count. Waveform zone ordering
and overlap are preserved; no software playback behavior is implied.

## Project format and compatibility

ProjectCodec defines a separate bounded binary format with magic
`SY85GR`, version 1.0, fixed little-endian integer fields and bounded
length-prefixed records. It checks IDs, references, kind, ranges,
counts, duplicate IDs, booleans, exact consumption, selection, and version.
Unsupported versions are rejected without modifying any project. This is
a draft graph format, not a new VST state format. It does not yet provide
a checksum or atomic filesystem write; semantically valid altered bytes
can still decode.

DeviceAdapter is an offline import-only boundary. SY85 legacy adapter
uses the released host decoder, keeps the original bytes exactly (including
routing, slots and dependency archives), and creates a voice snapshot plus
an unresolved waveform with the exact three raw native reference bytes.
Performance and Multi import as explicitly unresolved snapshot nodes: no
guessed layer references, channel assignments, or live slot authority.
TG500 adapter is intentionally unimplemented pending protocol verification.

## Safety and scope

The original production Plugin.cpp, bridge, parameter IDs, MIDI authority
checks, host state format, installer and version are unchanged. None of
the graph code can send MIDI or write a synthesizer. The core is currently
linked only into tests. In particular, a saved slot or raw snapshot is
not proof of current hardware content.

This increment does not implement UI integration, full native reference
resolution, project file picker/save workflow, library synchronization,
PCM extraction, live register/write or TG500 support. A03 / A04 remain open.
The next increment should map validated PF/MU dependencies and native
assignment identities via existing codecs and MultiDependencies, then
integrate into the browser in read-only mode before writable operations.
Keep the existing legacy compatibility fixtures and owner/epoch gates.

## Offline test evidence

Two new portable regression targets cover graph sharing, detachment,
revision guards, invalid links, blocked deletion, sample loops, project
encoding, corruption and truncation rejection, unknown version handling,
and byte-for-byte original-state preservation across all five frozen
v1.0 fixtures. Tests are registered in the CMake and Python portable runners.

Windows/JUCE, Live and hardware acceptance require a maintainer build.
