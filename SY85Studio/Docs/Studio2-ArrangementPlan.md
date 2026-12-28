# Studio 2.0 — offline arrangement allocation preview (A05 / #6)

28 December 2026. Incremental development on develop/2.0. No release,
installer, plug-in IDs, host-state format, audio path or MIDI authority
changed. This is a planning/inspection feature, not a hardware compiler.

## Device constraints and evidence

The Yamaha SY85 Owner's Manual, pp. 148 and 319, describes 16 Multi
instruments, each mapped to its corresponding MIDI channel, and permits a
Voice or Performance assignment per instrument. Up to four layers form
a Performance (p. 30 and Performance edit coverage); specifications list
30-note nominal polyphony, 256 internal Voice slots (including drum slots
per the existing codec), 128 internal Performance slots, 10 Song setups
and dual DSP. The effects signal-flow explanation (p. 264) describes
shared Song-mode effects, not an independent two-DSP engine per part.
Wave RAM specification is 0.5 MB expandable to 3.5 MB; actual installed,
free, volatile and nonvolatile resources are not measured here.

Those are documented limits, **not** proof that all sixteen four-layer
Performances can sustain a particular note load. The planner displays
enabled layer slots, not dynamically allocated voices or actual polyphony.
Key/velocity splits, drum allocations, shared FX and wave memory mean a
real-device resource/readback check is still required. No TG500 capabilities,
firmware-specific mapping or alternate Voice layout is asserted.

## Planning model

Source/StudioCore/ArrangementPlan.h is a headless, const, offline projection
of a Project's Arrangement; it emits no SysEx, bytes for writes or device
commands. It proposes one part per enabled logical track using the selected
channel (one-based part = channel); disabled tracks retain their state
without allocating a route. If enabled tracks request the same channel,
neither receives an allocation: no silent channel merge or reroute.

For native assignments, the source is the original validated v1 Multi and
its embedded immutable dependency archive. Re-import the original and
compare the complete referenced instrument subtree (including node IDs,
revisions, values and raw origins) with the current graph. A matching
unmodified imported instrument can reuse the native address even if a
logical track requests a different destination channel; a changed
destination assignment is called out. No slot is derived solely from a
node's origin label or copied bytes. Edited/detached/new instruments need
an explicit patch/slot mapping; layered instruments are never flattened
into extra parts or silently projected to a one-layer Voice.

Report states:
- **Archived native candidate:** unchanged native internal address, unique
  archive patch with validated layout and unique enabled layer dependencies
  referencing known presets. This is a candidate, not a hardware or
  waveform-ROM match. Disabled layers are preserved; no change to them is
  proposed.
- **Native address only:** missing or ambiguous records, alternate Voice,
  opaque Drum, unproven Performance layout, missing enabled-layer Voice,
  or nonpreset/unknown waveform memory reference. No substitute selected.
- **Mapping required:** graph without a matching unchanged imported native
  assignment, including independent copies and edits to descendants.
- **Unsupported assignment:** external/unknown native assignment, retained
  in original host data without reinterpreting it as an internal slot.
- **Channel conflict:** duplicate enabled track channel.
- **Unsupported device profile:** TG500 placeholder; no allocation produced.
- **OFF:** disabled track, no proposed part.

Counts show distinct proposed parts and archived candidates separately.
Even if every enabled row has an archived candidate, hardware readback is
mandatory. No slot reservation, sample-memory accounting, FX reconciliation,
polyphony simulation, native writes, or project state format change is
implemented yet. A05 remains open.

## Editor

In Multi, open **Dependencies > Inspect asset dependencies (read-only)**,
then **Allocation preview**. The existing dependency tree remains available;
the report is scrollable, selectable, read-only and copyable. It shows all
16 logical tracks including disabled ones. The preview derives from the same
local snapshot used by the existing inspector. Attach the user's own valid
patch backup through the existing dependency import to resolve candidates.
Reopen after changing Multi or importing a backup. Voice/Performance
inspectors have no allocation-switch button.

## Test and maintainer acceptance

A new portable/CTest target, studio_arrangement_plan, exercises synthetic
1/4/16 enabled-track and sparse-channel arrangements; 16 four-layer
Performances (16 parts, not a 64-note polyphony claim); conflict detection;
exact address reuse and graph mutation invalidation; missing/ambiguous and
identical records; external/alternate/drum/nonpreset mappings; unavailable
Performance dependencies and disabled layers; empty and edited graphs; and
unsupported TG500. The test verifies no mutation and a reproducible report
after graph serialization roundtrip. No real bank/PCM added.

Final offline run: **62/62 portable targets passed** (GCC 14.2.0, Linux,
C++20, assertions enabled). The focused test passed AddressSanitizer and
UndefinedBehaviorSanitizer; leak detection is unavailable under the container
tracer and was disabled. All unchanged Source, Tests, Wave and Assets blobs
were checked against the parent commit (238 exact matches). No JUCE UI
compile or CTest build was possible in this execution environment.
The full Windows JUCE build and real GUI, hardware and DAW tests remain
required. In a separate checkout of develop/2.0:

```powershell
Set-Location .\SY85Studio
powershell.exe -ExecutionPolicy Bypass -File .\Build.ps1 -Configuration Release -AsioSdkDir "C:\SDKs\asiosdk" -SkipPackage 2>&1 | Tee-Object -Variable buildOutput
$buildExit = $LASTEXITCODE
($buildOutput | Out-String -Width 4096) + "`nBuild exit code: $buildExit" | Set-Clipboard
"Build exit code: $buildExit"
```

Do not install over the stable v1.0.0 or overwrite the working Live Set.
Open the development standalone after closing other editors and DAWs.
In Multi, inspect arrangements with and without a backup, then toggle and
copy the preview and tree; check disabled tracks, shared voice/performance
addresses, scrolling, close/reopen and no MIDI Tx or mixer change caused
by the inspector. Repeat with a copied Live Set if appropriate. Actual
readback and measured audio/route limits are subsequent acceptance work.
