# Historical release notes

## V010.md

# 0.10
Direct section buttons and previous/next page navigation; diagnostic selector hidden until diagnostics enabled. Resizable panel. Corrected slider callback so selecting a different parameter with the same numeric value still commits the edit. Portable core tests only; JUCE and hardware testing pending. Not an exact front-panel replica; envelope curves and waveform selection deferred.


## V011.md

Integrated preview: 65 single-byte controls, eleven pages, voice effects routing/types/levels, raw filter levels and fine tune, local patch import/save, optional ASIO SDK configuration. Import never sends automatically. Raw values are not converted to signed display units. Portable tests passed; JUCE/Windows and hardware not tested. Performance editing, graphical envelopes, waveform selection, full librarian, host automation/recall and hardware audio routing are not implemented. ASIO requires SDK and Windows validation.


## V012.md

# 0.12.0 — consolidated source baseline
15 December 2026. Main v0.11 and WAVE1 v0.1.10 are combined under one CMake tree. Existing Plugin.cpp and codec are unchanged. This is build-level integration, not runtime integration: no new GUI controls, no hardware SDS routing or native audio path. Combined test exercises both namespaces and verifies Yamaha request ignored by SDS receiver, cancellation, and generic PCM output. All 13 C++ tests passed on Linux Release with assertions enabled in legacy tests. Windows/JUCE/ASIO and hardware untested. No new Yamaha format claims. Next: explicit sample retrieval UI with serialized MIDI dispatch and bounded queues, then shared voice/native audition. No automatic hardware writes.

Reproduce: `cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release`, `cmake --build build-core`, `ctest --test-dir build-core --output-on-failure`.


## V013.md

# v0.13 — experimental SDS receive UI
Extends v0.12; interactive context still reports v0.11 as latest separate editor.
Explicit sample number and universal SDS device ID, receive/cancel/export controls. Uses existing MIDI ports and serialized JUCE message timer; no audio-thread MIDI I/O. Live voice sends disabled during retrieval; port changes cancel transfer. No sample upload or bank write added. WAV export is mono signed 16-bit PCM, sample rate rounded from SDS period; loop metadata not exported. Device/sample mapping and actual SY85 support unverified. JUCE callback receives complete messages; partial callbacks not wired. Existing 100 ms timer and 256-message queue may limit throughput; test with hardware before relying on it. No JUCE SDK available in this build, so UI code is uncompiled; Linux portable tests only (14 C++ and 3 Python). Native audition remains pending. No disk-format claims added. No proprietary ROM included.


## V014.md

# v0.14 — explicit dry sample audition
Based on v0.13; interactive baseline v0.11 confirmed in conversation context. New owning Audition adapter copies completed SDS PCM, derives rate from period, and renders bounded polyphonic output. JUCE candidate integration adds explicit audition/hardware buttons and sample-offset MIDI rendering. Native mode replaces input audio and consumes host MIDI; hardware mode preserves previous passthrough. Root MIDI 60 is assumed; no loop, patch parameter mapping, external keyboard routing, or native effects. Audio callback uses try-lock (silence on contention); no claim of hard real-time safety or JUCE compilation. Closing editor or audio reconfiguration stops audition. Portable tests use synthetic SDS, not hardware. No hardware bank writes added. Next: Windows compile, actual SDS retrieval, waveform mapping and shared patch controls.


## V015.md

# v0.15 — shared voice audition parameters
Baseline: v0.14 archive (SHA256 in Evidence/v015). Native audition reads validated 239-byte normal voice frames without altering bytes. Cutoff offset 211 and level offset 148 drive generic low-pass and linear gain. Mapping is deliberately approximate, not measured Yamaha behavior. Existing sample selection/root assumption remains. Filter coefficients update under existing audition lock; audio callback may skip a block during contention. No automatic hardware writes added. No JUCE SDK or physical hardware test performed. Linux portable Release: 16 CTest and 3 Python tests passed. No new disk format claims. Next: verified waveform association and measured envelope mappings. Interactive source newer than consolidated baseline was not independently recovered in this run.


## V016.md

# v0.16 — raw waveform identity guard
Baseline: v0.15 (hash in Evidence/v016). The existing normal_voice.json table lists bank at bulk 0x95 and waveform at 0x96,0x97; the existing frame convention adds one byte (voice level 0x93 -> 148). Preserve the three raw bytes at frame offsets 150–152, without claiming decoded bank or number semantics. Native manual sample audition binds to the first available voice identity and stops if a subsequent voice has different waveform bytes. This prevents continued audition of a known mismatched sample; it does not verify the initial manual association. No automatic SDS address conversion. Portable test checks extraction and preservation during cutoff editing. 16 CTest and 3 Python tests passed. JUCE integration not compiled or hardware tested; guard runtime not independently tested. Existing audio locking remains. Newer interactive source not recovered in this run. No hardware writes, no new disk format claims.


## V017.md

# 0.17 — native audition safety
Baseline: actual v0.16 archive, SHA-256 in Evidence/v017. Interactive history reports no newer main branch beyond v0.11.
- Disable live parameter transmission when starting native audition; refuse enabling live editing in native mode. Explicit edit-buffer send remains available.
- Clear pending live edits on audition transitions; stop old audition before a new SDS request.
- Add immediate PCM panic, distinguish All Sound Off from All Notes Off, and recover from MIDI events dropped during audio try-lock contention by silencing voices on the next successful block.
- Update displayed version.
- Linux Release CORE_ONLY: 17/17 CTest, 3/3 Python tests. Panic test exercises looped polyphony, release and retrigger. JUCE integration, Windows and hardware not tested. Try-lock can still cause dropouts; panic deliberately sacrifices held notes rather than leaving stuck notes. No new Yamaha format claims or hardware writes.


## V018.md

# v0.18 — manual sample association lifetime

Resumed from v0.17 (SHA-256 in Evidence/v018). A sample request snapshots the current raw voice waveform identity. Native audition requires that same identity, even after stopping or changing voices. Cancellation clears the association. Retrieval without a voice can still export WAV but cannot start native voice audition. This is a manual association, not proof of Yamaha waveform-to-SDS address equivalence. No hardware commands added. Regression checks cover unchanged and changed waveform identity with valid checksums. Portable Release: 17 CTest suites and 3 Python tests passed. JUCE/Windows and hardware not tested. Interactive context identifies v0.11 as latest separate editor baseline; no newer source identified.


## V019.md

# 0.19
Based on v0.18. Yamaha MIDI Data Format appended table 1(7), PDF page 420: switch remote group 6, subgroup 0, EXIT parameter 25, on 64–127, off 0–63. Auto EXIT defaults on, only after a matching validated edit-buffer response within two seconds of explicit request. Disable if it affects navigation. Hardware test required. No automatic bank writes.

Windows: obtain ASIO SDK separately and run `powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk"`. Standalone Options > Audio/MIDI Settings: select ASIO and UMC driver, enable stereo input/output, start at 256 samples. Connect SY85 L/R to interface line inputs. Avoid simultaneous direct and software monitoring; start with low output level. JUCE standalone may default to muted input to avoid feedback; unmute only with safe routing. In Ableton select ASIO in Live, not the plugin. Existing stereo passthrough is used in hardware mode. SDK and Windows JUCE build not tested here; no SDK bundled. Portable tests only.


## V020.md

# v0.20
Preserves v0.19 ASIO configuration and incorporates the Windows compile fix in applyNativeVoice. Automatic EXIT is scheduled after validated voice reception, default 500 ms (100–2000 ms configurable), with release at least 100 ms after press. Manual Remote EXIT uses the same nonblocking timer. Diagnostics use monotonic millisecond timestamps. Port changes and explicit transfers cancel pending EXIT and release a pressed switch. Portable tests pass; JUCE Windows build and physical EXIT behavior require user validation. Timer resolution is approximately 100 ms.


## V021.md

# v0.21 — offline sample construction
Based on actual v0.20 archive, which already contains WAVE1 v0.1.10 integration and later audition changes. No GUI or hardware send changes. Adds `Wave/sds_encode.hpp`: universal MIDI SDS 16-bit mono no-loop header and packet construction, 21-bit period/length, 14-bit sample number, 7-bit sequence, offset-binary sample packing, XOR checksum, final packet padding. Caller must use a verified destination and explicit write authorization before any transmission; this release provides no transmission path for constructed samples. Regression uses synthetic 5201 samples, signed extremes, partial final packet, sequence wrap, range rejection and byte checks. Round trip is against our own receiver, not an independent hardware validation. Debug portable CMake build and 19 CTest tests passed on Linux. Windows/JUCE and hardware untested for this release. Factory ROM mapping and Yamaha-specific sample destination remain unknown. No proprietary ROM included.


## V022.md

# v0.22 — offline host voice recall
Based directly on v0.21. Processor retains exact validated normal voice SysEx independently of editor lifetime. Host state saves raw voice bytes and restores offline; editor polls revision, disables live edits and cancels pending EXIT on restore, deferring while SDS active. No automatic patch transmission. Empty state clears the snapshot; invalid state is ignored. Existing explicit Send remains the hardware path. No port identifiers or native sample data persisted. Portable validation test checks corruption, truncation and unknown-byte preservation. 20/20 Debug CTest passed; JUCE/Windows/Ableton and hardware behavior not tested. Host restore concurrent with an incoming voice or edit is not fully serialized; test host recall before relying on it. No proprietary ROM included.


## V023.md

# v0.23 — MIDI port ownership
Derived from v0.22 (input hash in Evidence/v023). Default Host MIDI mode leaves editor physical ports closed and passes non-SysEx host MIDI through in hardware audio mode. Direct SysEx mode enables explicit physical port selection and suppresses host MIDI output; it does not forward host notes to physical ports. Switching modes cancels transfers and closes editor ports. Native audition continues consuming host MIDI. No automatic patch transmission or permanent writes added. Routing mode is runtime-only, not saved in projects. Standalone defaults to Host mode too; select Direct for SysEx. Ableton may not expose VST3 MIDI output; use a separate Ableton MIDI track routed to hardware for notes if needed. Direct mode requires exclusive access or a multi-client driver; simultaneous host sequencing and direct SysEx on a single exclusive port is not solved. Existing portable regression suite passed; JUCE/Windows/Ableton/hardware not tested. Test mode switching, port release, note routing and explicit voice receive/send on Windows before relying on this build. Avoid switching during held notes.


## V024.md

# 0.24 — standalone managed MIDI prototype
Based on 0.23 archive. Standalone default uses wrapper MIDI buffers for incoming SysEx and queued outgoing SysEx; VST3 host mode still filters SysEx. Direct mode retained. Incoming SysEx is consumed rather than echoed. No permanent writes added.

Requires a running audio callback and a JUCE standalone wrapper that forwards processor MIDI output to the selected default MIDI output. This wrapper behavior has not been verified against the user's JUCE checkout. Device availability is not detected in managed mode; logs indicate requests, not confirmed physical transmission. Queue uses bounded event counts and try-lock on audio thread; contention can drop input, and allocations remain possible. Not production real-time safe. Avoid changing mode or closing editor during SDS or remote EXIT. Test with MIDI feedback disabled.

Portable regression suite: 20/20 passed (CORE_ONLY); does not compile Plugin.cpp or exercise JUCE routing. Windows build and hardware test required. Select input/output in standalone Audio/MIDI Settings, receive current voice, change cutoff with live editing enabled, explicitly send edit buffer. If no response, use direct mode after releasing wrapper ports.


## V025.md

# 0.25 — hybrid MIDI routing prototype
Based directly on v0.24. VST3 only: optional Hybrid mode keeps ordinary host MIDI passthrough in hardware mode while opening direct editor SysEx ports. Standalone retains JUCE-managed and direct modes. Native audition continues consuming host notes. No host notes are sent to direct ports; Ableton remains responsible for all hardware sequencing. No new hardware write commands. Routing mode is not persisted; default remains host/managed. Direct ports remain editor-owned and close when editor closes.

Requires multi-client driver or an external MIDI router with distinct virtual endpoints. Do not select the same physical port if the driver cannot share it. Disable MIDI feedback and stop playback/transfers before changing routing. Long SysEx transfers can delay notes on a shared DIN link. Existing standalone wrapper output and queue limitations from V024 remain.

Test: configure Ableton hardware MIDI tracks normally; select Hybrid in plugin, open UMC404HD input/output, request voice while another track plays a different synth. Verify both notes and patch reception, then explicitly test cutoff and edit-buffer send. Repeat opening order if port opening fails. No permanent writes. If ports cannot be shared, use a separate router or interface; this version does not implement a router.

Portable Release build: cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release; cmake --build build-core --config Release; ctest --test-dir build-core -C Release --output-on-failure. 21/21 passed. New compile-time routing policy test; restored assertions in four existing Release test targets. No JUCE/Windows compilation or physical MIDI test performed.


## V026.md

Diagnostic release based on user-loaded v0.25. Physical MIDI enumeration/opening disabled inside VST3 to isolate reported crash on port selection. Standalone direct mode retained with exception and null handling; native driver faults cannot be caught reliably. Existing stereo hardware audio passthrough was already present in v0.25; test External Instrument -> SY85 Studio in Host mode. No VST SysEx in this diagnostic release. No permanent writes added. Portable tests only; Windows/JUCE and hardware not verified. Crash dump needed before re-enabling hybrid. 


## V027.md

Based on v0.26, user verified single-track playback. Experimental external SysEx helper isolates physical MIDI driver access from Live. Host mode remains default. No direct VST physical port access. Existing audio path unchanged. Only one bridge editor at a time; local trusted machine only, unauthenticated UDP, no delivery guarantee, max frame 4096 bytes. Not intended for bulk bank transfers. No automatic permanent writes. Bridge requires separately accessible MIDI ports (multi-client driver or virtual router/separate interface); does not solve exclusive ownership. Windows/JUCE build and real MIDI/IPC untested. Crash cause remains unknown.

Windows: install Python dependencies `py -m pip install mido python-rtmidi`. Run `py Bridge/bridge.py --list`, then `py Bridge/bridge.py --input "exact input name" --output "exact output name"`. Keep helper running. In Live use verified External Instrument -> SY85 Studio arrangement. Select External SysEx bridge (experimental), open MIDI diagnostics and wait for connected. Test Receive Current Voice with live editing off. Stop helper with Ctrl+C. If ports fail, do not disable Ableton routing; use a separate port or router. Do not use on untrusted local systems. Portable tests: `cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release`, `cmake --build build-core --config Release`, `ctest --test-dir build-core -C Release --output-on-failure`. Python tests: from Bridge run `py -m unittest test_bridge`.


## V028.md

# v0.28 - compiled isolated MIDI bridge
**Baseline:** v0.27, recovered from the saved archive (SHA-256 in Evidence/v028). User confirmed v0.27 Windows x64 JUCE build (22/22 CTest), single-track External Instrument -> SY85 Studio playback, and Python SysEx bridge operation with Live still owning the UMC404HD. v0.28 retains plugin manufacturer/product codes, existing audio callback and bus configuration, standalone routing, Python fallback and raw voice data. No factory waveforms or permanent writes added.

## Build and run on Windows
1. Close Live before replacing the installed VST3. Stop the old Python bridge with Ctrl+C. If replacing an existing compiled helper, use Bridge settings and close its window first.
2. Extract the archive to your existing source directory, overwriting source files. The fixed CMake BUNDLE_ID replaces the earlier manual edit.
3. From the development directory, run the existing PowerShell build command (no Python, pip, or virtual MIDI driver required for the native bridge):
   `powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk"`
   The script builds and tests the VST3, standalone and GUI helper, then deploys the helper to %LOCALAPPDATA%\SY85Studio\SY85Bridge.exe. Install the VST3 as usual (or use -Install with the appropriate rights). Build.ps1 checks helper copy failures, including a running executable.
4. Use the verified single MIDI track: External Instrument (UMC404HD MIDI output, channel used by SY85, stereo audio input pair) followed by SY85 Studio. With the plug-in in Hardware mode, confirm playback first.
5. Select **External SysEx bridge** in the plug-in. After about a second with no heartbeat reply, the editor launches the compiled helper. At first launch, the separate small window offers input and output selection. If exactly one UMC404HD port of each type is visible, they are suggested; confirm the names and click **Connect**. This only opens the ports; no synth patch is transmitted automatically. Use **Hide** to dismiss the helper UI without closing it. **Bridge settings** in the editor reopens it. Closing the helper window quits the helper.
6. The plug-in shows "SysEx bridge connected" when a heartbeat arrives; this confirms IPC availability, not a successful synth reply. Click **Receive Current Voice**, check the name and optionally enable live editing and change cutoff. Check playback remains audible in Live. Explicitly click Send to Edit Buffer only if intended.
7. Save the Live project with bridge mode selected, close/reopen Live and open the editor. Verify the saved patch is restored offline, the mode reconnects, and hardware has not been updated automatically. The helper remembers MIDI port IDs AND names after a successful connection; changed IDs/names require confirmation. If the helper is no longer running it is started once on editor opening/refresh. If its ports cannot open, use Bridge settings to diagnose and reconnect.
8. For a second plug-in instance, expect both tracks still to play, but only one active editor can own the bridge. Switch the first instance to Host mode or close its editor, then click Refresh MIDI in the second. This is deliberate single-editor arbitration, not simultaneous editing.

## Safety and limitations
- Compiled helper is a separate JUCE GUI process, so a driver crash in it should not directly crash Live. The original v0.25 in-process crash cause is still unknown. The JUCE native MIDI backend may differ from the working Python backend; Windows compilation and hardware tests are required.
- Local IPv4 UDP retains the v0.27 protocol (ports 45885/45886), one owner at a time. It is unauthenticated and best-effort on a trusted machine. The native helper and v0.28 sender reject any commands outside the existing known request, validated voice edit-buffer bulk, mapped voice parameters, remote EXIT, and SDS download request/ack/retry/cancel. No permanent destination, SDS upload, or arbitrary SysEx transmit path through the native helper. The legacy Python helper is unchanged and is not an authorization boundary.
- The editor clears live-edit intent and transfer state following a detected heartbeat loss. It does not retry stale edits; if the bridge process has exited, Refresh MIDI/Bridge settings restarts it. No endless process restart loop. Opening the editor triggers connection; closed editor does not hold a bridge lease or perform transfers. The helper can stay open independently.
- Host project-state envelope (8 bytes plus optional original 239-byte voice) is only used while bridge mode is selected; prior raw state is still accepted by v0.28. Older plug-ins cannot read the new bridge-mode state: keep a backup project or export the SYX before rolling back. Host-only state remains byte-compatible. No port configuration credentials or send commands in project state.
- Host notes/audio callback identical to v0.27. This release does not implement new Ableton parameter automation, performance/multi editing, a full librarian, or multi-synth bridge routing. The bridge remains a single SY85 hardware connection. No change to SY55 work.
- If you need to return to the proven Python bridge, close the compiled helper first. Run the exact v0.27 Python command from V027.md with your working port names, then select bridge mode. The new editor sees the same heartbeat and does not launch the compiled helper while the Python one responds.

## Evidence and reproducibility
- `python3 Tests/run_portable.py` builds all 24 C++20 portable tests with GCC (optimized, assertions enabled); this is an alternative to CMake CORE_ONLY in environments without CMake.
- `cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release`; `cmake --build build-core --config Release`; `ctest --test-dir build-core -C Release --output-on-failure`.
- New tests exercise allowed command families, checksum/unknown-address rejection, edit-buffer-only destinations, legacy and bridge project round trips and rejection of corrupt/truncated state.
- Python fallback tests: `cd Bridge`; `python -m unittest test_bridge`.
- Windows/JUCE/CMake, native GUI helper execution, automatic launch, reconnect and real hardware MIDI are **not tested in this environment**. See Evidence/v028 for portable results.


## V029.md

# v0.29 — Live automation + new instrument panel

Baseline: v0.28 source archive (SHA-256 in Evidence/v029). User verified Windows build, native isolated bridge, voice receive, live editing, single-track playback, project recall to a different hardware patch, and explicit edit-buffer send. The plugin ID, audio buses, processBlock, voice encoding, native helper, and v0.28 state envelope are unchanged.

## Build / install

1. Back up the tested v0.28 source and Live project. In v0.28, open Bridge settings, then close the helper window to quit. Close Live before replacing the plugin.
2. Extract this ZIP over the source directory.
3. From PowerShell in C:\Development\SY85Studio, run:
   `powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk"`
4. Copy the freshly built VST3 to the Common Files VST3 directory (or use -Install). Reopen Live. Confirm the panel says **0.29**. Rescan if necessary.

## Automation acceptance test

Keep the verified External Instrument -> SY85 Studio arrangement in a single MIDI track. Select External SysEx bridge. The same compiled helper ports should reconnect. Confirm ordinary playback and receive a voice before recording anything.

1. **Receive Current Voice** (or send the already recalled patch explicitly with **Send to Edit Buffer**). Check the displayed name. Receiving or sending a patch disarms automation; this is deliberate.
2. Check **Live edit / automation**. This arms hardware editing only for subsequent changes. The status shows Armed and the number of parameter messages queued to the helper. This is not a hardware acknowledgement. If arming is refused, explicitly receive the edit buffer or send the intended voice again. If you made changes offline and want those settings on the synth, send the edit buffer *before* arming.
3. Play a clip. Move Filter cutoff and Resonance and listen for changes. Open the device's Configure control in Live and move the rotary controls to expose them as automatable parameters. Exit Configure. In Arrangement automation lanes, select Filter cutoff and draw a gentle curve; enable automation playback. Confirm both the knob and audible hardware response follow the curve.
4. Repeat with another parameter, e.g. LFO speed, and with two lanes together. Record a manual knob gesture using Live's automation recording. Do not record automation while receiving/importing an entire voice, because those operations synchronise all mapped VST parameter values with the host.
5. Close the editor window and play the clip. Armed automation should continue from the plug-in instance. Reopen the window and verify the displayed values follow the current envelope. **Disarm before changing hardware voices, bypassing the device, rendering/exporting offline or relinquishing bridge ownership.** While armed, closing the window does not disarm; this is necessary for unattended automation.
6. Disarm and replay. Offline parameter values and the patch snapshot still update, but hardware receives no automated parameter commands. Re-arm does not replay changes made while disarmed. Explicitly send the intended patch first if matching all current offline values is required.
7. Save the project, close Live, select a different voice on the SY85, then reopen the project. Verify the editor restores the saved voice and remains disarmed. The hardware must keep its different voice until you explicitly send. Live automation envelopes may change the offline snapshot on playback but never arm the hardware automatically.
8. Optional: while armed, stop the helper using Bridge settings. After heartbeat timeout the editor should disarm, clear pending edits, and require receive/send before arming again. Restart/refresh; no old parameter edits should replay. A second instance should remain unable to take the bridge while the first is armed, even with its editor closed. Disarm and close the first editor, or switch it to Host MIDI, then Refresh MIDI in the second.

## Implementation details

- 65 existing mapped voice parameters exposed as integer JUCE AudioParameterInt objects. Stable IDs use the Yamaha parameter number (sy85.vc.<number>). Known field ranges retained; no new mapping assumptions, no copying factory ROM.
- UI gestures notify the VST host. Host values are observed from a processor-owned worker, not from processBlock. Changes merge into the exact original voice snapshot, update its checksum and preserve unmapped and untouched out-of-range bytes. Changed parameter values coalesce, with at most 3 commands per 25ms tick (~120 x 11-byte messages per second maximum before other MIDI traffic; not sample-accurate). Actual transfer timing depends on Live, scheduling, USB/MIDI and the synth. Multiple simultaneous lanes may be reduced to their most recent values.
- The bridge socket and cross-process lease now live on a dedicated processor worker. It uses the same v0.28 UDP protocol and unchanged external helper; no physical device access within Live. Explicit editor commands are queued in order; loss of heartbeat invalidates arming and discards pending work. No automatic launch loops. Hardware inbound parameter updates while armed are ignored to prevent echo feedback; when disarmed they update the offline voice. Only explicit edit-buffer send or receipt establishes the hardware context; UDP success is not synth acknowledgement. Arming is runtime-only, not stored in projects. No store/bank writes or automatic patch transfer.
- Host automation is supported for the external bridge path only in this release. Standalone retains the previous behavior for physical editing; host parameter changes are reflected in the snapshot. Native audition retains the existing approximate behavior. Effects controls edit known hardware parameter bytes, not native effects.
- Visual design: original navy/copper instrument panel, rotary knobs with arc indicators and precise values, selected parameter highlighting, warm green LCD, compact navigation, collapsible sample tools and diagnostic panel. No Yamaha artwork copied. This is the initial visual pass, not a fully rendered/verified Windows design.

## Validation and limitations

New portable tests cover unique parameter IDs and offsets, checksum validity, preservation of unknown and untouched out-of-range bytes, inactive edits, no replay at arming, latest-value coalescing, bounded fair batch delivery, echo suppression in the model, replacement/reset clearing queued work and invalid snapshot rejection. Existing 24 portable tests remain; run all via `python3 Tests/run_portable.py`, or via CMake CORE_ONLY. Python fallback frame tests retained.

Portable C++ tests: 25/25 passed. Python tests: 2/2 passed. Audio callback compared byte-for-byte with v0.28. Arithmetic layout check at 1000x730, 1200x790, 1800x1100 including sample and diagnostic visibility states; native visual rendering not performed. This environment does not have CMake or JUCE/Windows, and the new worker/host/GUI integration still requires the Windows build and physical acceptance test. Keep v0.28 as fallback until tested.

The JUCE integer parameter constructor and graphics API were checked against public JUCE documentation:
- https://docs.juce.com/master/classjuce_1_1AudioParameterInt.html
- https://docs.juce.com/master/classjuce_1_1Graphics.html
- https://docs.juce.com/master/classjuce_1_1Point.html


## V03.md

# 0.3 receive/capture milestone
Copy Source/Plugin.cpp, Source/Codec.h, Tests/CoreTests.cpp and CMakeLists.txt over your existing source tree after backing it up. Rebuild Release x64. No JUCE GUI build was executed in this environment. Core C++ tests passed, including 2,280 voice/performance records from eight local archive files. No proprietary fixtures included.
Select UMC404HD input/output. Trigger a voice or performance dump on the synth. Expect name, checksum and length status plus raw hex. Save received SYX saves the latest valid voice/performance frame byte-for-byte; clear log does not clear the capture. No outgoing MIDI is sent. Request and edit-buffer write commands are deferred until destination/protocol verified.


## V030.md

# SY85 Studio v0.30 — Hardware-first workflow

**Baseline:** the actual v0.29 source ZIP (SHA-256 in Evidence/v030/input-sha256.txt), which descends from the user-tested v0.28. The VST3 identifier, audio buses, existing 65 automation IDs, byte mapping and processBlock are unchanged. Native audition remains opt-in, and hardware audio passthrough is the startup/recall default.

## Everyday workflow (Ableton Live)

Open the SY85 Studio device on your established single track with External Instrument. Ableton remains responsible for the notes, MIDI channel and hardware audio return. The VST does not attempt to open physical MIDI ports itself. VST3 event buses do not expose Live's External Instrument port-selection values to this plug-in. The separate compiled SysEx helper therefore uses the previously confirmed pair in %LOCALAPPDATA%\SY85Studio\bridge-ports.txt and launches automatically when the editor is opened in automatic MIDI mode. The helper window stays hidden if the saved pair connects. If there is no saved pair, or the device is missing or ambiguous, the helper shows its one-time setup window; choose and confirm the correct ports. An exact match on ID and full name wins; if the ID changed, reconnect only if the full saved name is unique. No automatic port selection by ID alone.

The default normal view has no Bridge settings, Refresh MIDI, port selectors, routing selector or Live edit switch. The connection label indicates connecting/connected/liveness. The native sample audition is still accessible through Sample tools. Hardware mode is shown by default.

1. Open the editor, wait for Connected, and click **Receive Current Voice**.
2. Verify the hardware voice name and move a knob. Once the explicit current-edit-buffer response has validated, live editing and VST automation are enabled automatically. Subsequent parameter changes are transmitted; no separate arming action is necessary.
3. After importing a patch or reopening a saved Ableton set, click **Send to Edit Buffer** if you want that patch on the instrument. A successfully queued explicit send synchronises live editing for subsequent changes. Transport queue success is not an instrument acknowledgement. Alternatively, Receive Current Voice uses the hardware's current patch.
4. If switching patches at the synth manually, receive the new voice before editing it. When rendering offline, switching hardware destinations or managing multiple instances, open MIDI diagnostics and select **Ableton MIDI / offline** first. Returning to automatic MIDI mode requires Receive or Send again. A recalled patch does not automatically send or arm.
5. MIDI diagnostics contains the recovery controls: **MIDI setup** shows the helper; **Reconnect MIDI** retries the connection (or rescans direct MIDI devices in standalone). They are not used during normal editing. A bridge client waiting for another instance retries its lease periodically. The helper may be started once after connection loss; stale commands are discarded. Only one VST client may own the bridge at a time. An editor that has never been opened does not automatically claim it. Once synced, automation continues even with the editor closed. A new unsynced editor releases its bridge lease on closing.

Standalone defaults to JUCE's own Audio/MIDI Settings routing; legacy direct port mode remains available in MIDI diagnostics. In standalone, live UI edits likewise require explicit receive or send (host automation TX is a VST bridge feature). Returning from native sample audition, SDS, disconnection, direct MIDI port selection changes, recall, import or routing changes invalidates live context. No automatic patch download, permanent write or store command. Older nonempty host-only projects preserve their explicit offline preference; an empty legacy state uses the new default.

As in v0.29, received parameter messages while VST automation is active are ignored to avoid echo feedback; receiving a full current voice is the supported way to synchronise a new hardware patch. Offline rendering should be done in offline MIDI routing mode; there is no new automatic offline-export detection. Physical note/audio routing via External Instrument is unchanged.

## Build

Close the old helper (v0.29 Bridge settings opens it; close its window to quit) and close Live. Back up v0.28/v0.29 and extract the ZIP over C:\Development\SY85Studio. From an elevated PowerShell if installing into Common Files:

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

Confirm v0.30 in Live and run the everyday workflow steps above. Verify the known single-track arrangement before testing automation. The old saved port file is not replaced by installation.

## Tests

- 26/26 portable C++ targets with `python3 Tests/run_portable.py`; CMake CORE_ONLY also registers the new automatic_connection test. Covers default routing, host note routing, no direct VST physical MIDI, explicit live editing gate, exact/unique saved device matching and ambiguous/missing rejection.
- 2/2 Python fallback bridge frame tests.
- Compared processBlock byte-for-byte with v0.29; source regression checks for the default hardware engine and only two explicit synchronisation entry points.
- No Windows/JUCE toolchain in this environment. The GUI, native helper build, actual default handshake, Ableton automation and physical MIDI/audio acceptance still require local Windows testing. The original v0.28 user-tested build remains the fallback.



## V031.md

# SY85 Studio v0.31 — compact hardware editor and automatic upgrades

Baseline: verified v0.30 source archive. The user confirmed the v0.30 Windows build, connection and hardware editing workflow. See Evidence/v031/input-sha256.txt. No parallel fork; v0.30 is the rollback version.

## Changes

- Compact initial editor (1120 x 438 logical pixels instead of 1200 x 790), using the existing dark panel theme. Rotary controls have an explicit compact layout with numeric value immediately underneath the knob.
- All 11 editing categories remain available as single-click tabs, without an additional page selector or previous/next controls. Short pages use centered, consistently sized cards.
- Hardware mode is a visible green status label rather than a disabled button. Native audition has an amber mode label and an explicit Return to hardware button.
- Receive Current Voice, Send to Edit Buffer, Import SYX, Save patch SYX and Restore selected remain available. Sample tools remain separately expandable.
- MIDI diagnostics expands the window to reveal the original routing menu, recovery/port selection, automatic EXIT delay, Remote EXIT, selected-parameter slider and message log. Auto EXIT after receive retains its original default and behavior.
- The window's minimum height tracks optional panels, so the rotary row does not need to shrink to make room for diagnostics/sample tools. Window resizing still depends on the host.
- Existing bridge deployment blocker is addressed: the updater checks hashes, stages and verifies the new helper, stops only running SY85Bridge processes whose path matches the installed executable, and replaces the installed helper. Identical builds are a no-op. An old executable backup is retained until verification succeeds. The saved MIDI port configuration is never deleted or rewritten. The script refuses to update/install while a matching Ableton Live or SY85 Studio Standalone process is running and does not close the DAW. It prefers normal helper shutdown and uses a bounded forced stop if required (e.g. invisible helper window).

## Build and install

Save your Ableton project and close Live and the standalone editor. The existing bridge may remain running.
Back up v0.30, extract this archive into the original project directory and run from PowerShell (elevated if installing the VST3 in Common Files):

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

If the helper was locked by its own running process, the script should now stop it automatically. The new helper starts automatically when the editor needs it. If permissions prevent stopping or replacing the helper, the script reports the deployment error rather than attempting to terminate another process.

## Acceptance checklist

1. Build and run CTest (27 portable C++ targets plus a Windows-only PowerShell deployment test if PowerShell is found).
2. Reopen the verified single-track Ableton External Instrument + SY85 Studio project. Check the version header 0.31 and Hardware Mode label. Observe the remembered SysEx ports reconnect.
3. Receive Current Voice, adjust cutoff/resonance and confirm sound changes on the hardware. Verify MIDI notes and audio return. Reopen the same project and verify that its saved patch restores without a hardware write until explicitly sent.
4. Select every editing tab and check label clarity, knob values, selection and Restore selected. Open/close Sample tools and MIDI diagnostics to test host resizing. Check the EXIT settings in the diagnostic panel.
5. Verify normal hardware audio, native audition only when explicitly requested, and Return to hardware. Existing native SDS limitations still apply.
6. Close the DAW leaving the helper running, then build/install a changed executable. Verify the bridge upgrade finishes and the old MIDI selection is retained. Rebuild identical artifacts to confirm no unnecessary shutdown.

## Validation

27/27 portable C++ tests passed (including the new EditorLayout tests), and 2/2 Python bridge tests passed. The new Windows-only deployment test uses a temporary folder to validate first installation, idempotence, update, configuration preservation and missing-source rejection without touching the real installed helper. It does not exercise live process termination.

The entire processor implementation, audio callback, automation state, bridge transport, voice mapping and editing protocol are unchanged from the verified v0.30 baseline. No new automatic SysEx patch requests or permanent writes. No new wave/ROM data.

Windows/JUCE build, native GUI rendering, host resizing and PowerShell deployment/process shutdown still require a real Windows acceptance test. The portable layout checks are arithmetic source tests, not screenshots or native renders.


## V032.md

# SY85 Studio v0.32 — interactive multi-stage envelopes

Baseline: actual v0.31 release (user screenshot showing Connected | Live editing and approval of the compact visual design). Source provenance and regression checks in Evidence/v032. v0.30 is the previously verified hardware rollback. Retains v0.31's compact starting window and automatic bridge deployment.

## Using graphical envelopes

- **Filter** starts compact, as before. Choose **Show EG graph** to reveal the interactive filter envelope. The Filter levels and Release lvl tabs open the same complete graph automatically.
- **Amp EG** opens the amplitude envelope automatically, including R1–R4, RR and L2/L3. Fixed start/end and peak levels are not editable.
- **Pitch EG** opens the pitch envelope automatically. All four rates and all five level values are editable. **Pitch levels / Pitch rates** switches the rotary bank for precise editing.
- Drag a filled envelope level node vertically. Drag a labelled rate box horizontally; left increases the raw rate, right decreases it. Click a handle to select its parameter for Restore selected or diagnostics. The existing rotary controls and numeric value inputs remain available.
- **Hide EG graph** returns to the compact rotary layout. Diagnostic and sample tools remain expandable.

Levels and rates show stored raw values, not inferred time in seconds, frequencies, or pitch in semitones. Graph spacing is deliberately schematic (monotonic bounded relative spacing, not the measured rate law). The Yamaha envelope stage structure is based on the SY85 Owner's Manual 2 (pp.60–61, 71 and 74–75, https://uk.yamaha.com/files/download/other_assets/4/317144/SY85E2.pdf).

The amplitude graph shows the attack-mode shape and a dashed hold alternative; the attack/hold bit and hold-time law are not decoded. Its release branch illustrates a key-off from L3, while real release starts at the instantaneous level when the key is released. Pitch shape shows one envelope cycle, not decoded loop/range/scaling. Filter shows its envelope settings, not whether the current synth is in EG or LFO control mode. These are hardware editing visualisations, not native audio emulations.

## MIDI and automation safety

The existing 65 host parameter IDs, order, ranges and offsets are retained. Five new parameters are appended for Pitch level 0–3 and Pitch release level (IDs 96–100, raw values 1–127). The bundled normal_voice.json from the Yamaha MIDI Data Format table p.415 specifies these ranges and bulk bytes 106–110; frame offsets are 161–165. The lower bound is validated in the codec, automation session, host parameters and bridge allowlist. Untouched raw values outside mapped ranges (including a stored pitch level of zero) are preserved in the patch; merely displaying, recalling or viewing the graph never writes a parameter.

Each graph drag edits only the selected parameter through the same processor host-gesture and snapshot-update path as the rotary control, and updates the rotary/graph values together. Existing bounded bridge transmission applies. Graph dragging is disabled without a voice or during an active sample transfer. Patch replacement, import, receive/send and routing changes cancel outstanding graphical gestures. Incoming project recall/import remains offline until explicit Receive or Send to Edit Buffer establishes hardware context. No permanent writes or store/bank commands added; no native DSP/ROM changes.

## Install and accept

Close Live and the standalone editor; leave the native helper running if desired (v0.31 updater stops the installed helper when replacement is needed). Back up the tested project, extract into C:\Development\SY85Studio and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

1. Reopen your established Ableton single-track External Instrument + SY85 Studio workflow. Confirm version 0.32, Hardware Mode, connection, note playback and audio return.
2. Receive a hardware voice. Open the filter graph, drag a rate and a level, verify rotary values follow. Listen and compare with the synth's actual parameter display. On the SY85, ensure filter control is EG for an audible filter EG test.
3. Open Amp EG and test L2/L3 and the rates using a sustained note; compare attack/hold behavior on the synth.
4. Open Pitch EG and test one new pitch level (e.g. L1), then restore it. Verify the correct hardware parameter changes. Switch Pitch levels/Pitch rates and test numeric editing. The five newly mapped pitch-level messages are not yet hardware-verified.
5. Use Ableton Configure/automation to expose a mapped rate and a new pitch level. Record a graph gesture; play back and check the displayed graph and synth. Do not record entire voice receipt/import.
6. Save, close, change the hardware voice, reopen. Confirm no unsolicited hardware patch transmission; use explicit Send to Edit Buffer if needed.
7. Open and close graphs, sample tools and diagnostic panels. Verify host resizing and legibility at your Windows DPI. Hardware mode and default compact Filter page retained.

## Test evidence

28/28 portable C++ tests passed, including new EnvelopeGraphTests with all 29 editable envelope values; 2/2 Python fallback bridge tests passed. Layout regression tests include envelope expansion with diagnostic and sample panels. Existing Windows-only deployment test remains registered.

No local JUCE/Windows build, graphical rendering or physical hardware test was performed. The new interactive controls, pitch-level SysEx and Ableton automation require the Windows acceptance test. The graph is not a calibrated time-domain display.


## V033.md

# SY85 Studio 0.33 — factory waveform browser

Direct continuation of the user-tested v0.32 source. No changes to the single-track Ableton routing, automatic bridge connection, host parameter IDs, hardware audio return, ASIO, envelope graph or permanent-write restrictions.

## Use

- Receive Current Voice; click **Waveforms** next to the voice display.
- Search by factory name, displayed number (001–244) or category. Choose a result.
- **Stage waveform** changes the locally held complete voice only. The displayed current wave is updated, native sample audition is stopped, and live hardware automation is disarmed. Nothing is sent by browsing, selecting or staging.
- **Send to Edit Buffer** explicitly applies the whole staged voice and restores the normal live-edit context. This is not a Store command. You can play and check the new waveform using your established hardware audio return. Receive Current Voice again to confirm.
- Stage is disabled during a pending voice request or sample transfer, for out-of-range voice wave numbers, and for non-preset banks. Preset bank raw number 0 can be changed to a documented number, but no invented name is shown for it. Card and internal/user waveform catalogues remain read-only. Reverse and all other packed flags are preserved.
- Saving SYX or the Live project preserves the locally staged waveform; project recall still makes no unsolicited hardware transmission. To revert an unsent selection, Receive Current Voice again, or reselect the previous waveform.

The browser contains only names, numbers and category labels, not PCM samples or ROM images. Waveform numbering is distinct from the physical ROM order and SDS sample addressing. This is hardware editing, not native factory wave playback.

## Evidence and limitations

See Evidence/v033/waveform-mapping.txt. The actual 239-byte hardware capture and the separate 240-byte factory library show waveform bank/flags at offset 151, MS7 at 152, LS7 at 153. The old conservative native sample association used 150–152, which missed the low 7 bits. The association now uses 151–153; only the identity extraction is changed. Existing individually mapped parameters are not modified. The factory-format 240-byte voices are **evidence only**; the editor still accepts only its verified 239-byte normal-voice format for changes. No new parameter-change messages or automation IDs for packed waveform fields.

The waveform edit touches only offsets 152 and 153 and the checksum. Full edit-buffer send uses the pre-existing explicit transport and address (127,0). Only preset bank code 0 is enabled; this does not establish the numeric meanings of other bank codes. No hardware acceptance of the new feature yet.

## Install and check

Close Ableton and the standalone editor. Back up your working v0.32 source and extract the archive over the existing development folder. In an elevated PowerShell, run:

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

1. Open the established single-track Live set and confirm the v0.33 header, connected status, notes, and hardware audio.
2. Receive a normal preset voice. Open Waveforms; compare its displayed number/name with the SY85's Voice Edit Wave screen.
3. Search Piano; select P001 and stage it. Confirm the synth has not changed before pressing Send to Edit Buffer. Then send and play.
4. Repeat using P128 Pad 2 and P244 Sin to check the high byte. Compare the physical display and receive the voice again.
5. Confirm normal cutoff edits work after Send/Receive. Save a Live project with a staged wave and verify no unsolicited patch transmission upon reopening.
6. Test opening and closing the browser alongside graph and diagnostic panels. If any mapped waveform differs, save the received SYX and report its panel name/number; do not store it permanently.

Portable tests can be reproduced with `python Tests/run_portable.py`, plus `python Bridge/test_bridge.py`. On Windows, Build.ps1 runs the registered CTest targets including the Windows-only helper deployment test. A Windows JUCE build, graphical UI and hardware verification remain necessary.


## V034.md

# SY85 Studio v0.34 — patch librarian

Direct continuation of the user-tested v0.33 (user confirmed everything seemed to be working well). Core audio/MIDI processing, bridge allowlist, host parameter IDs/automation, project-state format, waveform selector and existing edit-buffer transmitter are unchanged.

## Librarian workflow

1. Open **Librarian** at the top of the editor. It uses the same instrument-panel styling and collapses the large envelope/waveform panels to make space.
2. **Import bank SYX** opens a local .syx file and creates a bank named after the file. No MIDI is sent, and bulk import does not automatically replace the voice currently in the editor. The original top-level **Import SYX** retains single-voice import behaviour (one validated 239-byte voice is staged locally); multi-frame files open as librarian banks without staging. Search name, bank, type, source address, waveform, or status; the bank selector can show all banks or one bank.
3. **New bank** creates a named local bank. The destination drop-down controls **Add current voice** and **Copy to bank**. Receive Current Voice first to capture a hardware voice; Add current voice captures the current editor snapshot including any local edits. Copies and captures preserve the exact frame bytes. Remove from library removes only the selected entry from the in-memory collection. It does not delete the original .syx on disk or touch the synth.
4. Select an **Editable** patch and click **Stage selected**. This updates the editor/project snapshot, disarms live editing and stops native audition. The action never transmits a patch. Click the established **Send to Edit Buffer** to audition on the SY85; this is explicitly addressed to the edit buffer and not a STORE operation. Receive Current Voice to establish the normal live-edit context again if needed. Staging is disabled during a sample/voice transfer or automatic EXIT.
5. **Export patch** saves the original selected raw frame. **Export bank** saves all original frames in the displayed bank, in stored order. Raw exports retain their original source addresses and are archival files, NOT commands to send directly to the synth. No bulk-send or permanent-memory-write button exists.
6. **Save library** writes a versioned local .sy85lib collection including every bank name and original frame. **Open library** merges saved banks (duplicate names receive a numeric suffix) rather than replacing unsaved banks. You can save a collection, remove/close an instance, and reopen the collection from either the VST3 or standalone. The collection lives in the processor while the instance exists, but is not embedded in the Ableton project. Save it explicitly before closing; the project's currently staged voice is recalled exactly as in v0.33.

## Compatibility and safety

- Only verified normal voice frames (239 bytes, LM 0065VC, validated count/checksum and bulk-dump device byte) are editable/stageable.
- Factory library normal voices are 240 bytes. Comparison with the user's SP Makro edit-buffer capture revealed differences at multiple offsets, not a simple extra zero at the end. They remain searchable archive-only; **no conversion or byte stripping**. To capture an editable factory voice, select it on your physical SY85, Receive Current Voice, then Add current voice. No assumptions that original addresses match your current physical bank contents.
- Performance, drum, multi and other supported Yamaha LM 0065 dump frames are catalogued/archived, not editable in this milestone. Checksum or length exceptions on structurally valid dump frames are archived unchanged and labelled archive-only. Malformed, truncated or foreign frames reject the entire import; no partial bank or silent drop. Limits: 128 banks, 8192 frames, 16 MiB raw payload per collection.
- Factory waveform metadata uses the existing confirmed preset waveform identity. It is not native PCM or SDS sample identification.
- No factory patch files, ROM, PCM or additional proprietary assets included in the release.

## Installation

Close Ableton and the standalone application. Back up v0.33, extract over C:\Development\SY85Studio, then run in elevated PowerShell:

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

### Hardware acceptance
1. Open the established Live set, check 0.34 header, notes/audio/automatic connection.
2. Receive Current Voice (wait for automatic EXIT), open Librarian, choose My voices destination and Add current voice. Select a different voice on the synth; Receive and add again.
3. In the librarian search for the first patch, select it and Stage selected. Confirm synth does not change at this point. Click Send to Edit Buffer and play; receive again and compare. Check cutoff/envelopes and waveform selector still behave as before.
4. Import the SYNTH_ALL .syx from your own factory ZIP (extract the .syx first). Verify 385 results when the bank is selected and the search box is empty. Factory voice rows must show Archive only, Stage disabled. Search for SP Makro and export the selected raw patch.
5. Save library to a new .sy85lib file. Open it after restarting or in a new plug-in instance; verify banks and voices. Open your Live project with the staged voice; it must not transmit automatically.
6. Use the established build tests. Windows/JUCE layout, actual Ableton automation, hardware audition and bridge deployment need validation on your machine.

## Verification
30/30 portable C++ test targets passed and 2/2 Python bridge tests passed. Both user-supplied factory SYX dumps were imported and round-tripped through collection serialization/export byte-for-byte, without including those files in the delivered ZIP. SYNTH_ALL: 385 frames, 0 editable, 0 checksum/count exceptions. ALL: 398 frames, 0 editable, 1 checksum/count exception (archived, not sent). No Windows/JUCE compilation or hardware test performed in this environment.


## V035.md

# SY85 Studio 0.35 - Performance editor (hardware format acceptance required)

Direct continuation of the user-verified v0.34 librarian. The single-track Ableton routing, hardware audio return, ASIO, native dry sample engine, existing voice parameter IDs and normal-voice edit-buffer serialization are retained. The librarian status-message encoding issue is fixed by using ASCII separators on Windows.

## Four-layer Performance panel

Select **PERFORMANCE on the physical SY85**, then click **Performance** in the editor and **Receive Performance**. The request is a documented LM 0065PF edit-buffer read (device 1). It does not select the hardware mode or write a patch. The hardware must be in the appropriate mode. There is no automatic EXIT for Performance receipt.

If the returned dump matches the known 290-byte layout, the four layer strips become editable and the editor reports hardware-format confirmation. Edit:
- internal bank 1-4 and voice slot A1-H7 (raw 0-62); bank/slot editing disabled on non-internal/unknown packed flags; no assumption about voice names in the user's actual memory;
- layer enable, volume, fine tuning (sign/magnitude low nibble, range -7..+7; upper flags preserved), note shift -63..+63, pan -31..+31;
- effect send, note low/high and velocity low/high (low must not exceed high);
- common total level, FX routing, FX1/FX2 types and A/B levels, FX mix and balance (raw numeric values).

Edits are staged locally. **Send to Edit Buffer** explicitly emits a checksum-correct PF frame with destination 127:0, never a stored bank address. No automatic full-patch send, program-change, permanent memory write or native effects. Performance-specific Ableton automation and individual effect algorithm parameters are intentionally not added yet. Normal-voice automation remains unchanged and is disarmed while editing Performance.

If the synth returns a different valid checksum/count PF length or unsupported layout, the frame is captured intact and read-only. **Save patch SYX** and upload that capture, with a screenshot of the synth's Performance layer screen. Do not try a raw conversion. The 290-byte evidence is from original factory dumps; physical Performance edit-buffer format has not been tested. In particular, the known 239/240 discrepancy for Voice dumps makes this gate important.

## Librarian and safe recall

- 128 user-provided 290-byte factory Performance frames are recognized as locally editable, while 240-byte normal factory voices remain archive-only. Other valid PF layouts are archive-only. All original frames retain their bytes, address and checksum in the library.
- Select a Performance in Librarian and **Stage selected** to open the Performance panel without transmission. Add the current Performance to the local **Performances** bank using its capture button. Save library explicitly.
- **Verify hardware format** requests a fresh Performance edit-buffer reply without replacing the staged patch. If the matching 290-byte layout is confirmed, explicit Send is enabled. This is useful for imported and recalled presets. A mismatched reply leaves the staged patch unchanged; use Receive Performance to capture the mismatch separately.
- Project state now optionally stores the exact Performance bytes plus editor selection, alongside the existing voice state. Old sets without Performance still decode and encode in the original state format. Recall never restores a hardware format proof. Verify it again on reopen, then explicitly Send if desired. No hardware writes on recall.
- Use the Performance button to return to Voice editing. Explicit Receive Current Voice or Send to Edit Buffer is required to reestablish Voice live editing. Select VOICE on the synth first. Hardware proof is cleared on voice request/send, routing/port changes, reconnect/loss, host state recall, or reopening the editor.

## Install and hardware acceptance

Close Live and standalone, back up v0.34 and extract this source over the existing development directory.

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

1. Verify the 0.35 title and familiar Voice/Librarian operation. Select PERFORMANCE on the synth and open Performance in the editor.
2. Click Receive Performance and compare the layer A-D bank/voice numbers, switches, volume, tuning, pan, key/velocity ranges and shared FX with the synth screen. If a layout warning appears, stop and save the raw SYX for analysis.
3. On a matching capture, first change one distinct layer's volume (e.g. B to 40), then verify the synth has not changed. Send to Edit Buffer, play notes and inspect the hardware's B volume. Receive again to check the value and other layer fields. Test an enable switch and pan next; compare fine tune +/-2 and transpose +/-12, then key/velocity limits. Do not use Store.
4. Capture into the Performances bank; stage another captured Performance or imported factory PF and Verify hardware format if needed. Then explicit Send. Save the library and reopen.
5. Save a Live set containing a locally edited Performance. Reopen; verify no patch sends automatically, local snapshot remains and Send is disabled until Verify hardware format. Check single-track playback and audio return.

## Verification distinction

31/31 portable C++ targets including PerformanceTests and layout coverage; 2/2 Python bridge fallback tests. Actual user-provided factory dumps tested: 128 PF layout and ranges validated; 385 and 398 total frames round-tripped byte-for-byte; the one full-dump checksum/count exception remains archive-only. Source release contains no factory dump, proprietary ROM or PCM. Windows/MSVC/JUCE build, rendered view, actual Performance receive/send/recall and hardware parameter meanings (especially fine tuning and common effects) require the user's test. No claimed hardware acceptance for v0.35 yet.


## V036.md

# SY85 Studio 0.36 — Automatic Performance EXIT

Direct continuation of v0.35 (SHA256 b0f8314dd03210391c89cb5c4de89852103a8761befd3a382e3bf21a1000a722). The maintainer confirmed the v0.35 Performance receive/send workflow otherwise worked on the real SY85, with a screenshot of CO Dream and the remaining MIDI received message that required physical EXIT. This validates the basic Performance workflow, not every decoded field or algorithm.

## Change

- Automatic remote EXIT, already used for Voice receive, now follows a matching requested Performance edit-buffer reply (including Verify hardware format) or a successfully submitted explicit Performance edit-buffer send.
- Default 500 ms delay, then remote EXIT press and release 100 ms apart. This uses the existing Yamaha remote key SysEx messages. After a PF send, even if Diagnostics sets a shorter delay, at least 300 ms is allowed for the dump. Local queue acceptance is not a hardware acknowledgment.
- MIDI Diagnostics retains Auto EXIT (enabled by default), delay, and manual Remote EXIT recovery. The main panel indicates the brief finishing period and prevents another Performance transfer from overlapping the EXIT sequence.
- No new SysEx command kinds, permanent writes or automatic full-patch sends. Performance edits remain staged locally; **Send to Edit Buffer** is still required. Offline imports, staging and project recall never schedule a new EXIT or patch send. A pending press is canceled on recall, editor closure, transport change or detected disconnect; if a press was already sent, cancellation on the same connected transport attempts only its release. No replay on reconnect.
- Single-track Ableton host note routing, audio return, bridge safety allowlist, Performance layout, existing Voice automation IDs, native audition and librarian formats remain unchanged.

## Build and hardware acceptance

Close Live and standalone; back up v0.35; extract over the existing source directory. Run:

```powershell
cd C:\Development\SY85Studio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

1. Confirm title 0.36. In Performance mode on the SY85, Receive Performance. Verify the LCD returns to the normal Performance screen without pressing physical EXIT.
2. Edit one layer's volume and click Send to Edit Buffer. Verify MIDI received disappears automatically, play the changed Performance and Receive again to confirm the field.
3. If necessary open MIDI diagnostics: confirm TX remote EXIT press and release and adjust delay to 800–1000 ms if the hardware needs longer. Disable Auto EXIT temporarily to test manual recovery.
4. Verify Voice receive still clears the LCD. In Ableton, check single-track playback and hardware audio return remain unchanged. Reopen a project with a staged Performance and confirm there is no automatic transmission.

## Tests

32 portable C++ test targets (including exit_sequence) and Python helper tests can be reproduced with `python3 Tests/run_portable.py` and `python3 -m unittest discover -s Bridge -p test_bridge.py`. Results in Evidence/v036. Windows/JUCE builds and the new EXIT sequence on actual hardware require user acceptance; the new timing is not hardware-verified yet. No factory dumps, proprietary ROM or PCM added.


## V037.md

# SY85 Studio 0.37 — One-click patch browser

Continues v0.36 directly, retaining the hardware-tested v0.35 editor and librarian, v0.36 automatic EXIT, host note routing, edit-buffer-only rules and librarian/project state formats. This is a **source** release; Windows/JUCE and new real-hardware behavior are not yet verified.

## Build

Close Ableton Live and SY85 Studio standalone. Back up the working installation and extract this ZIP over the existing development directory. Run from that directory:

```powershell
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

The build also updates the compiled SysEx helper. Use the new helper for the hardware browser. Standalone with JUCE Settings MIDI uses the existing settings-managed port; VST uses the dedicated SY85 bridge for explicit bank/program selection and readback, preserving Ableton's note and CC paths. Python helper fallback understands the same restricted selection packet.

## Hardware acceptance: one-time setup

On the SY85, open Utility / Synth Setup / MIDI 2 and set **PC = drct** (direct). This enables documented bank/mode switching. Set the Patches browser channel to the synth's basic MIDI receive channel (default 1). The SysEx device number remains 1 as before. Do not change bulk protect settings just for browsing. If setup has customized internal memory, the displayed factory names are reference labels, not actual hardware inventory.

1. Open **Patches**. Search for an instrument family, voice name, waveform or slot; filter by bank or category. The list includes all 384 internal addresses (252 normal voices, 128 performances, four drum slots; drum editing/selection is disabled).
2. Click **SP Makro** (Voice 1 A1), then another normal voice, e.g. AP Grand. A click sends a restricted bank select/program change to the SY85; after 350 ms it requests the current Voice edit buffer, then automatic EXIT. Check synth and editor names, play, and move cutoff. Compare automatic receipt and sound. No manual Receive or Send is required for the selection.
3. Click **Next >** or **Previous** to audition other search results. Click a Performance, e.g. CO Dream. It selects the Performance mode/bank and fetches the actual current Performance edit buffer. Close Patches to see the full Performance editor. Reopen to keep browsing.
4. If the actual name differs from the factory directory, check the synth slot. Internal memories may have custom names, or the synth may have ignored the program change (wrong channel / PC setting). The reply is an edit-buffer snapshot, not confirmation of the requested bank address. A timeout leaves the old snapshot offline and disables stale Send until a new matched read or local library load.
5. Open **Librarian** and select a previously captured editable Voice. Double-click or click **Load selected**; the application loads the stored exact snapshot locally and explicitly transmits it to the edit buffer if connected. Voice/PF sends schedule EXIT. A saved PF can be loaded in one action: with the hardware in Performance mode, the app automatically verifies the hardware layout if necessary, then sends the staged PF. If verification fails or times out, no PF send occurs. Use the Patches browser to choose the appropriate hardware mode first if necessary. Offline loads stay local. File opening/import, project recall, searching, highlighting library rows and reconnect never send a patch; a deliberate Load action is required. Archive-only 240-byte factory voices remain raw/export-only; hardware slots make them accessible without converting the format.
6. Confirm no permanent bank writes, Ableton single-track playback and audio return still work, and local library save/reopen is unchanged. No prior Stage/Send pair is necessary for deliberate library loads. Manual receive/send buttons remain for recovery and explicit application of locally edited Performance/waveform snapshots. Local Performance edits are not live-automated in this version.

## What the descriptions mean

The catalogue contains factory program names, expanded category prefixes, preset waveform numbers/names, and active layer counts for Performances; it does not distribute original factory SysEx bytes or make unverified claims about sonic character. The editor LCD shows the actual received voice name and category/waveform or performance layer count. Library search accepts category words as well as the existing name/bank/waveform terms.

## Reproduce checks

```
python3 Tests/run_portable.py
python3 -m unittest discover -s Bridge -p test_bridge.py
python3 Tests/check_factory_directory.py "/path/to/your/SY85 Factory Settings SYSEX File.zip"
```

The optional last check uses only the user's private original source to corroborate 384 addresses and metadata. It does not require a ROM or sample data. Evidence/v037 records checks. The bridge accepts a distinct nine-byte typed program selector only for internal Voice/Performance banks, slots 0..63 and channels 1..16, and translates it to the exact three MIDI messages documented on p.214; the existing SysEx allowlist is unchanged. The compound message does not create a generic CC/note bridge, writes no stored banks, and is not serialized into host state. Pending automatic reads/verification are canceled on detected disconnect/recall/transport reset. Individual MIDI delivery is not hardware-acknowledged. Actual PC bank and mode switching plus UI rendering still require the user's test.


## V038.md

# SY85 Studio 0.38 — Live Performance editor

Direct continuation of the user-confirmed working v0.37. Keeps the same plugin identity, automatic connection, hardware mode, one-click patch browser and librarian, Voice automation and host note/audio routing. This source release adds a **live Performance edit stream** in standalone (settings MIDI or direct) and the VST3 (automatic native SysEx bridge); no new host automation parameters.

## New behaviour
- A matched fresh Performance edit-buffer reply (including selection via Patches), or successful submission of a deliberate verified Performance edit-buffer send, enables live editing. No live toggle. Standalone and VST3 use the same existing routing.
- All 12 existing controls per layer and seven common level/mix controls use documented dedicated group-1 parameter messages. Bank is internal only; program and on/off share one packed parameter, and fine tuning preserves the two assignable-slider enable bits. Reserved/unknown packed values are kept locally and not sent individually.
- The three FX configuration controls marked * (routing, effect 1 type, effect 2 type) intentionally remain local-only. They may reset dependent algorithm bytes. Changing one suspends live editing; explicitly Send to Edit Buffer once to audition local edits and resume, or receive again to discard local edits. Named algorithms and dependent effect controls are future work.
- At most three 11-byte messages per 100 ms editor timer tick (30 messages/s); dragging coalesces to latest values per wire parameter. Coalesced limits are sent in legal order. No full patch dumps during a live drag. No permanent store command.
- Incoming mapped Performance panel edits update the local exact-byte snapshot without echo. Unsupported incoming changes/conflicts disarm the stream; Receive Performance to re-establish the snapshot. Unsupported local edits stay in the local snapshot. Transport acceptance is not a hardware acknowledgement. If you change programs or operating modes on the physical synth or via external MIDI, use the browser or receive the actual current Performance before further editing.
- Readback, staging/import, recall, port change, detected disconnect, and editor close do not replay pending or restored edits. Existing deliberate one-click library Load still explicitly targets the edit buffer. No new bulk transmission is performed on project recall. MIDI messages already submitted to a transport cannot be recalled; wait for edits to settle before a mode/program change. Existing Voice automation and audio callback unchanged.
- This remains a hardware editor, not native effects or a new native synth engine.

## Windows build and installation
Close Ableton Live and SY85 Studio standalone (save your work). Back up v0.37 and extract over the existing project. From PowerShell in that project:

```powershell
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

Build.ps1 also installs the updated native bridge, whose safety allowlist now explicitly admits only the new documented Performance subset. Run the build with permission to install into Common Files/VST3. No Python dependency for the native bridge. Existing MIDI setup and PC=drct settings are unchanged.

## Hardware acceptance (not yet performed)
1. Open v0.38. In **Patches** select CO Dream or another known layered Performance. Close Patches after the automatic receive and EXIT. Confirm "Connected | Performance live".
2. Hold/play a note and alter Layer A or B Volume, Pan and On/Off; no Send button required. Restore the original values manually if desired. Check the synth display or re-receive once to compare actual values. Verify note/velocity limits and bank/slot changes cautiously. MIDI diagnostics should show group-1 11-byte parameter TX, not repeated PF dumps.
3. On the SY85 hardware, change a mapped layer volume in Performance Edit, rather than changing to another patch. Confirm the corresponding editor slider follows if device transmits the parameter, with no outgoing echo. If the synth sends a parameter not mapped in this release, the editor will require a new receive.
4. Change an FX type/routing control. Confirm local-only status; no new messages until you deliberately Send to Edit Buffer. After EXIT, volume editing resumes.
5. Check v0.37 regression: one-click Voice/Performance patches, Voice cutoff, librarian and single-track Ableton playback/audio return still work. Save/reopen an Ableton project: Performance snapshot should load locally only; re-establish live editing by selection, receive or explicit verified send. No permanent store.
6. Repeat first two checks with the VST and native bridge (updated helper) if you tested standalone first.

## Reproducibility and evidence
- Source: Yamaha SY85 Owner's Manual, MIDI Data Format printed pp. 3, 8–9 (user-provided original); raw payload positions from v0.35–v0.37 validated bulk layout. No factory ROM, manual pages or raw factory program data included.
- `python3 Tests/run_portable.py` and `python3 -m unittest discover -s Bridge -p test_bridge.py`.
- New `Tests/PerformanceLiveTests.cpp`: 51 wire addresses, exact packet bytes, bridge whitelist, packed flags, unknown preservation, coalescing and limit ordering, incoming changes/conflicts, disarm and failure. Synthetic fixture, not a hardware recording.
- See Evidence/v038 for actual run logs. Windows/JUCE build and hardware behavior require user verification; no claim of a Windows build in this archive. Effect algorithms and Performance DAW automation are deferred.


## V039.md

# SY85 Studio 0.39 — Hardware-inspired instrument panel

Continues v0.38 directly (v0.37 was previously user-verified; user now reports
v0.38 working; Performance pan updates the hardware value but not audible position). **Visual redesign only**, plus
more legible pan diagnostics and targeted portable protocol tests. No new MIDI
commands, automation IDs, full-patch sends, ROM assets or factory write paths.

## Panel design
Based on the physical SY85 front-panel arrangement in the user-provided owner's
manual, Getting Started printed pp. 10–12: the backlit two-line display above
F1–F8, CS1–CS8, plus direct mode/submode controls. The app uses original
charcoal panel artwork drawn in JUCE (no hardware photograph or Yamaha logo),
bevelled buttons, warm indicator lamps, engraved ivory legends, a bespoke
5x7 dot-matrix LCD, mono numeric readouts, and eight vertical continuous sliders.
The five-by-seven glyph patterns are original; the actual character ROM is not
distributed. Longer patch descriptions fit dynamically; the actual string is
retained by the Label for accessibility. The italic SY85 Studio wordmark uses
ordinary Arial/system typography, not Yamaha's proprietary lettering.

Each Voice page retains eight aligned physical channel positions: inactive
channels are dimmed and cannot send changes. F1–F8 select a parameter in the
editor (for Restore selected, etc.), rather than generating physical
function-key remote commands. The digital patch browser, librarian, waveform
browser and envelope graph fit below the panel; Performance stays a four-layer
editor, with matching custom horizontal faders. The editor width remains
1000–1800 logical pixels. Main panel height is 494 logical pixels.

The PNG in Evidence/v039 is an **illustrative design preview**, generated
from the geometry and glyph definitions using an optional Pillow script.
It is not a screenshot of a built VST. Windows/JUCE rendering, native text
metrics, interaction and hardware must be verified by building.

## Build and test
Close Ableton Live and the standalone app. Back up the working v0.38 project,
then extract this source archive over the existing development directory.
From that directory (elevated for Common Files installation, if needed):
```powershell
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```
This updates both the VST3 and compiled helper. Confirm the header says 0.39.
Try patch browsing, playing a Voice, selecting a section with fewer editable
fields, changing CS faders and pressing F keys, using Restore selected, and
opening the envelope, waveform and librarian panels. Check Performance
layers, audio return and the existing MIDI diagnostics.

## Performance pan — audible stereo positioning open
User confirms changing Performance pan in v0.38 changes the SY85's displayed
Pan value, but the sound does not move left/right. This establishes that the
hardware is accepting the parameter change. The portable test now exercises
all four layers and endpoints/centre/midpoints and exact TX/RX bytes. No
speculative change to the confirmed MIDI mapping has been made.

To isolate the audio path:

1. Choose a simple Performance with one active layer (mute other layers
   temporarily). Connect stereo headphones directly to the SY85 PHONES jack.
   Press the physical **EF BYPASS** button so its indicator lights, then play
   new notes while changing layer pan from -31 to +31 in the editor. Restore
   FX bypass and layer settings after the test. No permanent store.
2. If panning works on headphones, the remaining issue is downstream audio
   routing. Use **both** rear OUTPUT 1/1+2 L/MONO and R outputs, connected to
   separate UMC404HD line inputs. The owner's manual Getting Started p.15
   states L/MONO alone combines both channels. Select the corresponding
   stereo input pair (e.g. 1/2) in the Ableton External Instrument/audio
   return, or stereo device input in standalone. Check that Live's left
   and right meters move independently and that any Utility or other
   processing is not summing to mono. Compare with the raw hardware inputs.
3. If headphones still do not pan with effects bypassed, inspect Performance
   Layer Pan and Layer Dry Output Select, and check the same setting using
   physical controls on the SY85. FX and routing, other sounding layers or
   sustained notes can mask audible movement. It is not yet known which
   audio setting causes the user's observation.

MIDI diagnostics now name the layer/Pan value alongside the exact TX bytes
(e.g. Layer A -31: F0 43 10 29 01 01 00 05 00 01 F7; +31 ends 00 3F F7).
The existing stereo-input/stereo-output processor passes hardware audio
unchanged; synthetic portable tests and source comparison do not constitute a
stereo audio/hardware test.

## Portable reproducibility
```text
python3 Tests/run_portable.py
python3 -m unittest discover -s Bridge -p test_bridge.py
python3 Tests/render_panel_preview.py
```
The optional preview uses Pillow and ordinary installed fonts. It is not
needed for the Windows build. Evidence/v039 contains checks and baseline hash.


## V0391.md

# SY85 Studio 0.39.1 — MSVC drawing overload hotfix

Direct continuation of 0.39. User's Windows build reported C2666 in
Source/StudioLook.h line 107: Graphics::fillRect(float,float,float,float)
and Graphics::fillRect(int,int,int,int) both matched the mixed float/int
arguments.

The fader-cap stripe now supplies height **2.0f** rather than **2**, selecting
the float overload unambiguously. The other new four-argument fillRect calls
already supply all-float coordinates. No visual, DSP, MIDI, patch-format or
state changes beyond the overload fix and version strings. No changes to the
unresolved audible pan issue (the user confirmed the synth's pan value moves).

Build normally after extracting this over the existing v0.39 source:

```powershell
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
```

Portable reproduction: `python3 Tests/check_fillrect_overload.py`.
This compiles the exact expression from the header against the two overloads
shown in the user's diagnostic, reproduces the original ambiguity and verifies
the corrected expression. A full Windows/JUCE build remains to be checked.


## V04.md

Experimental hardware test: device 1 only. Select both MIDI ports, Voice mode, request current voice. If no response, manually dump voice. Cutoff slider changes local value only; Send to Edit Buffer explicitly transmits a 239-byte voice with memory type 127 and number 0, recalculated checksum. This replaces unsaved edit-buffer contents, not a stored bank. Save any unsaved edits first. Bulk Protect may prevent reception; do not disable unless needed and backed up. Request again to verify. Request layout follows Yamaha SY85 MIDI Data Format section 3.1.1 (length omitted). Windows JUCE build and hardware transmission untested. No support for editing 240-byte variant yet. No automatic writes.


## V040.md

# SY85 Studio 0.40 — named hardware FX

Based on the exact user-tested v0.39.1 source archive (SHA-256 in
Evidence/v040/baseline-sha256.txt). Existing plugin identity, 70 host IDs,
hardware-mode default, MIDI routing, patch browser, sample engine, librarian
and previous panel drawing hotfix are retained.

## Changes

- Shared Voice and Performance FX panel: names for all 91 algorithms and
  the eight corresponding parameter slots from the Yamaha Feature Reference
  pp. 274–284. Unsupported fields are labelled Not mapped; they are neither
  interpreted nor modified.
- A connected, synchronised hardware patch can select either FX algorithm
  via the named selector. Only the documented algorithm parameter is sent;
  live editing is disarmed and a fresh edit-buffer request is queued 350 ms
  later. Hardware readback, not the requested name, populates the display.
  A failed receive leaves the patch unsynchronised. No algorithm-specific
  bulk data is fabricated. The two existing Voice type automation IDs are
  retained for compatibility but intentionally no longer drive hardware or
  modify the local bulk bytes. They must be changed in the named selector.
- Corrected the Voice common FX byte positions (manual MIDI Data Format
  normal Voice table, pp. 10–11). The raw effect prefix is at offset 32.
  Each internal 12-byte parameter block expands to 24 MIDI bytes. Common
  wire offsets: routing 33; type 34/35; levels 66/67 and 92/93; mix 94;
  balance 95; FX LFO speed 100; delay 101. 252 factory VC records,
  128 factory PF records and the existing user capture corroborate this.
  Prior project patches edited with the old mappings may have stale or
  altered effect bytes: receive a fresh hardware patch before testing.
- Five candidate integer edits are available in both modes, explicitly
  marked experimental and local-only: Hall 1 diffusion (0–10), density
  (0–4), ER/reverb balance (0–100); Aural Exciter Enhance and Exc Level
  (0–100). These candidate positions correlate with 56 and 26
  effect blocks in the supplied factory data. They have NOT yet been
  differential-verified on physical hardware. Guard rejects unexpected
  upper bytes, unsupported algorithms, out-of-range values, and mismatched
  snapshots. A single candidate and checksum may change. Explicit
  Send to Edit Buffer is required to audition; no live parameter TX for
  these candidates. No permanent storage commands or native FX processing.
- Performance layer mixer retains its previous controls and hardware-panel
  treatment, with named FX controls accessible via FX parameters; layer
  separators and named common type display added. Type-only local changes
  are refused. Existing Performance pan mapping unchanged.

## Windows test

Close Ableton, standalone, and the bridge helper if running. Extract over
the existing C:\Development\SY85Studio source (keep the previous archive
and local patch libraries). Run:

    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk"

Deploy the rebuilt VST3 and run the standalone using your established
workflow. Start with standalone and a freshly received patch:

1. Select SP Makro from the patch browser or receive it from the SY85.
   Open Effects. With the original factory voice, unit 1 is EG Chorus,
   unit 2 Hall 1; actual hardware data is authoritative.
2. Change either named algorithm while connected. Verify the synth type
   and the automatically received type agree; no manual receive required.
   A disconnected or staged patch cannot change hardware type.
3. Select Hall 1. After the readback finishes, change Diffusion by one.
   Hardware should **not** change until Send to Edit Buffer. Click Send
   and verify the synth's Diffusion value. Repeat for density and balance.
   For Aural Exciter check Enhance and Exc Level similarly. If a physical
   display differs, stop that test and send before/after SYX captures.
4. Performance: select a performance, open FX parameters, confirm algorithm
   selection/readback, then Layer mixer. Check volume/FX levels, live
   cutoff and patch browsing still work. Pan audio is a separate unresolved
   hardware-path issue (hardware Pan value was confirmed changing in v0.38).
5. In Ableton, verify single-track playback and familiar cutoff automation.
   Session recall remains silent until explicit send. No need to change
   your working MIDI routing.

## Verification and limitations

Portable C++ tests use Tests/run_portable.py. CMake registers the same
test targets for Windows CTest. Python bridge tests and the focused
MSVC-overload regression test run separately. Optional reproduction:
`python Tests/check_effects_factory.py "path/to/SY85 Factory Settings SYSEX File.zip"`.
Only aggregate evidence is packaged, not the factory dump, manual or ROM.

Windows/JUCE compilation, actual plugin hosting, and differential hardware
FX tests remain for the user's machine. The environment has g++ but not
CMake, MSVC, JUCE or the Yamaha hardware.

Multi mode is deliberately not yet enabled in this release: the 10
factory MU records are 288-byte **song** records addressed 0..9, not
Voice/Performance edit-buffer addresses. A separate offline mixer and a
verified non-persistent hardware control path are needed; no MU bulk write
is enabled. This keeps the verified main app and storage safety intact.


## V041.md

# SY85 Studio 0.41 — satin hardware panel

Linear successor to v0.40 (the exact source archive currently being
Windows-tested); the last user-verified build remains v0.39.1. Keep both
archives until v0.40's hardware effects receive/send test passes. This
release adds no MIDI, SysEx, audio, automation, state, librarian or
sample-engine features. No permanent writes are added.

## Visual changes

- Cool satin charcoal instrument chassis, recessed blue-grey mode keys,
  real-looking amber indicator lamps and muted green hardware-mode display.
- Wide italic model lettering and condensed silkscreen-style uppercase
  key legends. Barlow Condensed (regular, bold, bold italic) and DM Mono
  are embedded directly into the VST3/standalone binary via JUCE's
  `juce_add_binary_data`. Unmodified SIL OFL fonts and both licenses are
  included under Assets/fonts; no Yamaha logo artwork or proprietary
  typeface/ROM is distributed. The actual original hardware's font has
  not been identified, so these are deliberately matched alternatives.
- Improved recessed green LCD optics and complete two-row ghost cell
  matrix, slightly rectangular dots, regular character spacing and
  long descriptions fitting within the display. Original in-project
  5x7 glyph data is retained.
- Longer CS fader movement, moulded thumb caps, crisp numeric readouts,
  selected-channel rule and consistent physical button geometry.
- Patch browser header labels, monospaced bank/slot numbers, selected
  row marker and clearer typed search. Matching Performance, FX,
  waveform, envelope graph and librarian typography and recess styling.
- Main collapsed editor is now 510 logical pixels tall (was 494),
  minimum width remains 1000. Header controls and panel toggles remain
  in their established positions. No new operation or option.

## Tests

Run portable tests with `python Tests/run_portable.py`. Existing CMake
`CORE_ONLY=ON` targets continue to work without loading JUCE or fonts.
`python Tests/check_panel_assets.py path/to/SY85Studio_v0.40.zip` validates
SFNT headers/name tables, embeds references, license texts, and checks
that all nonvisual source is byte-identical with the parent archive.
It also checks the entire processor and pre-constructor editor transport
prefix are unchanged. The prior drawing-overload regression test is
retained; geometry tests sweep all window widths 1000–1800 and panel
combinations, plus LCD cell spacing and palette contrast. Full Windows
MSVC/JUCE compilation, actual font rasterisation in the plug-in, and
SY85 hardware operation must be checked on the user's Windows system.

The two panel-preview PNGs in Evidence/v041 are source-derived Pillow
design previews using the bundled fonts, palette, geometry and LCD glyphs,
not Windows/JUCE screenshots. Reproduce with:
`python Tests/render_panel_preview.py Evidence/v041/panel-preview.png`.
Add `--compact` for the voice-only view. Pillow is optional; not required
for the Windows build or portable tests.

## Install

After validating v0.40, close Live/standalone and use the established
Build.ps1 workflow. The project version is 0.41; the unchanged bridge
helper reports its existing 0.40 version. Both bundle identifiers, all
70 automation IDs, the hardware MIDI routing, and the permanent-store
guards are preserved. Algorithm-specific experimental controls and the
pending Multi and pan work are unchanged from v0.40.


## V042.md

# SY85 Studio 0.42 — one-click Voice edit readiness

Direct successor to the exact v0.41 archive. The user's earlier
hardware-tested baseline was v0.39.1; preserve that and v0.40/v0.41.
This is a focused editor correction; the processor, MIDI routing,
bridge helper, parameter maps/IDs, audio return, sample engine, state
format and v0.41 panel fonts and drawing code are unchanged.

## Fix

- Clicking a normal Voice in Patches (or using Previous, Next, or
  Load patch) still sends the established restricted bank/program
  selection and requests the actual hardware edit buffer after 350 ms.
  Previously the reply could be received successfully but the eight
  CS faders were refreshed while the slot was still marked
  unconfirmed. They consequently remained disabled until a further
  Receive or page change. Now the valid readback is adopted, the
  pending slot flag is cleared and hardware live editing is armed
  **before** all faders, graph and restore controls refresh.
- While reading, disable edits, stale saves/captures and waveform
  staging. The status shows loading/syncing. An invalid, corrupted,
  wrong-device, wrong-address, unsolicited or expired response
  cannot complete the outstanding read or replace the waiting voice.
  If no valid reply arrives, explicitly select a patch again or use
  Receive Current Voice to recover. Do not pretend a cached snapshot
  is the current hardware edit buffer.
- Auto EXIT after receipt continues unchanged. No extra MIDI messages
  are needed for normal voice selection; no permanent writes, new
  routing modes, changes in session recall behaviour or ROM assets.
  The manual Receive button remains for recovery or a patch changed
  on the physical synth. This fix does not add front-panel program
  change detection or automatic recall transmission.
- A current edit-buffer reply contains no originating storage slot
  or transaction identifier. The editor uses the existing one-at-a-time
  request window and validates the actual device/address/frame,
  but cannot prove the synth honoured the bank/program selection.

## Windows test

Close Ableton, standalone, and the bridge if necessary. Back up the
working development directory and extract this archive over it. Run:

    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install

1. Open the standalone and Patches. Select SP Makro. As soon as the
   LCD shows the actual voice, move Filter cutoff without clicking
   Receive, Send or changing pages. Verify that both the displayed
   value and the hardware sound change.
2. While remaining on the Filter page, select SP Movie, ST Tron
   (or another voice), and use Next/Previous. After each selection,
   verify the actual voice name and immediately edit cutoff/resonance.
3. Repeat in Ableton with the automatic SysEx bridge and the existing
   single-track configuration. No MIDI port/routing changes needed.
4. Try selecting a patch with the MIDI return path missing. Check
   that after the timeout the old voice's faders cannot drive the new
   patch. Reconnect and select the patch again; sliders should revive.
   A recalled/imported local patch must still not automatically send.

Portable tests: `python Tests/run_portable.py` (36 targets, including a
new current edit-buffer readback validator). Integration ordering and
scope: `python Tests/check_voice_readback_ui.py path/to/SY85Studio_v0.41.zip`.
The latter checks source wiring, not a running GUI. Windows/JUCE
compilation and actual SY85/Ableton interaction are not available in
this environment and need the above real test.


## V043.md

# SY85 Studio 0.43 — silver-series instrument panel

Linear successor to the exact v0.42 source archive, including the
automatic Voice readback and fader-unlock fix. No changes to MIDI
or SysEx transport, processor, note pass-through, FX mappings, library,
host state, sample engine, plugin identity, or editor callbacks.

## Visual identity

- Original vector wordmark based on the generated SY85 Studio
  icon: angular forward-raked outlines for SY, broad solid 85 with
  cutouts, silver top-to-bottom finish, small STUDIO legend. The
  left header remains accessible as a label and scales inside both
  the normal and native-audition header at 1,000–1,800 px. This is
  a matched design, not a trace of a Yamaha logo or an identified
  proprietary font. Existing licensed panel and numeric fonts remain.
- Satin graphite cabinet, darker recessed control wells, subtly
  sculpted keys and brighter amber indicators, silver rail trim,
  illuminated inset HARDWARE MODE / NATIVE AUDITION badge.
- Deeper green LCD with edge highlights and the existing two-line
  dot matrix. Silver caps retain the eight CS faders, numeric windows
  and F-function keys, with an amber selected-channel legend.
- Shared palette carries into performance, FX, librarian, wave and
  envelope panels. The compact editor is now 524px tall (was 510);
  no controls are moved into additional pages.

## Application icon

The exact previously delivered ten-resolution Windows ICO is retained
in Assets/branding/SY85Studio.ico. Its 48px and 256px images are
extracted as lossless PNG files; the CMake JUCE plugin target uses
ICON_SMALL and ICON_BIG, respectively, to generate the standalone's
application icon. JUCE's official AudioPlugin CMake example describes
these settings: https://github.com/juce-framework/JUCE/blob/master/examples/CMake/AudioPlugin/CMakeLists.txt
The VST3 editor uses the same new visual panel but Ableton owns its
host window and may not use an application executable icon there.
The Windows executable resource itself has not been built here.

## Build and test

Close Live and standalone, preserve any local libraries, and overlay
the new source archive in the established development directory.

    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install

Verify the standalone executable's icon (Explorer may retain an old
cached icon), the top wordmark and mode badge, faders and LCD. Test
at the minimum and wider sizes. On a connected SY85, select several
voices and move cutoff immediately after automatic readback, without
manual Receive. This specifically validates that the v0.42 fix survives
the appearance update. Repeat in the established single-track VST3 setup.
No MIDI setup changes or permanent hardware writes are needed.

## Evidence

- `python Tests/run_portable.py` — the 36 portable C++ targets, now
  including header/brand geometry at all widths and both mode toolsets.
- `python Tests/check_brand_assets.py path/to/SY85Studio_v0.42.zip`
  — requires Pillow; verifies all ten ICO entries, pixel equivalence
  of the extracted PNGs, CMake icon wiring, version, and exact preservation
  of the v0.42 processor and all editor callbacks.
- `python Tests/check_voice_readback_ui.py` — verifies v0.42
  automatic selection/readback/sync order in actual source.
- `python Tests/check_panel_assets.py` and
  `python Tests/check_fillrect_overload.py` — embedded fonts and
  previous graphics-overload regression.
- `python Tests/render_panel_preview.py Evidence/v043/panel-preview.png`
  regenerates the source-derived visual preview. Options: `--compact`,
  `--width 1000 --native`. These are illustrative Pillow previews
  using the actual vector brand coordinates, palette, panel fonts,
  layout constants and LCD glyphs; not screenshots of built JUCE.

Windows x64/JUCE and the physical synth remain necessary for actual
compile, resource embedding, live MIDI and rendering verification.
The exact v0.42 baseline hash is retained under Evidence/v043.


## V044.md

# 0.44 — mode-specific hardware browser
Direct successor to v0.43. Voice mode exposes 256 voice slots (four drum slots remain non-loadable); Performance mode exposes 128 performance slots, with two bank filters and a LAYERS column. The existing Performance button selects the mode; the browser button follows that mode. Changing scope is passive; explicit row clicks, Load, Return and Previous/Next retain the existing selection/readback path. No MIDI packet, processor, recall or write policy changes.

Portable tests: all 36 targets passed (first 32 via run_portable.py before execution timeout, remaining four individually with identical compiler flags). PatchBrowserTests now verifies both scopes and every valid/invalid bank filter. Windows JUCE compilation and hardware verification pending. Test switching modes while browser is open, bank/search filtering, deliberate selection and automatic readback. Factory names and layer counts remain reference metadata, not current hardware contents.


## V045.md

# 0.45 — consistent outbound SysEx safety
Direct successor to v0.44 (archive hash in Evidence/v045). The editor now applies the existing bridge command allowlist before choosing any transport, including direct MIDI and standalone managed MIDI. The managed SysEx queue also checks the allowlist before insertion. Program selection remains on its separate restricted path; ordinary host MIDI is unchanged. No changes to the wire format, permanent-write policy, patch data or pan encoding.

Verification: 36 portable C++ targets passed in two batches (20 before timeout, remaining 16 separately); source integration guard passed. Windows/JUCE, ASIO and physical hardware not tested. Run `python Tests/run_portable.py` and `python Tests/check_tx_gate.py` from the source root. Test voice/performance receive, send, live editing, remote EXIT and SDS receive in each transport mode. Existing pan audio issue remains unresolved.


## V046.md

# 0.46 — project snapshot validation
Direct successor to v0.45. Validate nonempty Voice snapshots before encoding in every routing/mode combination, not just Performance state. Reject oversized project state at the portable decoder boundary. Valid legacy and current formats are unchanged; no MIDI or pan changes. Expanded BridgeStateTests cover corrupt voice rejection, all routing/mode combinations, and oversized input. Targeted C++ test and transport integration check passed. Full portable run was interrupted by execution timeout; see Evidence/v046/portable.txt for completed tests. Windows/JUCE and hardware not tested.


## V047.md

# SY85 Studio v0.47 — Silver Series refinement

Direct successor to the exact v0.46 source archive (SHA-256 recorded
under Evidence/v047). Appearance-only release: the complete processor,
editor transport, live MIDI callbacks, patch/library codecs, audio
engine, bridge, state formats, plugin identity and write safeguards
are preserved. In particular, Performance pan encoding is not changed.

## Design
- Cooler satin graphite, brighter machined-silver caps, refined green LCD
  and consistent dark combo boxes with a separator and amber chevron.
- Amber Send to Edit Buffer button only while enabled. Receive remains
  a separate green-tinted action. Navigation keys use a flat selected
  underline, separate from transport and physical function keys.
- Eight individual fader strips with a selected-channel outline;
  fader tracks show the slider position, not live audio level.
- Compact height increases from 524 to 556 pixels for longer fader
  travel and slightly more label/legend space. Width remains 1000–1800.
- Performance headings, lane backgrounds and every parameter row share
  one set of column coordinates; layer lamps reflect the actual snapshot's
  enable flag, not an audio or MIDI meter. Signed sliders (pan, fine tune,
  transpose) show a centred zero and fill left or right according to value.
- Common Performance controls and FX units now have distinct visual wells;
  browser uses the same palette with roomier rows and a scope-specific
  search placeholder. Neither browsing nor state recall gains any new TX.
- Existing 10-size ICO and embedded licensed fonts preserved.

## Build
Close Live/standalone, preserve local user banks and overlay this source
on the current development directory, then:
    
    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install

## Tests
- `python Tests/run_portable.py --jobs 4` (same 36 C++20 targets, same flags;
  new optional parallelism).
- `python Tests/check_visual_baseline.py path/to/SY85Studio_v0.46.zip`
  proves the exact nonvisual source boundary and unchanged callback bodies.
- `python Tests/check_brand_assets.py`, `check_panel_assets.py`,
  `check_fillrect_overload.py`, `check_voice_readback_ui.py`,
  `check_tx_gate.py`, and `python -m unittest discover -s Bridge -p 'test*.py'`
  verify asset and transport wiring and Python bridge behaviour.
- Previews can be regenerated with `python Tests/render_panel_preview.py output.png`
  and `--performance` or `--width 1000 --compact --native`.
  They are illustrative source-derived Pillow representations, not runtime screenshots;
  example Performance values are illustrative, not factory patch data.
- Windows/JUCE build, actual drawing in Ableton and standalone ASIO,
  and physical SY85 regression checks still need to be run. CMake/JUCE
  are not installed in this executor. Verify min/max window width, Voice
  and Performance switching, offline/disabled transport appearance,
  native return to hardware, and both Voice/Performance readback.


## V048.md

# v0.48 — Performance layer voice names
Based on v0.47. Each layer displays the factory reference name for its decoded internal bank and slot. Names update on accepted local edits and snapshot refresh; external or unsupported references are not guessed. Names are not live hardware readback and may differ if internal voices have been overwritten. No MIDI or write policy changes. Added 23px name row within existing mixer. Performance portable regression target passed (including name lookup, slot change, external and invalid references). Full suite and Windows/JUCE/hardware tests not run.


## V049.md

# v0.49 — automatic proportional fit
Based on v0.48. Fixed logical 1120-wide layout; child transforms and chassis paint scale together. Panel changes fit the display work area with 100 logical pixels reserved for host/window chrome. Corner resize uses an aspect ratio constraint. Diagnostics remain inline and trigger automatic fit. Manual scale menu, persistent preferences, independent diagnostics and bank decoding are deferred. Windows/JUCE build and host resize behaviour unverified.
Portable test: g++ -std=c++20 -ISource Tests/UiScaleTests.cpp -o scale_test && ./scale_test


## V05.md

Experimental live cutoff: opt in after receiving a voice. Changes are coalesced by the existing 100 ms timer and sent as full edit-buffer bulk messages, not individual parameter commands. Disable live before editing on hardware; the cached voice may overwrite other unsaved edits. Restore original restores cutoff from most recently received voice; in live mode it sends automatically. Manual send remains available. Port changes disable live. No permanent bank writes intended. Portable codec tests passed; JUCE build and live hardware behavior untested. Other parameter mappings deferred until verified.


## V050.md

# v0.50 MIDI receive monitor
Managed MIDI now queues channel messages for diagnostics; native and Python bridges accept validated channel messages on RX only. Existing TX allowlist unchanged. Channel messages show description and raw hex; clock and active sensing excluded. Log clears at 100000 characters. No automatic patch readback added. Windows/JUCE and hardware verification pending.


## V051.md

# SY85 Studio v0.51 — hardware follow

16 December 2026. Direct descendant of SY85Studio_v0.50.zip
(SHA256 89b250a4063710bda072cc299f528515124cdd3eada1b2696957f533db4e2c43).
Preserves the user-tested v0.50 workflow and incorporates the Windows Rectangle
member correction reported during that test. No new ROM content or permanent
writes. The existing bridge TX allowlist, native dry sample engine, hardware
audio path, session encoding, and lossless bulk codec are unchanged.

## Changes
- Follow synth (on by default, in MIDI diagnostics) recognizes fresh CC0=0,
  CC32, Program Change on the browser's selected basic MIDI channel (default 1).
  Supported internal Voice LSBs: 0/3/6/9, slots 0–62; Performance: 64/67,
  slots 0–63. The reserved drum slot and external/unknown bank tuples are not
  guessed. Bare PC without a fresh bank pair is not interpreted.
- Switches editor mode, highlights the selected hardware slot if visible in
  current browser filters, disarms prior live edits, and sends one existing
  edit-buffer read request after 350 ms of settling (plus timer/transport
  latency). Rapid selections supersede prior pending selections. If a read
  was already sent, wait out its reply deadline plus 100 ms before the new
  read. Replies have no transaction ID; extraordinarily late same-type replies
  cannot be distinguished from a new reply. No periodic bulk polling.
- No program change is generated by hardware-follow code. An identical
  immediate echo of a browser-initiated selection is ignored once within
  1500 ms. In standalone JUCE settings MIDI with Follow synth enabled, received
  bank select/PC on the configured channel is not echoed to the output;
  notes and other controllers retain their existing path. Explicit app browser
  selections still transmit normally. JUCE merges enabled MIDI inputs, so a
  separate controller's bank/PC on that same channel would also be followed.
  Direct-port / VST bridge physical RX is unchanged.
- Incoming Voice parameter changes are applied to an already synchronised
  Voice, including when VST automation is armed; update the raw snapshot and
  parameter value without host automation notification or a MIDI echo.
  Performance parameters are classified independently of the open page;
  update only a verified live Performance snapshot. Conflicting or
  unsupported data disarms rather than guessing. A hardware-triggered read
  does not press remote EXIT or report all received Voice values as new host
  automation. Use manual Remote EXIT if required.
- Unsupported complete selections suspend live editing and require manual
  receive; disabling Follow synth preserves the local snapshot and stops
  automatic selection reads, while still invalidating stale edit authority on
  detected hardware changes. Native audition and SDS transfer are not
  interrupted by follow reads. Host recall remains silent.
- LCD uses square dots, making its glyph raster 20% narrower than the previous
  1.25x horizontal pitch at the same vertical pitch. Correct two accidental
  Rectangle.logicalWidth accesses in the v0.50 source.

## Evidence from the hardware
User confirmed actual direct selection sequences on channel 1:
```
B0 00 00 B0 20 00 C0 01   Voice bank 1 slot 2
B0 00 00 B0 20 06 C0 08   Voice bank 3 slot 9
B0 00 00 B0 20 40 C0 01   Performance bank 1 slot 2
B0 00 00 B0 20 40 C0 00   Performance bank 1 slot 1
F0 43 10 29 01 02 00 02 00 3F F7   Performance layer B volume 63
F0 43 10 29 01 01 00 02 00 19 F7   Performance layer A volume 25
```
Voice physical filter cutoff ID 139 and resonance ID 133 were also captured.
Performance name resolution still uses internal factory-reference addresses,
not actual renamed voices. The earlier Layer B External / unknown indication
requires the actual Performance dump to identify the bank/program; this
version intentionally doesn't invent a name or change its raw reference.

## Windows / hardware verification
1. Close Ableton Live and the standalone app. Back up your source directory.
   Extract this ZIP over it, including all Source, Bridge and Tests files.
   Run the existing command from that directory:
   `powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install`
2. Open standalone, use working MIDI input/output from v0.50, open diagnostics
   and confirm Follow synth is checked and Ch 1 in Voices/Performances browser.
   Stop any playback/automation for first test. Clear diagnostics.
3. On the SY85 select another internal Voice; do not click Receive. Expect
   RX hardware selection, one TX edit-buffer request, checksum-valid voice,
   name and CS controls refreshed. Switch to a different Performance on synth:
   expect editor switches to Performance, one PF request, actual name/layers.
4. In Performance adjust layer B volume, then layer A volume. The corresponding
   app controls should change without TX Performance parameter messages.
   In Voice edit filter cutoff and resonance; the matching app faders should
   update without MIDI re-transmission. Play a few notes as a regression.
5. Rapidly select multiple patches; the app should settle on the last internal
   patch. Disable Follow synth, change hardware patch, check no automatic
   readback and old snapshot no longer live. Re-enable and select again, or
   manually Receive. Repeat in Live using the hardware MIDI bridge and verify
   recall is silent; test with Ableton automation separately.
6. If a mode switch doesn't produce a full bank/program triple, manual Receive
   remains necessary. Send diagnostics including exact RX and TX lines, and
   note the displayed hardware patch and layer controls. If Layer B is still
   unknown, save the Performance as SYX and share it; no permanent writes needed.

## Tests
`python Tests/run_portable.py --jobs 4`: 39/39 passed under Linux g++ C++20.
New tests cover actual bank triples, channels, unsupported selections,
response quarantine, immediate selection echo, and captured A/B volume frames
with no transmit echo. Source check `python Tests/check_hardware_follow_ui.py
/path/to/SY85Studio_v0.50.zip` verifies integration and exact baseline lineage.
See V051-tests.txt for results. CMake configuration/CTest not run because this
environment does not have CMake installed. Windows/JUCE/VST3 and physical
hardware verification still pending. The follow mechanism runs while the
editor is open; existing host automation behavior with the VST editor closed
is retained, not newly verified.


## V052.md

# v0.52 usability increment
Based on v0.51. Performance layer enable is a clickable heading lamp; bank and slot are dropdowns; pan displays L/C/R; pan, detune and transpose have centre detents and double-click reset to zero. Browser and editor mode buttons have distinct names. Unknown references are still unresolved (no guessed bank decoding). Existing live edit safety retained. 39 portable C++ tests pass; JUCE GUI/Windows compilation and hardware tests not run. Multiple-instance shared MIDI, Multi mode, project recall, named voice search, general parameter control redesign and undo remain outstanding.


## V053.md

# SY85 Studio v0.53 — Performance usability

16 December 2026. Built directly from the user-tested v0.52 Library source ZIP
(SHA256 2d5ff8e0d459ed8a08d1a6c4d6bb50cb445574c52d9056981471844ded536e7b).
The original source baseline is not modified. The bridge, processor, session
serialization, MIDI allowlist, Performance format proof, live parameter codec,
audio routing and dry PCM engine remain unchanged.

## Improvements
- Layer A–D headings use a custom vector-rendered circular lamp with an
  approximately 24x26 logical-pixel click area, no symbol or text glyph.
  Green = enabled; dark = disabled; keyboard focus and mouse hover are visible.
  The state only changes after the existing snapshot edit callback accepts it.
- Key Low/High show Yamaha note names (C-2 through G8, MIDI 60 = C3).
  Type C#2, Db2 or a MIDI note number in the value box; invalid text does not
  change the setting. Note/velocity lower limits double-click to minimum;
  upper limits double-click to maximum.
- Pan displays L31 through C through R31, including unchanged centre values.
  Type L10, C, R10 or a signed value. Transpose displays signed semitones
  (+12 st, -12 st). Fine Tune is signed in the actual hardware steps (-7..+7).
  Yamaha describes the maximum tuning displacement as about two cents, so
  this release deliberately does not mislabel steps as cents. Centre markers
  and double-click-to-zero are retained; valid small values remain available
  via direct entry. No pan wire range or mapping is changed.
- A compact four-lane coloured key-range overview occupies existing Performance
  panel space. Drag either endpoint to adjust the corresponding limit.
  Clicking the interior changes nothing; endpoints cannot cross. The overview
  cancels a drag on an external snapshot replacement or busy state. Disabled
  layers are dimmed but remain editable. This is a chromatic pitch-range
  graph, not a playable piano keyboard or MIDI activity display.
- Bank/voice dropdowns display named internal factory references, for example
  A3 - SP SawSt. These are not the actual user-renamed contents of SY85 memory.
  Unmapped packed bank references retain their raw bytes and do not become
  writable; no inferred names or guessed card/internal mappings.
- FX routing dropdown uses Off, Serial, Parallel (0, 1, 2). FX algorithm
  summaries open the existing named editor rather than show disabled generic
  integer sliders. Routing remains a local staged edit requiring explicit
  Send to Edit Buffer.
- Separate Voice and Performance editor tabs, Browser and Librarian; selecting
  an editor tab from Browser closes the Browser without transmitting a mode or
  program change. Original panel height/scale logic remains.

## Bank investigation and next capture
The screenshot of BR Stab showed three disabled bank/slot selectors (A/B/C)
and a fourth internal reference. v0.52 displayed the low two bits as an
internal bank number even where the full packed bank reference failed its
internal-only guard. This was misleading. v0.53 shows e.g. Unmapped 00:08
(where 00:08 is an illustrative value, not a measured value from BR Stab).
Each successful Performance receive now logs all four bank and voice-byte
pairs and whether the bank is recognised. For a definitive interpretation,
please select BR Stab, click Receive Performance with MIDI diagnostics open,
then provide the four Layer A/B/C/D diagnostic lines and optionally Save patch
SYX. No write is necessary. The supplied owner's manual distinguishes internal
and card references but does not establish which raw values occur in your
specific Performance.

Manual evidence: Yamaha SY85 Owner's Manual Feature Reference pp. 14–18
(voice assignment, pan, pitch shift, fine tune and note range), MIDI Data Format
Performance common/layer table pp. 8–9 (effect mode, packed bank, key limits).
JUCE Slider text formatting and updateText signatures checked against current
class documentation: https://docs.juce.com/master/classjuce_1_1Slider.html .
No JUCE runtime build was available in this environment.

## Test on Windows
1. Close Ableton and standalone, back up your source, extract v0.53 into
   the project (all Source and Tests included), and run:
   powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
2. Receive a Performance. Verify layer lamps show clean circles and toggle just
   the correct layer; observe the app and synth. Test receiving new values from
   the hardware. If the Performance is local/unverified, confirm that edits
   remain local, then receive/verify before explicit sending.
3. Confirm centre pan reads C, left/right values L/R, C-2/G8 endpoints, middle
   C = C3, shift units, and that double-click and direct entry work.
4. Drag the edge of each key-range lane; note low/high and hardware readback
   should agree; crossing endpoints must be prevented. Check with diagnostics
   visible and at smaller window scales; FX parameter page remains accessible.
5. Select a different internal patch on the synth, verify automatic follow,
   and confirm no unexpected TX program selections or permanent writes.
6. Send the bank-reference diagnostic lines for the unresolved Performance.

## Verification boundary
Linux C++20 portable tests and static source checks only. Windows/JUCE compile,
actual scaled rendering, input handling, Ableton and hardware verification
remain pending; see V053-tests.txt. The original MIDI and audio engine remain
unchanged. Multi-instance coordination, 16-part Multi mode, true per-instance
hardware recall, undo/redo, solo/mute, and searchable real hardware voice names
are not part of this increment.


## V054.md

# v0.54 — stable editor viewport
Derived from v0.53. Window size changes only on construction or manual/host resize. Header, transport and LCD stay fixed; the content below them scrolls vertically. Scaling depends on width, not the selected panel. Diagnostics are an inline scrollable section at the bottom, automatically scrolled into view when opened. Unused space retains the chassis background. Existing MIDI and bank decoding logic unchanged.

40/40 portable tests passed. JUCE/Windows build and visual testing not performed. Separate diagnostics window, persisted window dimensions/zoom, bank decoding and multi-instance coordination remain outstanding.


## V055.md

# SY85 Studio v0.55 — independent three-panel workspace

## Lineage
The exact Library copy of v0.54 was recovered and ZIP integrity checked before editing.
SHA-256: `15e731c91fb8c464f56207747724eccac67d0f913f73eb13423eb4c54e775bd4`.
The ZIP contains the full application and previous release notes, not a fork or replacement implementation.

## Workspace
- Browser on the left, visible by default; compact two-line slot rows, search, bank/category/channel filters, previous/next, load and library controls.
- Performance and Voice form a separate persistent edit-mode group, in that order. Mode selection changes the editor context, not the hardware mode through an unverified command.
- LCD and central editor stay between the sidebars. Browser and diagnostics can independently be shown or hidden; neither replaces Voice/Performance. The outer editor size is unchanged by panel or mode selection.
- Browser and diagnostics have independent drag dividers. The central editor fills the remaining area and has vertical and (when needed) horizontal scrolling to preserve readable controls. The Browser list and diagnostic settings/log scroll independently. An explicit manual window resize remains supported. Initial window is 1400 x 740 logical pixels, capped to the primary display's usable area.
- No normal Hardware Mode badge. Native sample audition still displays its status and Return to hardware, and the connection/live-edit status remains visible.
- Patch actions menu offers Receive Current Voice or Receive Performance, Send to Edit Buffer, Import SYX, and Save patch SYX. Existing action readiness checks remain in place. An async menu cannot dispatch Send if the patch snapshot changed while the menu was open. No new hardware store or auto-transmit command.
- The right diagnostics pane retains routing, ports, MIDI setup/reconnect, Follow synth, Auto EXIT, manual Remote EXIT, exit delay, and Voice parameter selection/value. It includes Pause/Resume, Copy, Clear and RX/TX visibility buttons. Other status messages are always retained. Log history is per editor, bounded at 100,000 characters or 2,000 entries; oversized individual entries are visibly truncated. Pausing freezes the display while collection continues. Hidden diagnostics continue collecting.
- Window dimensions, sidebar visibility and desired sidebar widths are remembered separately per processor instance while it exists (including closing and reopening the VST editor). They are **not** written to Ableton project state or saved across standalone application restarts in this release; the existing patch state format remains unchanged.

## Verification
- `python3 Tests/run_portable.py --jobs 5`: 41/41 portable C++20 tests passed, including WorkspaceLayoutTests.
- `python3 Tests/check_v055_ui.py path/to/SY85Studio_v0.54.zip`: exact lineage / critical MIDI method comparison and UI source integration passed.
- TX allowlist, hardware follow, voice readback, v0.53 usability and branding source checks passed. See V055-tests.txt.
- No Windows MSVC/JUCE, graphics runtime, host/VST3 manifest, ASIO or physical SY85 testing was possible in the Linux environment (no JUCE SDK or CMake installed). No Windows executable is supplied.

## Windows test checklist
1. Extract this ZIP over a backup/fresh working directory. Build using the usual command
   `powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install`.
2. Open standalone. Browser starts on the left, diagnostics starts hidden, mode tabs show Performance then Voice. Record external window width and height; switch both modes and click Browser and MIDI diagnostics repeatedly. Size must stay constant. Drag each divider; check the center, Browser list, and diagnostics scroll independently. Check at small and large window sizes; if central content exceeds the viewport, use its horizontal scrollbar or hide one sidebar.
3. With a connected synth, select voice and performance slots from the Browser; verify auto-readback and that both editor modes remain accessible. A mode tab alone must not send a hardware program or mode change.
4. Display MIDI diagnostics; play notes, twist modulation wheel, change patches; check RX. Test Pause/Resume, Copy, Clear, RX/TX buttons and hidden-pane collection.
5. In Patch actions, verify Receive (correct context) and Send to Edit Buffer. Import a patch offline and confirm it is not sent automatically. Retest known hardware live controls, including cutoff, pan and Performance sliders. Do not write permanent hardware memory.
6. Open a VST editor in Ableton, resize it and collapse a panel. Close/reopen that same instance; the workspace preferences should remain. A second instance starts with its own preferences. This does not implement multitimbral hardware coordination.

## Outstanding
Unresolved/unverified performance layer bank references (including reported External / unknown values) remain unchanged. Shared multi-instance MIDI/edit-buffer ownership, persistent project UI settings, verified hardware mode switching, additional PCM and hardware tests remain separate work. No native effects, ROM content, card manufacture, or SY55 changes.


## V056.md

# v0.56
- Reserve both sidebar slots regardless of visibility; centre LCD and editor bounds stay unchanged when toggling either panel. Dragging a visible divider and manually resizing remain intentional geometry changes.
- Layer switch clicks on a live, verified Performance use the existing edit-buffer bulk transfer and remote EXIT sequence instead of relying on the packed voice-number parameter alone. Yamaha SY85 MIDI Data Format, Performance layer table p. 9, PFM$LY$VNUM parameter 1 bit 7. No volume muting or permanent store. Other live parameters retain their existing transport. Offline changes remain staged and are logged as such. The full edit-buffer transfer is a workaround, not a hardware-verified fix; it may briefly interrupt playback and includes the current staged Performance. Hardware readback and Windows GUI compilation remain unverified.
- Portable tests cover all four switch directions, unchanged voice assignment, edit-buffer-only transmission and invariant centre geometry across all visibility combinations.


## V057.md

# SY85 Studio v0.57

Full source release based on v0.56, SHA-256 fc0a7b2b13e19c9dab4641bf81bb716d236be3ae699ddc5d48b34f4d4a23ffce.

## Windows build
Extract into a clean project directory. In PowerShell run

    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install

## What to check
- Toggle Browser and MIDI diagnostics in all four combinations. Each panel adds or removes its width and divider. The toolbar, LCD and eight faders share the same central width. Manual window resizing changes zoom. Initial zoom allows space for both default panels. Standalone tries to anchor the centre within the display. Ableton owns VST3 window placement and may constrain resizing.
- Switch between Performance and Voice. Select Librarian to fill the centre with bank controls and a scrollable list. Add current patch uses the active mode. Load to edit buffer, double-click and Enter request a hardware load when connected. Use Save library to persist local banks. Sample Tools is a separate Voice workspace. Click the active utility again or select an editor to return.
- With Follow synth on in an empty session, the editor requests the current mode's edit buffer once after 600 ms of idle MIDI availability. It does not change the hardware mode. In standalone JUCE settings mode, routing availability alone cannot confirm physical ports, so this is a single probe. A missing reply requires Patch actions > Receive or a hardware program selection. Existing retained, staged and recalled patches skip the probe. Automatic readback does not issue Remote EXIT. An unsolicited Voice cannot replace an existing Voice.
- Reopen a saved Live set and check that a retained patch stays local. Check the MIDI log before sending. The existing v0.56 live Performance lamp workaround still sends the complete Performance edit buffer on a verified live click. It may interrupt playback. No permanent store operation was added.

## Verification
Run from the project root on a C++20 Linux system with Python 3 and g++.

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v057.py
    python3 Tests/check_v057.py /path/to/SY85Studio_v0.56.zip
    python3 Tests/check_tx_gate.py
    python3 Tests/check_voice_readback_ui.py
    python3 Tests/check_hardware_follow_ui.py
    python3 Tests/check_v053_ui.py
    python3 Tests/check_v055_ui.py

The optional ZIP comparison checks the exact archive digest. The older UI scripts' no-argument checks now cover the current switch and viewport behaviour. Historical optional lineage arguments apply to their original versions only.

See V057-tests.txt for the portable results and source checks. JUCE compilation, Windows x64, VST3 host behaviour, ASIO and hardware response remain untested. No prebuilt binaries are included.


## V058.md

# SY85 Studio v0.58

Based on the original v0.57 ZIP with SHA-256 82f7df7612b8efa729f4d860cba82cd2b01d194dd44623568ce837b6999db487. See BUILD.md for the Windows build.

## Performance editor

- Each layer now has one Key range and one Velocity range. Drag the left or right grip, click a value to type it, or double-click a grip to reset that endpoint. Up selects high, Down selects low and Left/Right step the selected limit. Type notes like C#2 or MIDI numbers. Middle C is C3. Equal endpoints work. Crossed text entries are rejected and drags stop at the other limit.
- Active letters, header accents, lamps and overview bars share a palette. Disabled lanes are blank with grey letters. The sliders retain the underlying limits. The overview edits active layers only.
- CO Dream layer B now resolves to SP Space, factory bank 2 A2. The two factory SYNTH_ALL sets agree on the voice name. The 110S restore uses 00:10 through 00:13 for 202 layer references. Of those, 201 have matching performance names, bank numbers after subtracting 0x10, and voice fields in the other factory set. One slot contains different performances (CO Megin and CO Sabl2). The directory uses the original reference set. One voice name differs between the sets at zero-based normal voice index 247. Customised instruments may also have different names.
- This lookup preserves the flagged bank bytes. Those bank and slot selectors stay read-only. Other unknown banks still show as unmapped. There are no new transmission paths or permanent writes.

## Windows checks still required

1. In Performance mode receive CO Dream and check layer B, Factory 2 [00:11], A2, SP Space. Compare with the instrument if its user bank has changed.
2. In offline mode set equal key and velocity endpoints. Pull either grip away, type a valid note and try crossing the other limit. Disable and re-enable each layer. Verify the coloured lane disappears and returns with the saved range.
3. Toggle Browser and MIDI diagnostics in each combination while scrolled down. Repeat in Voice, Performance and Live. The window width changes as before. The editor batches synchronous layouts, retains the centre controls and caches the LCD and scroll body. Windows and Live can still trigger native redraws during resizing.

## Reproduce

From the extracted root with Python 3 and a C++20 compiler run

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v058.py ../SY85Studio_v0.57.zip
    python3 Tests/check_v057.py
    python3 Tests/check_v055_ui.py
    python3 Tests/check_v053_ui.py
    python3 Tests/check_tx_gate.py
    python3 Tests/check_voice_readback_ui.py
    python3 Tests/check_hardware_follow_ui.py

Omit the v0.57 archive argument to skip lineage checks. Optional checks with the original private archives and extracted SYNTH_ALL files follow. No restore data is included or sent.

    python3 Tests/check_factory_banks.py "SY85 Factory Settings SYSEX File.zip" "SY85_ROM_Ver_110S_Factory_Restore_SYSEX.zip"
    g++ -std=c++20 -O2 -UNDEBUG -ISource -IWave Tests/PerformanceTests.cpp -o pftest
    ./pftest Tests/fixtures/test.syx SY85_SYNTH_ALL.syx SYNTH_ALL_SY85_ROM_110S_Factory_No_Demos.syx

V058-tests.txt records Linux portable results. JUCE compilation, Windows GUI, Ableton VST3, ASIO and physical SY85 operation remain unverified.


## V059.md

# SY85 Studio v0.59

Opening height now uses the same geometry as the editor viewport. At 100% zoom the target is 852 logical pixels, including the full Performance mixer and the Voice effects page. A taller remembered height is retained where possible. Width and zoom behaviour are unchanged.

The primary display work area excludes the taskbar. The calculation reserves another 48 logical pixels for standalone window borders or 80 for host chrome. The existing 480 to 1600 editor height limits apply. A host may override the requested dimensions. A smaller display or stacked optional tools can still require scrolling.

Resize manually at any time. Changing modes and toggling side panels does not reapply the opening height. The previous version's MIDI behaviour is unchanged.

## Verification

See BUILD.md for Windows build instructions. Open the standalone editor on a large display and check that the bottom Performance buttons and Voice effects controls fit. Resize shorter and switch modes. Check Browser and MIDI Diagnostics preserve the new height. Repeat in Live and on a smaller screen where the centre should scroll.

Portable tests and source checks are recorded in V059-tests.txt. From the extracted project run

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v059.py ../SY85Studio_v0.58.zip

The archive argument is optional. Windows, JUCE, Ableton, ASIO and hardware were not exercised here.


## V06.md

Live cutoff uses the documented 11-byte normal voice parameter change, group 2 subgroup 0, parameter 139 (bulk index 179), value 0–127. Source: Yamaha SY85 MIDI Data Format, section 2.1.1 and appended table 1, normal voice. Device 1, Voice mode required. Manual Send still sends full edit buffer and may stop notes. Live updates remain opt-in, coalesced at 10 Hz. Hardware acceptance and sustained-note behavior untested. Restore original uses the live parameter path when enabled. Re-request voice to verify. Incoming short parameter messages are logged as unsupported with raw hex; no automatic echo.


## V060.md

# SY85 Studio v0.60

Based on the v0.59 source ZIP. See BUILD.md for Windows installation.

## Check the white flash

1. Launch the Windows standalone app. Open MIDI Diagnostics and look near the start for “Window renderer | …”. The editor requests a software or GDI renderer once after the window attaches, if available. Otherwise it keeps the available renderer. Software drawing can use more CPU. The app sets the window background to dark grey and asks JUCE to present pending paint work after the final resize and placement. This does not prevent Windows from repainting the whole window.
2. Toggle Browser and MIDI Diagnostics separately and together. By default the window still changes width and the centre retains its scale. Compare against v0.59 with the same monitor and scaling.
3. For a test without native resizing, select Patch Actions > Keep window width fixed on panel toggles. Enabling this reserves both sides once. Subsequent toggles show or hide only the side controls, leaving empty space for hidden panels. Manual resizing and divider dragging still adjust bounds. The option lasts for the processor instance and is independent of saved patches.
4. Repeat in Ableton. The fixed-width option is also available there. The standalone renderer and background changes never target the host.

If the flash remains, record the renderer line, which panel and whether fixed width also flashes. The root cause is unconfirmed until tested on Windows.

## Reproduction

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v060.py ../SY85Studio_v0.59.zip

The ZIP argument is optional. V060-tests.txt contains portable C++20 results and source checks. Windows, JUCE compilation, ASIO, hardware and Live testing remain outstanding.


## V061.md

# SY85 Studio v0.61

Full source update from v0.60. See BUILD.md for Windows instructions.

Browser and MIDI Diagnostics each have a dedicated opaque parent. With the new default, the side controls already have bounds before opening. Toggling changes visibility locally and leaves the instrument, viewport and native window geometry alone. Hidden sides keep their space with a small reopen button. Patch Actions > Resize window with side panels restores the previous compact behaviour and may trigger native redraws. This preference lasts for the processor instance. Scrollbar space is now used only when required in the instrument and diagnostics. The toolbar rule ends at the centre section.

## Windows verification

Open Performance and scroll if desired. Leave Resize window with side panels unchecked. Enable Patch Actions > Trace panel repaints in MIDI diagnostics. With the synth idle, toggle Browser and MIDI Diagnostics individually, waiting half a second between clicks. Reopen diagnostics to see entries made while it was hidden. Check the centre stays still, the scroll position is retained, the dark strip is gone and no white frame appears. Try Voice and a VST3 instance in Live too.

A trace starts at a toggle and samples until the first timer tick at least 300 ms after the last toggle. The expected idle result is zero resize events, centre paints and body draws. Centre paints count editor paint clips intersecting the middle pixel. Body draws count calls to the scrolling instrument's background painter. These counters cannot detect every OS compositor frame or distinguish unrelated MIDI updates. A nonzero count is useful evidence. The trace is off by default.

## Portable verification

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v060.py
    python3 Tests/check_v061.py ../SY85Studio_v0.60.zip

The optional ZIP argument checks lineage. V061-tests.txt records the results. Windows JUCE compilation, on-screen behaviour, Ableton, ASIO and hardware remain untested.


## V062.md

# SY85 Studio v0.62

Based on the user-tested v0.61 archive. The new default is Patch Actions > Fill available space. Hiding Browser or MIDI Diagnostics gives the main view that panel's width and divider. Hiding both gives the main view the full width between margins. The toolbar stays anchored. Zoom, height and native window bounds stay unchanged during these toggles. Controls move or grow inside the window, so centre paints and body draws are expected. The panel trace should show zero editor resize events during an ordinary toggle.

Choose Keep centre fixed for the v0.61 layout with reserved space. Resize window with side panels switches to native resizing, which may flash. These choices last for the processor instance.

## Windows check

Close Live before installation. Save standalone edits before closing the app. From the extracted project root in PowerShell run

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force; powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install; if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

Open Librarian and hide both side panels. Check that the list reaches both margins. Open each panel in turn, then repeat in Performance and Voice. Check for a white flash, stable toolbar positions and unchanged font size. Repeat in Live after installation.

## Portable checks

    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v062.py ../SY85Studio_v0.61.zip

The ZIP argument is optional. The geometry test checks all four visibility combinations across zoom and divider widths. V062-tests.txt includes source checks and portable results. No Windows build, JUCE rendering, ASIO, hardware or Ableton tests were run.


## V063.md

# SY85 Studio v0.63 — Multi mode (first hardware test)
Based on the exact v0.62 archive. Voice, Performance, panel expansion and existing VST/standalone routing are retained. Multi is a third dedicated editor, not a sequencer editor.

## Use
1. Save and close the previous standalone and Live project before rebuilding. Select an unused/backup Song on the SY85; press SONG and MULTI EDIT. Do not change the hardware Song while connected.
2. Click Multi in Studio. Choose the **same** Song 1–10 and check Matching Song selected. Click Receive Multi. A matching valid MU reply enables live edits. This request does not change the hardware's mode or select its Song.
3. Start with channel 1 volume and channel 2 pan, then assign internal voices or performances, toggle part enable, adjust fine tune, transpose or FX source/send. For patch pan choose VCE. FX source Patch inherits the patch's send; Multi enables send level editing. Factory patch names are reference names, not actual user-memory names.
4. In Ableton, use a single controller instance and route independent MIDI tracks to the same physical MIDI output, on channels 1–16. Route the SY85 stereo audio return from the UMC404HD. The SY85's polyphony and effects are shared. Do not create sixteen competing bridge clients. 
5. Save the Live project; the exact MU snapshot, last mode and existing Voice/Performance snapshots are retained. On opening, Multi is offline. To restore its supported mixer controls, select the matching Song and confirm it on the panel, then click Apply saved mixer. This first reads the specified destination Song; only differing mixer parameters are queued. It does NOT write Song bulk data, the sequencer, shared FX algorithms, track channels, tempo, names, or underlying Voice/Performance patches. Hardware's output-routing bits remain intact. Back up custom patch banks separately.
6. Go offline before switching hardware Song, changing MIDI routing, or closing the editor. Hardware mode changes cannot reliably be inferred from the MU dump (it is a numbered memory request, not a current edit-buffer request). External observed program selections invalidate live authority.
7. Patch actions can export the local MU snapshot as SYX, or import a single supported MU file offline. There is no automatic transmit on opening a project or file.

## Build
Save work and close Ableton before updating. In PowerShell at the extracted project root:

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force; powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install; if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

## Wire evidence and limits
Yamaha *SY85 MIDI Data Format*, revised wire table: pp. 3–4, 6–7 (https://usa.yamaha.com/files/download/other_assets/0/317140/SY85E3.pdf). MU Song addresses 0–9, header LM  0065MU, data starts byte 32, wire table instrument start 94, 16 instruments × 10 bytes, total 288 bytes. The original printed manual's shorter memory-layout table differs in common FX offsets. Parameter group 0 with subgroups 1–16. Packed bank/program bits and signed-center tune/shift, Pan source and effects source are preserved. The 1995 Sound On Sound SY85 mixer articles independently corroborate the part addresses, bank/program pairing and value ranges: https://www.soundonsound.com/techniques/creating-cubase-midi-mixer-map-yamaha-sy85-part-2 .
No MU bulk write is permitted by the native bridge; parameter messages are limited to documented instrument subgroups/values; common and sequencer parameters are excluded. The raw readback must match checksum, device, expected slot, wire length and timeout. If your hardware returns a different length, use MIDI diagnostics to copy the raw MU reply for analysis. No actual MU hardware dump was available here: portable fixtures are synthetic, not a proof of hardware operation. No JUCE/Windows build, real MIDI, ASIO or Ableton test was possible in this environment. Shared effect algorithm editing, automation exposure for Multi controls, automatic capture of all dependent patches, multi-output audio routing, and direct hardware Song selection remain follow-up work.

## First test checklist
- Receive a spare Song and verify the name, all 16 displayed part assignments and mixer values against the front panel.
- Compare one channel's volume, pan, transpose and tune on the front panel; report any discrepancies.
- Verify Voice vs Performance labels against the hardware; test bank/program selection only after readback matches.
- On an unused Song, test channel 1 and 2 separately in Live. Save, reopen and verify no MIDI is sent on recall; explicitly apply and compare.
- Repeat Voice/Performance and side-panel toggle tests from v0.62.


## V064.md

# SY85 Studio v0.64 — Multi verification and project patch dependencies

Exact parent: SY85Studio_v0.63.zip, SHA-256
`92727479728c9c719591595c2b08e058f818d9d868e139ed0327aacd0ba9fa8f`.
Voice, Performance, PCM audition, audio return, ASIO configuration, side-panel reflow and the v0.61 renderer are retained. No Song sequencer editor, factory sample/ROM payload or native effects are included.

## Windows build/install
Save open work. Close Ableton Live before installing; use the command from the extracted v0.64 root in PowerShell:

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force; powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install; if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

For a separate JUCE directory, add -JuceDir and the appropriate path. Save work before force-closing the old standalone. The helper is deployed by Build.ps1. If Windows rejects the plugin build, copy the actual compiler error rather than editing the source blindly.

## Ableton workflow and first Multi hardware validation

Use one Studio instance on an audio track receiving the SY85 stereo outputs via the UMC404HD. Use sixteen individual Live MIDI tracks, assigned directly to the same hardware MIDI output on channels 1 through 16 as required. Sequence in Live, not the SY85. The Multi table's fixed row numbers correspond to MIDI channels; routing is not channel-remapped by Studio. The controller does not create sixteen independent audio outputs or sixteen bridge clients. Avoid Live clip bank/program automation while editing Multi: an external selection can change an assignment, and direct DAW-to-hardware messages on separate tracks are not necessarily observed by Studio.

1. Back up your synth and select a spare Song on the SY85. In SONG/MULTI EDIT, choose the same number in Studio and explicitly check Matching Song selected. Click **Receive Multi**. Compare the displayed name, assignment, enabled state and mixer values with the front panel first. No automated Song selection is attempted.
2. Test channel 1 volume and channel 2 pan with separate MIDI notes from Live. Test channels 16 and 1 to verify that neither is accidentally addressed as the other. Change one setting on the synth and check whether Studio receives the corresponding parameter. Test patch and bank choices only after the layout matches. Internal drum voices (H8) do not expose tune or transpose editing; patch-derived FX send levels are disabled.
3. Wait for live edits to finish queuing, then press **Verify mixer**. Studio requests a fresh numbered MU dump and compares all supported mixer controls against the local snapshot. It *does not* overwrite the saved mixer or send mixer changes. The verification ends offline, retaining the local values. Mismatches appear in MIDI Diagnostics as channel, field, saved and actual values. Dormant patch-derived send, dormant drum shift/tune, patch-derived pan's dormant position, individual output routing and non-mixer bytes are excluded from the comparison. A numbered MU reply is not proof that the currently selected hardware Song matches the requested address, nor that patches in slots are the expected sounds. Physically verify the current Song and front-panel settings.
4. For recall: save the Live project, close it, change some mixer settings on the spare hardware Song, and reopen the project. Studio must remain offline with the saved snapshot. Check Matching Song selected only after manually selecting the correct Song. **Apply saved mixer** reads the destination first and queues differing supported instrument parameters only, preserving the destination's routing bits and shared Song data. Unsupported/external assignment changes are refused. Verify the result as in step 3. Never assume transport submission is hardware acknowledgement.
5. While a read is pending or live editing is active, change an observed bank/program selection and confirm that Studio cancels authority, clears unsent commands and requires fresh Song confirmation. Disconnect/reconnect MIDI during a read and repeat. Check that opening a different project cannot replay an old pending edit. Note that already transmitted messages cannot be recalled, and a Song/mode change not broadcast by the hardware remains undetectable.
6. Check the Voice/Performance functionality and hide/show both side panels from Patch Actions in standalone and Live. The renderer and outer/window/centre reflow implementation have not changed since the exact v0.63 baseline.

## Dependencies: save the patch data alongside the mixer

A Multi references patches at internal memory slots; a saved MU is not a backup of the sounds occupying those slots.

- On your SY85, save a **SYNTH ALL** MIDI SysEx backup of your own patches, or collect its addressed VC (Voice), DR (Drum Voice) and PF (Performance) records into a SYX file. Use the SY85 MIDI Utility bulk dump and your existing MIDI capture tool. This is a read/backup workflow, not a restore to hardware.
- In Studio's Multi view, open **Dependencies > Import SYNTH ALL / patch backup (.syx)** and select the user-owned file. The transaction is local. The importer requires complete checksum/count-valid Yamaha frames and exact internal addresses (hardware bulk memory code 0, 3, 6, 9; slot 0–62 voice, 63 drum; 0–63 performance for INT1/2). It accepts normal Voice 239- or 240-byte variants. It retains all addressed patch bytes verbatim and excludes the valid System frame in SYNTH ALL. Other unaddressed, unsupported or corrupt inputs are rejected, rather than partly imported. Maximum 512 KiB and 1,024 records.
- The controls' patch names now show `[B]` for a unique embedded archive candidate, `[F]` for factory reference, and a conflict label when distinct records claim the same slot. None proves actual hardware memory contents.
- Export a **dependency report (.txt)** to list each of the 16 channel references, including disabled parts, missing and ambiguous backups, and supported Performance layer references. The report includes disabled layers, unresolved external banks/alternate Performance bank bytes, non-preset/unknown waveforms and undecoded drum key wave references. Normal 239-byte voice waveform references are decoded; alternate 240-byte voices are backed up but their waveform dependencies remain unresolved.
- Save the DAW project to embed the exact patch archive with the mixer. Reopen to recover it offline. You can export the embedded patch backup independently, or remove it from the project (no MIDI is transmitted). The original SYNTH ALL file should also be kept separately. A backup may be imported or replaced irrespective of whether a mixer is loaded.
- Patch payloads are **never** sent by dependency management or Apply saved mixer. Restore user-owned patches to their original slots separately if necessary, with a deliberate, externally managed backup/restore workflow. There is no automatic permanent write or card or PCM restore. This is not full sound portability.
- Projects without an embedded archive keep the v0.63 binary state format. Projects containing the new archive use a versioned bounded outer block; keep v0.63 projects/backups if downgrading, because older versions cannot read this new block.

## Verification

Portable regression:
    python3 Tests/run_portable.py --jobs 6
    python3 Tests/check_v064.py path/to/SY85Studio_v0.63.zip

Optional with CMake and a C++20 compiler:
    cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-core --parallel
    ctest --test-dir build-core --output-on-failure

This release was tested using the direct g++ C++20 portable runner (43 test targets). Source-level guards compare the original renderer/centre layout, transport allowlist and non-Multi modules directly with v0.63. Both existing user-owned SYNTH ALL variants were checked locally, but their bytes are not part of the distribution. The portable MU/PF fixtures used in the new dependency tests are synthetic and are not hardware captures. CMake and JUCE were not available in this Linux environment; the Windows x64 standalone, VST3, ASIO, Ableton project behavior and actual hardware readback are **not verified**. Multi host automation, automated patch acquisition and shared Song effects editing remain follow-up work.


## V065.md

# SY85 Studio v0.65 — Fixed centre, compact side panels

Exact parent: SY85Studio_v0.64.zip (SHA-256 `cc44d5a75337d53c2938f81d906447a63b2d84cb9268d12f13ccf72b4f32d74a`).

## Corrected behaviour
The centre no longer fills the space left by a hidden Browser or MIDI Diagnostics panel. That mode has been removed. The default is **Patch Actions > Fixed centre - resize window**:

- Browser and MIDI Diagnostics independently occupy their own width.
- Hiding a side reduces the total window width by that side's width and divider. Showing it adds only that side's width and divider.
- The instrument's logical width, zoom, height, LCD, viewport and control sizing stay constant through these transitions. Changing the outer window size manually can still change the centre zoom; opening and closing wings cannot select the expanding-centre mode.
- The standalone window tries to preserve the centre's screen position subject to screen edges. No empty side space is left in compact mode.
- For a host that refuses plugin window resize, or if native Windows resizing still flashes, choose **Fixed centre - reserve side space**. This keeps the entire window size unchanged and uses the existing reserved-wing placeholders. It does not expand the centre.
- The previously user-tested Windows renderer-selection code, buffered surfaces, MIDI/SysEx, Voice, Performance, Multi and backup handling are unchanged.

## Build/install
Save work and close Ableton Live, then open PowerShell in the extracted root:

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
    if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

## Windows validation
1. Start the standalone, verify version 0.65, open Performance, and enable Patch Actions > Trace panel repaints in MIDI diagnostics.
2. Toggle Browser and MIDI Diagnostics independently, including both hidden and both visible. Verify that the width of each Performance layer, the LCD and the centre viewport stay identical. The outer window should change width without leaving empty side panels. Check for any white-frame flashing.
3. Repeat in Voice and Multi and after manually resizing the window. Check the trace: the centre pixel width should be constant, while outer width changes. Repeat in Ableton Live. The trace includes centre and actual outer pixel dimensions.
4. If an Ableton host refuses the requested width or native resizing flashes, select Fixed centre - reserve side space, which uses visibility-only changes. A host-enforced actual resize can still affect the view; physical Windows/JUCE rendering and host responses cannot be tested here.

Portable verification: `python Tests/run_portable.py --jobs 6` and `python Tests/check_v065.py path/to/SY85Studio_v0.64.zip`.
The geometry regression exercises all combinations of wings, scales, divider widths, both reserved and compact modes, and 1,000 successive toggles. The source comparison confirms the exact parent, unchanged processor and MIDI paths, and unchanged renderer setup. Windows/JUCE build and appearance remain unverified.

See V064.md for Multi mixer and dependency verification workflow. No permanent writes, automatic patch restore, ROM payload or sequencer editor have been added.


## V066.md

# SY85 Studio v0.66 — Isolated instrument surface and centred title

Parent: exact v0.65 (SHA-256 d1de96a0916f2805357ee4aecc569512430d665c403c607c85f1e10605375f38). This is a UI-only follow-up to the maintainer's v0.65 Windows screenshot and report: diagnostics framing, full redraw during toggles, and title centred over the whole window.

- The instrument's header, status, LCD, main viewport, library and sample page now live on one independent opaque, buffered component. Their bounds are relative to that surface. A wing-only operation of unchanged scale/height returns before laying out any centre child. Showing the right wing does not move the centre surface; opening the left wing moves only the centre surface as a unit (window position compensates as screen bounds permit).
- Diagnostics has retained buffered content, matching graphite palette, recessed frame, header and log-control separators, readable muted log text, consistent insets and an empty-log message. Opening it does not rebuild the log unless pending changes require it. Its layout is retained across visibility-only changes, but invalidated when routing or edit-mode geometry changes while hidden.
- The standalone JUCE-drawn title uses the actual centre surface midpoint in window coordinates, clipped symmetrically to safe title space. Native OS title bars and Ableton/host-owned chrome are intentionally not changed. No global LookAndFeel changes.
- Removed the synchronous full-peer repaint flush from wing toggles. Preserved v0.65's one-time software-renderer selection and fixed-centre sizing. OS-level damage on a physical window resize can still repaint cached pixels; Windows-specific visual behavior requires the user's test. On a screen edge, the outer frame may move to remain visible.
- This release deliberately separates the rendering fix from the upcoming layer voice browser/preview work, to avoid changing MIDI while validating the window behavior.

## Build in PowerShell (close Ableton before install)

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
    if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

## Windows test

1. Open Performance, hide both side panels. Show/hide Diagnostics several times. Check that controls/LCD maintain size, the title remains directly above the midpoint of the instrument, and the Diagnostics frame aligns and doesn't cause a full instrument redraw.
2. Toggle Browser, then Diagnostics; repeat with both wings open and in Voice and Multi. A wing at the screen edge may force the overall window to reposition.
3. Close Diagnostics, switch mode, reopen. Verify appropriate controls for that mode. Check RX/TX filters, Pause/Resume, Copy and Clear.
4. Use Patch Actions > Trace panel repaints in MIDI diagnostics. Report traces plus whether any visible full-window flash remains. Cached pixel presentation on native resize is different from centre child redraw; a button state change may still invalidate a small centre region.
5. Check manual resize and the reserved-wings fallback. In Ableton, verify centre geometry; host caption is outside plugin control.

## Test evidence

Portable: 43 C++ test targets and 8 Python unit tests; exact parent and UI/MIDI source checks in Tests/check_v066.py. See V066-tests.txt. Windows/JUCE build, actual renderer and standalone title appearance not run in this environment. No hardware test needed for the UI-only source delta, but do verify the normal connection/mixer workflow on the Windows build.

No changes to processor state, bridge safety, Voice/Performance/Multi MIDI paths, Song selection or permanent writing. No ROM payload, native effects or sequencer editor.


## V067.md

# SY85 Studio v0.67 — Windows paint transaction and layer-reference reassignment

Exact parent: SY85Studio_v0.66.zip SHA-256 e0ec3e57de83bd8de07514bcc5ea3d99e646af6482707aab74ac1c71eb74e984.

## Standalone window

the maintainer's v0.66 test confirmed that the title follows the centre instrument, but opening Diagnostics still exposes a white frame, and toggling Browser repaints the window. The fixed logical centre and software renderer are retained. The desktop standalone's own Win32 peer now has a scoped background-erase override and a guarded redraw batch for actual compact-wing size/position changes. The batch suppresses intermediate native drawing, commits JUCE layout and title alignment first, then requests a final redraw without the native background erase. The redraw state is restored by RAII. Hidden/minimized windows, other processes/threads and Ableton host peers are excluded. Reserved-side mode still has no native resize.

This targets the intermediate white erase/frame, not the Windows compositor's requirement to present an updated native surface after resizing. Cached centre components are still retained and wing-only layout returns before laying out those children. A left-wing resize can still require one final native surface composition. Windows/JUCE testing is required to determine whether any flash remains; if it does, a detached/owned wing design (no centre peer resizing) is the next architectural alternative rather than further speculative cache tweaks.

Diagnostics uses the original warm amber log foreground again, including existing messages when rebuilt. Other v0.66 diagnostic framing and title behaviour remain.

References for native paint transaction: Microsoft Learn WM_SETREDRAW and RedrawWindow documentation:
- https://learn.microsoft.com/en-us/windows/win32/gdi/wm-setredraw
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-redrawwindow

## Performance layer B

The received CO Dream layer B bank is 00:11. v0.66 treated 00:10..13 as known factory directory references but locked both selectors; that was independent of layer enablement. The SY85 MIDI data format lists PFM$LY$VBNK low bits for bank and additional separate memory/reserved bits; the captured 00:10..13 encoding is observed, not assumed to be a verified live parameter bank protocol.

- The four known references now enable both dropdowns on a valid editable Performance. Internal bank selection explicitly replaces the reference with 00:00..03, including replacement of 00:11 by 00:01 when choosing Internal 2. Other layer data and packed voice/layer switch flags are preserved.
- Selecting another slot in an observed reference preserves the original complete bank bytes and changes only its slot and checksum. Unknown/unmapped bank encodings are still read-only. Neither receive, UI refresh nor project recall normalizes any reference.
- The live-stream rule refuses local alias bank/slot changes and disarms live editing pending explicit Send to Edit Buffer. This avoids speculative live bank/slot packets. Existing verified edit-buffer transfer remains the only route to apply these staged changes; no stored-slot writes. Normal layer balance/volume/enable edits retain the existing policy. A local staged edit is clearly marked, and factory names remain references.

## Build in PowerShell (close Ableton before installing)

    Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
    powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
    if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }

## Verify on Windows / hardware

1. Open v0.67, then repeatedly toggle each side and both sides. Check that Diagnostics no longer exposes a white frame and Browser does not show a blank/rebuilt instrument. Title should remain above the centre. Check the diagnostic entry "Window paint boundary | erase suppressed", and the software-renderer entry. If flash persists, note whether it happens at the right edge or across the whole display.
2. Use the existing Patch Actions > Trace panel repaints feature. Resize manually and test the reserved-side mode. Ensure VST3 host behaviour was not changed by native standalone code.
3. Receive CO Dream from hardware. Confirm A/B/C/D bank/slot selectors all enabled for the supported references. Choose a different B slot while keeping 00:11; the inspector must show local edits. Explicitly use Send to Edit Buffer; then receive actual Performance and verify layer B slot, bank bytes, layer switch and other controls. Repeat by explicitly choosing Internal 2. Do not use STORE. Re-select the original stored CO Dream to revert.
4. Ensure any unknown bank reference remains read-only. Check amber diagnostics text.

Portable C++ tests: 43 targets passed, including exhaustive alias-assignment checks for all four recognized banks and all 63 slots, preserving bytes, allowing only verified edit-buffer traffic, and disarming live parameter sends. Python unit tests: eight passed. Exact-parent source check passed (Tests/check_v067.py). V067-tests.txt contains the results.
Windows-only CTest windows_wing_paint was added to test actual native message handling on a private off-screen tool window, hidden-window safety, final geometry and redraw restoration. It runs on the user's normal Build.ps1 CTest pass; it is not a JUCE/compositor visual test. Windows/JUCE build, renderer appearance and hardware readback could not be executed in this environment.

The searchable layer audition browser is deliberately deferred until the renderer/reassignment issue is verified. Multi safety, Song selection, bridge allowlist and all permanent-write restrictions are unchanged.


## V068.md

# SY85 Studio v0.68 — independent standalone panels and layer state

## Verified lineage

Direct descendant of the user-built v0.67 source archive, SHA-256:
`c8a1c6aa883d7828fa250f6c902e93c0cd18e542fec82c144d4ca8bc1e6c82ba`.
No fork, ROM assets, new hardware writes, or sequencer editor. The processor
and guarded hardware send/readback code are unchanged.

## Changes

- Windows standalone defaults to independent, owned, opaque side windows.
  The browser and MIDI diagnostics align alongside the instrument; opening,
  closing or dragging either divider does not change the instrument's bounds,
  logical width, scale, or title position. Each pane retains its peer and
  controls while hidden. It follows the instrument during normal moves/resizes,
  hides on minimize, and has a close button. The main software renderer and
  existing opaque/cached centre are retained. The new pane renderer is selected
  before first reveal, with an erase guard when installation succeeds.
- The v0.67 recording contains six consecutive near-white right-side frames
  (about 200 ms at 30 fps, starting around 0.73 s) and a temporary horizontal
  shift of the instrument. This motivates avoiding native instrument resize
  entirely; it does not prove the exact source of the transient.
- When the available monitor area is too narrow for all three windows, a wing
  may overlap part of the instrument rather than move or resize the centre.
  Close it with its X or the instrument button. Patch Actions retains
  **Fixed centre - reserve side space** (zero main resize on show/hide,
  placeholders) and **Fixed centre - resize window** (v0.67 behaviour).
  In Ableton/VST3 only the embedded modes are available; no host window
  is subclassed, reparented, or resized by the independent-wing code.
- In Performance mode, all controls for disabled layers are disabled except
  the layer enable lamp when the snapshot is valid and not busy. Numeric edits,
  bank/slot changes, note/velocity ranges and range view gestures are guarded
  independently of visual state. Re-enabling restores editable controls
  subject to the original bank/format and busy restrictions.
- A received raw 00:11 bank reference previously displayed as
  Factory 2 [00:11] now displays Bank 2 (reference). The raw bank bytes,
  factory reference voice name and diagnostic tooltip survive unchanged.
  This is not relabelled Internal 2: 00:11 and 00:01 are distinct encodings,
  and their equivalence is not verified. Explicitly choosing Internal 2
  replaces the reference with the known internal-bank encoding under the
  existing staged-edit rules. Unknown bank bytes remain intact.
- Diagnostics retain the amber monospace text. Panel controls and log history
  are unchanged. Layer voice audition/preview remains a follow-up feature.

## Reproduce tests

From the extracted directory (Windows PowerShell):

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

Close Ableton before installing its VST3, and retain v0.67 for rollback. On a
portable C++20/Python environment, run:

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v068.py /path/to/SY85Studio_v0.67.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

See V068-tests.txt. 43 portable C++ and eight Python tests passed; the exact
parent/source checks passed. The Windows-only CMake test
`windows_wing_paint` now checks owned HWND assignment and owner's rectangle
during repeated wing visibility toggles. It was not executed here. This
environment cannot build JUCE/Windows x64, render the real Windows window,
run Ableton, or communicate with the SY85 hardware. No claim of a visually
verified flicker fix or hardware validation is made.

## Windows acceptance checklist

1. Open Performance, receive CO Dream, inspect A/B enabled, C/D disabled.
   Check all C/D controls inert, including value boxes and range drags; their
   lamps remain clickable. Re-enable C and confirm the controls become usable.
   Inspect B's Bank 2 (reference) tooltip with original 00:11; do not send
   anything just for this check. Selecting a different mapped reference may
   stage locally; no automatic unverified bank transmission.
2. Confirm Patch Actions has Independent adjoining panels selected in the
   standalone. With room on both sides, toggle Browser and MIDI Diagnostics
   independently and together. Main centre, title, size and position must
   not change. Use Trace panel repaints in MIDI diagnostics: expect zero
   editor resize events on toggles; normal status repaint is allowed.
3. Inspect first-show and repeated-show frames for any white blocks. Verify
   the side-pane X, populated patch list, diagnostic routing controls, RX/TX
   filters, amber text, copy/pause/clear, combo popups and divider drags.
4. Move the instrument, minimize/restore, and manually resize; pane geometry
   should follow. Test near a work-area edge and both panels on a small
   screen (overlap is permitted in independent mode). Switch to either
   embedded mode via Patch Actions and back. If native pane creation fails,
   toggle it off/on to retry or use reserve side space.
5. Check integration in Ableton VST3 with the original fixed-centre layout;
   independent panes are standalone only. Follow V064.md and V065.md to
   validate the 16-part Song Multi mixer, routing, readback, recall and
   dependencies against hardware. Song selection remains explicit;
   no Song bulk write is authorized.


## V069.md

# SY85 Studio v0.69 — fixed-edge docking

Direct descendant of the user-tested v0.68 source archive, SHA-256
`d9389b3c3607c88252afcf970d9d903e025804af6416ab4f03a49d94face256a`.

The v0.68 video shows the browser remaining at the left display boundary
while the instrument passes under it, and the diagnostics panel sticking at
the opposite boundary. This agrees with the source's monitor-area clamp.
v0.69 removes the clamp: the browser's right edge is the instrument's left
edge, and diagnostics' left edge is the instrument's right edge, with the
same vertical position and height. They may move partly or wholly off screen
rather than overlap the instrument. Move the instrument back to reach them,
toggle either panel via the instrument buttons, or use the existing reserved
space mode for small displays.

Standalone Windows placement uses the actual owner HWND rectangle and a
single deferred Win32 positioning batch for both owned panes. Unchanged
rectangles have no positioning calls; pure movement does not resize the
panes. JUCE sizes their contents, not their desktop position, after the
initial hidden peer is created. No activation or z-order modification.
Only the standalone's own message-thread-owned HWNDs may participate.
The existing software renderer, opaque paint boundary, cached centre,
amber diagnostics, layer enable behavior and VST3 embedded layout remain.
Mixed-DPI and live Windows drag behavior require user validation.

Performance layer bank references previously displayed as "Bank 2
(reference)" now display "Bank 2". The underlying received 00:11 encoding
is untouched; it resolves to bank 2 in the factory directory, distinct from
the documented internal 00:01 encoding. The diagnostics tooltip still
explains this distinction. Explicit Internal 2 selection continues to
stage a change, not silently normalize the bytes. See V058 and V067.
The manual's Performance Edit / Layer / Voice Number screen (Feature
Reference p.14) can be used to inspect the actual hardware bank display.

No processor, codec, SysEx, transmission, hardware write, Song Multi,
sequencer, ROM research or SY55 conversion changes.

## Reproduce builds and tests

From an extracted directory, close Ableton before installing its VST3.
Windows PowerShell:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

Portable C++20/Python tests:

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v069.py /path/to/SY85Studio_v0.68.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

See V069-tests.txt for actual results. The Windows-only
`windows_wing_paint` test exercises native adjacent positioning on private
tool windows at negative and beyond-screen origins, owner bounds invariance,
and no-op repeat placement. That test, JUCE Windows builds, the actual
window renderer, Live and SY85 hardware cannot be run in the portable
environment. Do not treat these source changes as a visually verified
flicker or wobble fix.

## Acceptance on Windows

- Open both panels in Independent adjoining panels mode. Drag the title
  left, right, vertically and beyond screen edges. Panels should move as a
  pair with the centre; neither should cling to a monitor boundary nor
  overlap the centre. Check the title remains centred.
- Hide/show both wings repeatedly. Verify no white flash or instrument
  scaling. Drag side dividers, manually resize and minimize/restore.
- If available, drag across monitors with unequal display scaling;
  check alignment and legibility. Any native positioning failure is logged,
  and that pane can be retried by toggling it off and on.
- Select CO Dream, observe Bank 2 and SP Space on layer B, inspect tooltip
  for 00:11; compare with the hardware Performance Edit voice-number page
  without sending or writing anything. Keep disabled layers inert.
- Multi acceptance remains in V064/V065. Do not send Song bulk writes.


## V07.md

# v0.7 — multi-parameter editor increment
Eleven single-byte fields from Yamaha SY85 MIDI Data Format pages 11–12. Bulk offset inferred as 32 + bulk number, verified on hardware for cutoff only. Select a parameter, receive voice, enable live editing, adjust, then request again to verify. Restore selected restores the selected field from last received voice. Manual bulk send includes cached edits and interrupts notes. Other fields, Windows build and VST runtime remain unverified. No waveform, envelope graph or front-panel redesign yet.


## V070.md

# SY85 Studio v0.70 — consistent Performance voice bank names

Direct descendant of v0.69 (SHA-256
`42ebcb2cde13dc166e851018df6a50bd86ebfdbc97581b06aeef23805c3ce628`).
Per user request, both observed encodings 00:00–03 and 00:10–13 display
Internal 1–4 in the Performance layer selector. No duplicate options;
unknown encodings remain unmapped and read only. Raw bank bytes and the
unverified mapping remain visible via tooltip. Reselecting the displayed
bank is a byte-for-byte no-op and never invokes the edit callback. Choosing
a different bank still uses the existing explicit assignment path and
staging guard when changing a factory reference. Existing slot selection
preserves the original bank bytes. This is a display decision, not proof
of wire-level equivalence. Hardware verification remains outstanding.
v0.69 docking and all sound, MIDI, readback, Multi and renderer code
remain unchanged apart from the version label.

## Build

Close Ableton before installing the VST3. From the extracted directory:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

## Reproducible tests

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v070.py /path/to/SY85Studio_v0.69.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

Portable Performance tests exhaust the low bank byte (0–127), all
four target bank selections for supported encodings, unknown and invalid
references, byte-for-byte same-bank reselect, and existing staged-edit
policy. See V070-tests.txt for actual results. Windows/JUCE, visual drag
and hardware tests are not executed here. Retain the v0.69 acceptance
checklist.

On hardware, receive CO Dream. Layer B should show Internal 2, A2 SP
Space, with 00:11 in its tooltip. Open and reselect Internal 2: no edit
should be sent or staged. Inspect the hardware without writing anything.
Other layer controls remain disabled when their layer is off. Verify
the v0.69 panel movement separately. Do not send Song bulk writes.


## V071.md

# SY85 Studio v0.71 — original startup signature

Exact direct descendant of v0.70, SHA-256
`15029ac2c3f01fcc378e732595c662a0898387d087926684fff6a027d08c9606`.

- Original 1.55-second stereo signature: warm D6/9 pad, soft bass, four
  ascending glassy mallet notes. Generated by `Assets/audio/generate_startup.py`
  using additive oscillators and dry envelopes; no proprietary samples,
  effects, ROM or recorded factory patches. Embedded stereo 16-bit/48 kHz
  PCM, peak approximately -15.9 dBFS. The exact clip is included in
  `Assets/audio/startup_motif.wav`.
- Standalone only, enabled by default. **Patch Actions → Standalone →
  Startup sound** toggles the preference persistently in user application
  data (SY85 Studio/startup-sound.txt). Off cancels any remaining launch
  sound with a short fade; enabling applies on the next process launch.
  A failed preference save is reported in diagnostics.
- Plays once per standalone processor on its first valid audio callback,
  only within ten seconds of construction. No replay when changing audio
  settings or reopening an editor; an unavailable device at launch can
  cause the motif to be skipped. The standalone must have an enabled audio
  output. It uses the regular configured driver including ASIO, not a
  second competing audio device.
- Quiet addition to the existing hardware return/native output uses only
  remaining sample headroom. No clip allocation, effects processing, file
  I/O, mutex or MIDI generation in the startup playback routine. Mono
  output downmixes both channels. VST3/Ableton remains silent with respect
  to the motif. No changes to patch state, MIDI routing or SysEx, native
  sample engine, bank encoding, Multi, or standalone docking/renderer.

## Build

Close Ableton before installing the VST3; from the extracted directory:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

## Verification

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v071.py /path/to/SY85Studio_v0.70.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

The new startup test verifies strict WAV format, level, stereo and mono,
8–384 kHz rate adaptation, completed and interrupted device restarts,
invalid clips/rates, VST exclusion policy, off/cancellation, launch timeout,
and bounded hardware-return addition. Tests use the actual embedded clip.
The generator can be rerun with Python 3; rounding of transcendental
calculations may vary slightly across platforms.

Actual test output in V071-tests.txt. Windows/JUCE/Ableton/hardware tests
were not run in the portable environment. Acceptance: launch standalone
with speakers at normal low level and SY85 disconnected; listen once.
Restart the device and check no replay. Turn Startup sound off and restart
the application; confirm silence. Turn it on, relaunch, check one playback.
Verify Ableton never plays the signature, MIDI monitor has no motif notes,
and audio return remains normal. Perform earlier v0.69 and v0.70 UI checks
separately. No permanent hardware writes or Song bulk writes.


## V072.md

# SY85 Studio v0.72 — rounded independent side panels

Direct descendant of v0.71 (SHA-256
`4604cc72f3babcd91b0b7e0db043412e4b2d1ff41532ffb6071a07781604d30e`).
The user's v0.71 screenshot shows the new consistent Internal bank labels,
disabled inactive layers, and the independently docked browser/diagnostics
with square outer chassis corners. This release makes those corners match
the softer centre-window styling.

- Eight-logical-pixel radius on each independent panel's outer, top and
  bottom corners (scaled using the owner window's native/logical width
  ratio). The inward-facing top and bottom corners remain square so the
  panel meets the centre flush. The border follows the rounded silhouette;
  the opaque graphite title bars have a matching lower separator.
- Real native window region, not a painted desktop-colour imitation, not a
  transparent/alpha layered peer. The region is made from bounded,
  mirrored scanline rectangles via Win32 ExtCreateRegion and transferred
  to the pane with SetWindowRgn. It is calculated after the existing native
  placement batch, before first reveal. Cached by physical width, height,
  radius, side and HWND; moving a settled window or hiding/showing an
  unchanged pane does not repeat the region call. Only actual size/DPI
  changes regenerate it. The owner and foreign windows are rejected.
  Windows receives the HRGN on success; failed creations are cleaned up.
  A failure attempts to restore the rectangular outline and reports a
  diagnostic. Hidden peer changes request no redraw; visible size changes
  use the existing erase guard.
- No change to the centre window geometry, v0.69 docking algorithm, v0.70
  bank naming, v0.71 startup PCM, software renderer, embedded VST panels,
  audio, hardware editing, MIDI/SysEx, library or project recall.

Win32 API references:
https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-extcreateregion
https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowrgn
JUCE asymmetric path: https://docs.juce.com/master/classjuce_1_1Path-members.html

## Windows build

Close Ableton before installing its VST3, then use PowerShell from the
extracted source:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

## Tests

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v072.py /path/to/SY85Studio_v0.71.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

Portable workspace tests now exercise owner DPI conversion, radius limits,
mirrored outer-corner scanlines, exact square inner edges, non-overlapping
bands, and previous docking invariants. Native Windows-only smoke tests
check the actual region with PtInRegion, rejection of the main owner and
nonowned window, no calls on moves or repeated layout, and shape changes
after resize. These Windows smoke tests are included but not run here.
Actual Windows/JUCE visual, flicker, Ableton and hardware verification
remain pending.

Acceptance: show both wings against a nonblack wallpaper. Check outer
corner cutouts, straight joined edges, title bars and close buttons. Move
the instrument slowly and rapidly over a screen edge, toggle wings
repeatedly, manually resize and change DPI monitor if available. Verify
no overlap, wobble, white flash or centre shifts. Check startup motif and
Performance labels. Retain v0.71 for rollback. No hardware writes needed.


## V073.md

# SY85 Studio v0.73 — hardware bank names and side-window fit

Direct descendant of v0.72, SHA-256
`e2a13437e28bfdf3fa73c5d89fc1d78e54b9102374116184210b2f611a0e930d`.

## Changes

- Voice bank labels now match the physical SY85: **Internal 1 I** (0),
  **Internal 1 II** (1), **Internal 2 I** (2), **Internal 2 II** (3).
  A compact INT label is used in narrow browser/Multi columns. Performance
  banks remain Performance 1 and 2 (one bank per Internal key); the Multi
  mixer uses compact INT 1/2 when a Performance is selected. The voice
  mapping comes from the SY85 Getting Started manual's bank selection
  section. This is a label-only change: menu IDs, program selection,
  raw bytes, bank aliases, reference policy and same-bank no-op are unchanged.
- Round all four corners of each standalone wing. Masks still use cached
  bounded native GDI regions and follow the local border. A failure retains
  the prior rectangular fallback.
- Dock to the visible DWM frame instead of the invisible resize rectangle
  where available. A one-native-pixel overlap closes the straight seam; the
  small intentional corner cutouts remain. Cache local frame margins per
  peer, DPI and frame style rather than following potentially delayed DWM
  absolute screen coordinates on each drag. Invalid/unavailable margins
  fall back to native window bounds. The centre is never resized to show
  or hide wings.
- One-time startup placement centres the currently visible group in the
  nearest monitor's usable work area, preserving the instrument's size.
  Maximized windows are left alone; subsequently toggling wings does not
  recenter the instrument. An oversized group is centred even if some
  edges cannot fit on the screen.
- Embedded VST layout, tested software renderer, startup audio, MIDI
  transport, edit-buffer rules, librarian, project recall and Song Multi
  safety unchanged.

## Build

Close Ableton before installing its VST3. From the extracted source:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

## Reproducible tests

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v073.py /path/to/SY85Studio_v0.72.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ISource Tests/WorkspaceLayoutTests.cpp -o /tmp/sy85-layout073
/tmp/sy85-layout073
```

Expected: all 44 portable C++ targets and 8 Python unit tests pass.
The Windows-only Win32 smoke test exercises actual window positions,
region corner cutouts, owner safety and repeat/no-op behaviour, including
synthetic invisible resize margins. It is included, but not executed
in this Linux environment. Windows/JUCE build, visual seam/flicker,
Ableton and hardware checks are outstanding.

## Windows acceptance

Launch with the default browser open, and check the visible group is
centred. Toggle both wings independently against a contrasting desktop:
no centre resize/move or white flash, no straight background seam,
four rounded corners on each wing. Drag across screen edges and mixed-DPI
monitors, resize, then relaunch. Verify Internal 1 I/II and Internal 2 I/II
in layer and voice selectors; verify Performance banks remain two.
No hardware write is needed for these checks. Retain v0.72 for rollback.

DWM frame documentation:
https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute
https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowrect


## V074.md

# SY85 Studio v0.74 | Windows x64

Built from the user-tested v0.73 source archive with SHA-256
5287143464b43d31c7822d6a322190ffb7fd7805e6fdfc9c73f4b5dc32b168fc.
See BUILD.md for JUCE, ASIO and VST3 installation. Use a new extraction folder.
The existing bridge protocol, host pass-through, audio return, project format,
sample engine, window paint path and stored layer switches are retained.

## Voice and Performance

Select one internal patch in each browser and wait for its edit-buffer reply.
Switch tabs. Each tab recalls the last successfully read slot on its original
channel if its local data is unchanged. Filters that hide the slot are cleared.
The highlight is a selection, not an acknowledgement. Live editing still
requires a valid read. The SY85 edit-buffer response has no slot transaction
ID. Use MIDI 2 PC = drct and verify the patch on the synth.

A changed local patch stays local on return, including a patch edited live.
Choose a slot explicitly to replace it. No slot is inferred from a patch name,
library file or project recall. Slot memory belongs to the open editor.
Keep a SYX copy of any edits you need before changing programs.

## Performance

* The lamp edits the stored layer enable flag. M and S change temporary
  levels for enabled layers. Mute takes precedence over solo. Multiple solos
  can be combined. Clear solo retains mutes. Reset M/S restores levels.
  Reset before editing. The saved patch always contains its original levels.
* On an enabled layer choose Find. Search all four internal banks and select
  a result. Preview temporarily substitutes its bank and voice in the current
  mix. The other layers remain audible. Assign commits the chosen reference
  through the existing editor. Cancel, closing the picker or waiting 4.5 s
  restores the prior reference while the same live session is available.
* A preview needs an ordinary internal reference and a settled live Performance.
  Alternate factory bank codes can be reassigned locally. Use explicit Send
  after verifying the hardware format. Unmapped banks remain protected.
  Names are references. A rewritten hardware slot may sound different.
* Standalone JUCE MIDI plays a 450 ms note within the layer's key and
  velocity ranges. With direct MIDI or Ableton, play the keyboard or DAW
  during preview. No note packets are added to the SysEx bridge.

## Multi in three steps

1. Select SONG and the desired Song on the SY85. Open Multi and choose the
   same number. Tick Matching Song selected. The editor cannot check the
   front-panel selection. It never automatically selects a Song.
2. Receive Multi to replace local data with the numbered Song's mixer.
   For a saved project, use Verify mixer for a read-only comparison or
   Apply saved mixer to read the Song first and apply supported differences.
   Apply affects the current mixer. There is no Song bulk send or Store.
3. Route DAW tracks to MIDI channels 1–16. Each row has a fixed channel.
   Choose Voice or Perf, then Find to search that type across internal banks.
   [B] means a supplied backup and [F] a factory reference. Dependencies
   manages backup data and exports a report. External references are protected.

The part ON switch edits the mixer. M and S work temporarily after live
sync. In standalone JUCE MIDI, > plays MIDI note 60 on that channel for
450 ms. For other routes, audition on the matching DAW track or keyboard.
Reset M/S before adjusting faders. Modified compares the local snapshot to
the most recent read. A queued parameter is not proof of hardware receipt.
Verify reads back and leaves the mixer offline. Live edits need a fresh
Receive or Apply after project recall.

## Hardware acceptance checklist

Use a backed-up scratch Song and start at a low monitoring level.

1. Load two distinctive Voice/Performance slots. Alternate tabs and compare
   the browser, LCD and sound. Change a parameter and return. Check the
   local edit survives. Disconnect MIDI during selection. No live gate
   should open on timeout. Reconnect and explicitly receive again.
2. Save a Performance SYX. Solo A and C, mute A, clear solo, reset. Check
   the original enable flags and volumes. Preview two Find results, cancel
   and compare the saved bytes. Then assign one and verify the new reference.
3. Receive the matching Song. Test > on 1 and 16. Reset while auditioning
   and listen for the release. Check mute and solo with a DAW loop, then
   reset and verify. Recall a project and check for no automatic Song traffic.
4. Confirm ASIO return and the standalone wings at your normal display scale.

The editor cannot guarantee a physical restore or note-off after MIDI loss,
audio shutdown, a hardware program change or a host recall. Stop previews
before those actions. If interrupted, reselect the original patch or restore
the saved mixer and check levels before continuing. No permanent memory
write is requested by these controls.


## V075.md

# SY85 Studio v0.75 — Performance headers and Multi MIDI activity

Direct descendant of the user-run v0.74 source archive (SHA-256
`0212d2b0e7c7ccc27929c1756d700fdb25f9eb48ecd977f2d203c53065ec687a`).

## UI refinements

- Performance layer M, S and Find remain in the headings, with a three
  logical pixel clearance between the actual button bounds and coloured
  rule. The rule and header use the same geometry constants. No row
  heights, layout scale, panel reflow or control actions change.
- Each Multi channel number now has a small dark/green MIDI activity light.
  A note-on with nonzero velocity is held visibly for 200 ms from the next
  UI timer poll. Repeated notes extend only that channel. Multiple channels
  can light concurrently; note-offs, zero-velocity note-ons, CCs, malformed
  messages and SysEx do not trigger it.
- Monitor the existing filtered host MIDI path (Ableton/standalone) and
  actual rendered standalone audition note-on. Direct MIDI and bridge
  callbacks also report observed incoming notes when in Multi mode. The
  lights show **MIDI activity visible to Studio**, not sound level, hardware
  receipt or an assurance that a part is sounding. Muted/disabled channels
  can still receive notes. MIDI routed entirely outside Studio is invisible.
- A lock-free bounded bitmask crosses to the existing 10 Hz editor timer.
  No new allocations, locks, MIDI commands or changes to routing, note
  velocity, note duration, patch state, mixer gates or persistent state.
  Repaint only changed lamp areas. Clear lights on leaving Multi and recall.

## Hardware feedback from 17 December 2026

User's v0.74 screenshot showed Song 1 ("NewSong") received with 16
populated channel rows, eight enabled parts and Live Multi editing.
After being asked to audition, mute/unmute, solo, clear solo and reset M/S,
the user reported "That all seems to work." This is user-reported hardware
confirmation of the basic Multi workflow; it is not an independent MIDI
capture, automated hardware test or proof of every mixer field. Remote
Song selection, Ableton multichannel operation and safe project-restore
acceptance still require targeted verification. Explicit Song confirmation
and the no-Song-bulk-write rule remain in force.

## Build

Close Ableton Live before installation. Extract into a new folder, then run
from PowerShell:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

## Reproducible verification

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v075.py /path/to/SY85Studio_v0.74.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

The runner now includes the v0.74 audition/monitor target. The additional
portable checks cover all channel numbers, note discrimination, simultaneous
channel events, timestamp expiry/reset and smallest display-scale rounding.

For Windows acceptance, load your previously verified Song; click > on
channels 5 and 7, check each light briefly flashes (muted channels have
disabled audition buttons). Play a DAW passage on channels 1 and 16 and
check the corresponding lights. Try a muted part through the DAW:
its light may flash even though it makes no sound. Leave Multi and return.
Verify M/S/Find are above the unbroken coloured rule at normal and reduced
window scales, with no new centre resize or flash. Windows/JUCE and visual
verification of v0.75 have not been performed here. No hardware writes
are needed for checking the new lights and geometry.


## V076.md

# SY85 Studio v0.76 — balanced top navigation

Direct descendant of v0.75 (SHA-256
`14c165a0133dce0d3341076d69679bbaa6c12a8e356bb9b3e6d1f93b2a35b030`).
v0.75 in turn is the exact descendant of the user-run v0.74 baseline.
See V075.md for per-channel MIDI activity lamps, the Performance header
clearance and the user's successful Multi readback/mute/solo/audition report.

## Changes

- Browser and Librarian now have equal 100-logical-pixel button widths
  (104-pixel slots). Reserve the mode and right action groups first,
  then centre this matched pair between them, also when Sample Tools
  is visible. Workspace minimum 1120 accommodates the full pair.
- Patch Actions and MIDI Diagnostics are equal width (126 pixels in
  130-pixel slots). All header controls align to the mode tab row
  with a common 34-logical-pixel height. The three mode tabs retain
  their individually appropriate label widths. The optional Sample
  Tools button remains part of the right action group.
- No other layout, panel toggling, audio, transport, mixer, edit,
  audition or stored-state change. Song selection remains explicit.

## Windows build and acceptance

Close Live, extract into a fresh folder, and run PowerShell:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

Check header spacing in Voice, Performance and Multi, with and without
Sample Tools and side panels. Confirm equal Browser/Librarian size, equal
right actions, common height and aligned top/bottom edges. Test that
switching modes and panel toggles still work as before. Verify the M/S
Performance header clearance and Multi activity lamps from V075.md.

## Tests

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v076.py /path/to/SY85Studio_v0.75.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
```

The geometry tests cover every width from 1000 through 1800, optional
sample navigation, equal cell width, exact centring within one pixel,
and the common header height. Windows/JUCE build and visual validation
of v0.75/v0.76 remain pending. No hardware writes needed.


## V077.md

# SY85 Studio v0.77 — navigation, mode return and layer headers

Direct descendant of the exact v0.76 source archive (SHA-256
`0d6962c6c60ef2a5487c40b1a90758c6a9ef2af133b2fcac3345b9d25070aa6b`).
The user's tested v0.74 Multi receive, audition, mute and solo workflow
remains intact. The user reported a first-start mode-return issue and
header alignment problems on v0.76.

## Changes

- All seven top buttons now have the same width and height; the optional
  Sample Tools button shares these dimensions. Browser/Librarian are
  centred between the mode and right action groups.
- Performance layer headers increased by ten logical pixels internally.
  Mute, Solo, Find and the FX shortcut share a 31-pixel control height,
  with clear space above the uninterrupted layer-colour rule.
- **Alt+Left / Alt+Right**: previous/next patch in standalone Voice or
  Performance, using the browser's filtered rows and existing guarded
  program selection/readback. Inactive in Multi, Native, librarian,
  Sample Tools, during transfer or while editing text/values. No VST
  shortcut interception. At the first/last available row no wrap occurs.
- Explicit Voice/Performance tab changes restore the last confirmed
  slot of that mode on the same MIDI connection/channel when its cached
  raw data still matches the confirmed readback. If the target mode
  has **no patch and no known slot**, first-use fallback is its first
  internal bank, A1. A pre-existing unidentified or modified local
  snapshot is retained, not overwritten; select a hardware slot
  explicitly. No automatic selection on startup or project restoration.
  Requires hardware MIDI 2 PC = drct, as with the existing browser.
- Song selection still requires the user's explicit choice; no Song bulk
  writes, permanent patch writes, native effects, or ROM contents added.
  Existing effects mappings and unknown bytes are unchanged. Yamaha's
  data-format document provides effect parameter addresses but some
  ranges/encodings are unspecified; controls without a verified safe
  encoding remain protected rather than guessed.

## Windows build and acceptance

Close Live, extract into a fresh folder, then run PowerShell:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

1. Confirm all header buttons are equal and M/S/Find are not clipped,
   with side panels open and closed. Verify no centre redraw/flash regression.
2. After startup and initial MIDI settling, go to Multi then Performance.
   An empty Performance target should select Performance 1 A1 and read
   back; a saved/unidentified local Performance should remain local.
   Select a known patch, enter Multi, then return to Performance.
   Verify synth, browser row and LCD agree. Repeat for Voice.
3. Try Alt+Left/Right on the standalone editor background/controls and
   browser list. Confirm matching slot and actual readback. Check the
   shortcut does not activate in search, value entry, Multi or VST.
4. Confirm the previous Multi receive, per-channel activity, mute/solo
   and audition results remain unchanged. No Song write is needed.

## Reproducible verification

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v077.py /path/to/SY85Studio_v0.76.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ISource Tests/AuditionMonitorTests.cpp -o /tmp/aud077-ubsan && /tmp/aud077-ubsan
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ISource Tests/EditorLayoutTests.cpp -o /tmp/layout077-ubsan && /tmp/layout077-ubsan
```

The C++ tests check safe first-use/known-slot decisions across MIDI
channels, modified and unidentified snapshots, offline and mismatched
channels, equality and centring across supported logical widths, and
layer-rule clearance at seven display scales. The source-lineage check
proves all unchanged files are byte-identical and that the processor
and program selection machinery are untouched. Windows JUCE compilation,
actual keyboard focus handling, visual alignment, and hardware
selection/readback require the user's Windows test.


## V078.md

# SY85 Studio v0.78 — Song browser, explicit SONG mode, compact controls

Direct descendant of user-run v0.77, SHA-256
`1fea73418ff8d1785bf1df91eba7713568c9bcd4408cf0b06cb67fb3d3d7b258`.
User confirmed the apparent wrong-patch preview was resolved by selecting
the matching Song on the physical SY85. No change to fixed-channel note
routing: the row play button always sends a bounded note on that channel.
The received MU dump identifies a stored Song, not the active sound mode.

## Changes and workflow

- Compact Performance M/S/Find buttons (21 logical pixels), centred in
  the usable header area above the coloured rule. No change to the centre
  or wing dimensions or Windows renderer.
- Multi now has an **Enter SONG mode** button. It explicitly presses
  and releases the documented SONG panel key remotely. It does not select
  a numbered Song or write data. Save any unsaved hardware patch edits before
  using this mode switch. This exact command is not yet hardware-tested.
- In Multi, the existing patch browser now lists all ten Song slots.
  Initially names not yet read say **Not read**. To fetch all ten names,
  go offline, untick the confirmation if needed, and click **Read Songs**.
  One numbered MU read request is sent at a time, only after the previous
  reply has been validated. It stops on timeout/disconnect, retains partial
  names, and never applies a mixer. No Song or sequencer bulk writes.
  A normal successful Multi receive also updates the corresponding name.
- Choose a Song in the browser to update the local target. The hardware
  still needs the matching number manually selected; clicking the browser
  does not change the hardware mode or send bank/program changes. Confirm
  **Song mode + number confirmed**, then Receive. The live mixer and
  patch preview remain guarded by this confirmation and validated readback.
- MIDI diagnostics reports the actual generated Multi preview note-on
  and note-off in the standalone audio-block MIDI output buffer, including
  the channel and bytes. This is not an acknowledgement from the hardware.
  Channel 5 should show 94 3C 5A and 84 3C 00; channel 7, 96 3C 5A and
  86 3C 00. The user verified the physical mode selection fixes the sound.

## Why numbered Song selection is still explicit

Yamaha SY85 MIDI Data Format, appended Switch Remote table (7), lists
SONG as switch 13, group 6, subgroup 0. The exact accepted messages are
F0 43 10 29 06 00 00 0D 00 7F F7 (press) and the same with 00 for release.
The new allowlist accepts only the exact SONG and existing EXIT keys,
not REC, RUN, STORE, or other remote switches.

The Setup table lists SEQ$SONG_NUM as sequencer setup bulk field 5 with
range 0–9 but has no parameter number in its PARAM NUMBER column.
There is a documented read-only Seq Setup (0065SS) dump type, which may
provide current-number evidence in a future hardware test. Neither
a guessed parameter change nor a Seq Setup/Song bulk write is used here.
Remote number navigation requires further hardware evidence.

## Windows build and test

Close Live and extract to a fresh folder.

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```

1. Multi > Browser: ten slots, initially Not read. Go offline and
   Read Songs. Compare actual names with the physical synth. Verify
   the scan neither changes the selected hardware Song nor the local mixer.
2. Select a target in the browser: the central Song dropdown must follow.
   Confirm no program change or Song write is transmitted.
3. Save any unsaved hardware voice/performance edits. While offline,
   click Enter SONG mode once. Verify LCD enters SONG mode, with the
   actual number unchanged. Select matching Song, confirm, Receive.
4. Preview channels 5/7; check different sounds and the exact MIDI
   channels above. Mute/solo/clear and activity lamps should work as before.
5. Performance mode: compact centred M/S/Find controls, no clipping or
   overlap with coloured line. Open/close wings and verify no flashes.
6. Confirm no automatic Song selection or Song write occurs on project
   restore, and local saved mixer is retained through a names-only scan.

## Portable verification

```sh
python Tests/run_portable.py --jobs 6
python Tests/check_v078.py /path/to/SY85Studio_v0.77.zip
(cd Bridge && python -m unittest -v test_bridge)
(cd Wave && python -m unittest -v test_probe)
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ISource Tests/MultiTests.cpp -o /tmp/multi078-ubsan && /tmp/multi078-ubsan Tests/fixtures/test.syx
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ISource Tests/EditorLayoutTests.cpp -o /tmp/layout078-ubsan && /tmp/layout078-ubsan
```

The portable tests exercise all ten catalogue addresses, wrong device,
wrong Song, checksum corruption, late, duplicate and discarded replies,
timing, timeout, unusual unknown mixer bytes, remote key exact bytes and
rejection of other switches, and seven display scales. Windows/JUCE
compilation, actual named Song readback and remote key response are
not verified in this environment. No hardware write is needed to test.


## V079.md

# SY85 Studio v0.79 — safer Song browsing and current Song diagnostic

Parent: user-tested SY85Studio_v0.78.zip (SHA-256 `fdd7887ea93d50193e93a57c866d4d92e6faa8b3a832b6b261a44b8c2caf4d36`). All parent files preserved except the scoped changes verified in Tests/check_v079.py.

## Hardware evidence from the user (v0.78)
- Read Songs returned ten NewSong names and the Song 1 mixer was received. Factory names are references, not backups.
- Enter Song Mode actually switches the SY85 to Song Play.
- Immediately after that switch, physical +1 changes the selected Song number.
- Multi audition plays the assigned patch when the actual Song is selected. Individual numbered Song selection via remote +1/-1 is **not yet verified**, and an addressed MU reply does not identify the active Song.

## New workflow
- Click a numbered Song in the browser or use Load Song. When online and not busy, Studio sends the verified SONG mode key sequence and then reads the addressed mixer offline. No Song number changes are sent. The displayed mixer is the requested Song, not a claim that the synth selected it.
- Select the matching Song number on the stopped SY85 and tick Song mode + number confirmed. If the mixer is unchanged since readback, Studio requests fresh mixer data automatically, then arms live editing only after a valid matching response.
- If offline/saved/modified mixer data would be overwritten, Studio retains it. Confirm the actual hardware Song and choose explicit Receive Multi to replace or Apply Saved Mixer where the saved Song address matches. The manual Song selector remains available.
- In-flight reads and unsettled edits are protected; mode changes, external bank/program selection and MIDI epoch changes revoke pending authority. No Song bulk writes, setup writes, remote increment/decrement, automatic project transmission or onboard sequencer controls added.

## One hardware test to unlock automatic Song number selection
1. Enter Multi, click Go Offline if needed, and leave Song mode + number confirmed unticked. Ensure the physical SY85 is stopped and in Song Play on Song 1.
2. After the prior read settles, choose Patch Actions > Read current Song number (diagnostic). MIDI Diagnostics opens. Copy the RX Seq Setup SS line and the candidate line (or error/timeout).
3. Press physical +1 on the SY85 to select Song 2. Repeat the same menu action and copy the new logs. Send both logs labelled with the actual screen number.
4. Separately, try the new browser Load Song workflow and confirm it enters Song mode, reads the addressed mixer offline, and only goes live after confirmation. Do not confirm a mismatched Song number.

The Yamaha MIDI Data Format lists Seq Setup bulk identifier 0065SS, address 0/0, and SEQ$SONG_NUM in the bulk table. The candidate at raw byte 37 is a **hypothesis** (wire packing not yet validated). The diagnostic makes a read-only request, logs a validated bounded reply or a rejected candidate frame, and never grants authority. Once both captures verify actual number readback, further hardware tests of remote increment/decrement and bounded, verified step-by-step selection can be undertaken. No assumption is made from identical Song names.

## Reproduce
`python Tests/run_portable.py --jobs 6` (C++20 compiler); `python Tests/check_v079.py ../SY85Studio_v0.78.zip`. The SS and Multi fixtures are synthetic. V079-tests.txt records portable results. Build on Windows using BUILD.md. This package has not been compiled with Windows/JUCE or validated on connected hardware. No proprietary PCM or ROM added.

From the fresh source folder, after closing Live, use:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```


## V08.md

# v0.8
Source: supplied complete Yamaha manual, PDF pages 414–416, normal voice parameter table. JSON is a preliminary extraction of 135 rows, not a complete validated database. 44 unsigned scalar controls enabled; offsets use bulk number +55, verified for cutoff and resonance by prior captures. Corrected resonance ID 133 and volume/send offsets. Incoming device 1 normal voice scalar changes update cached voice and selected slider without retransmission. Unknown or packed parameters are not editable yet. Bandwidth omitted because manual marks it reserved. Receive a fresh voice after changing unknown hardware parameters before sending bulk. Windows JUCE and hardware tests pending. Portable tests passed.


## V080.md

# SY85 Studio v0.80 — hardware-backed Song readback and remote navigation test

Parent: user-built and hardware-tested SY85Studio_v0.79.zip, SHA-256 `c88d4ab7662425704c22f456a9d795f09aba687a06c3710492fc971e9da1428c`. No other branch used.

## Hardware evidence (17 December 2026)

The user's first pair of SS diagnostic captures returned the same Song number twice. The second pair, for Song 1 and Song 2, returned structurally valid 68-byte SS dumps, differing only at raw offsets 37 (0 -> 1) and 66 (checksum 0x16 -> 0x15). The two complete captures are embedded in `Tests/SongNavigationTests.cpp`. This validates the candidate number in that observed frame layout for Songs 1 and 2. The user has also verified the remote SONG key enters Song Play, and physical +1 advances the number. Neither remote INC/DEC nor all ten number readbacks have yet been hardware-tested. The SS frame does not prove play mode, transport stopped status, or that the cursor is focused.

## Explicit test workflow

1. Build and run v0.80. Stop the physical SY85's sequencer. Enter Multi in Studio; Go Offline if enabled; leave Song confirmation unticked.
2. Choose **Patch Actions > Test automatic Song selection (stopped SY85)**. This arms only the session's explicit browser selections, never project recall or reconnection. The default remains v0.79's manual number selection.
3. Starting from Song 1, click **Song 2** in the browser, then wait. Do not touch the SY85 controls while the request is in progress. Studio sends SONG press/release, requests SS, sends exactly one INC press/release if needed, and checks a new SS response. It stops on any unexpected number or failure.
4. Check the physical display actually says Song 2, then click Song 1 to exercise DEC. Report the physical Song display and diagnostics for both operations. If successful, check a more distant Song to exercise multiple steps. After selection success, the addressed MU mixer is read offline; tick confirmation only if physical Song mode and number are correct. Live-edit authority remains exactly the v0.79 manual gate.
5. If navigation stops, it disables the test. Use manual selection and readback; no local edits are discarded. Go Offline can cancel in-flight navigation. Switching mode, changing MIDI endpoint, or recalling a project disarms the test. Toggle the menu option off while offline to restore manual browsing.

The test sends only the documented remote SONG (13), DEC (32), INC (33) press/release pairs and exact SS/MU read requests. Every increment/decrement must move exactly one number in the requested direction. At most nine moves, each separated by a validated 68-byte SS response; no wrapping, retrying a step, guessed parameter changes, auto-confirmation, Song bulk writes or setup bulk writes. The 45-second total bound and 3-second read timeout apply to the state machine; the device must remain stopped, and the user must confirm the actual LCD before live editing. Unknown mixer bytes, fixed routing, dependencies and project recall behavior are unchanged.

## Verification and build

- `python Tests/run_portable.py --jobs 6`: 46 portable targets, including hardware-frame parsing and 100 simulated start/target trajectories.
- `python Tests/check_v080.py ../SY85Studio_v0.79.zip`: exact ancestry and scope checks.
- `cmake -S . -B build-core -DCORE_ONLY=ON`, `cmake --build build-core --parallel 6`, `ctest --test-dir build-core --output-on-failure`: portable CMake build without JUCE (not run in this environment: CMake executable unavailable).
- Full Windows/JUCE/ASIO, Ableton and physical remote-navigation validation are pending. No Windows binaries or proprietary ROM content are included.

Close Ableton before installation. From the fresh source directory:

```powershell
Get-Process -Name "SY85 Studio" -ErrorAction SilentlyContinue | Stop-Process -Force
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdkDir "C:\SDKs\asiosdk" -Install
if ($LASTEXITCODE -eq 0) { Start-Process ".\build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe" }
```


## V081.md

# v0.81 — default remote Song navigation
Parent: exact user-uploaded v0.80 archive (hash in Evidence/v081-parent.txt).
User verified NEXT, PREVIOUS, jog wheel and slider 1 on physical SY85; numeric buttons did not work. Enable the existing bounded SONG/INC/DEC readback path by default for explicit browser actions. Manual fallback remains available in Patch Actions and is selected automatically on navigation failure. No automatic selection on recall/reconnect, no numeric keys, no Song writes. Existing manual LCD confirmation before live mixer editing is retained: SS readback does not prove stopped transport or Song Play context. Stop the sequencer before browsing. Standalone Alt+Left/Right now uses the same browser path in Multi as Voice/Performance. Existing Load Song button remains available for retry; browser clicks already initiate loading.

Portable tests: run `python Tests/run_portable.py --jobs 8`. Windows/JUCE/ASIO and v0.81 physical tests not run here. Test Song 1 -> 2 -> 1 with checkbox untouched, then a distant slot, keyboard shortcuts, dirty mixer protection and manual fallback. Confirm LCD before live editing. Build as in BUILD.md.


## V082.md

# v0.82 — Song navigation recovery
Direct descendant of supplied v0.81. The user reported no MIDI on browser actions; screenshot showed Modified since read. Source inspection found a pre-transmission return when local mixer differed from last read, plus a failure path disabling automatic navigation. This is a plausible cause, not yet hardware-confirmed.

Explicit Song navigation now proceeds even with a dirty/recalled mixer, but never replaces that mixer automatically. After confirmed SS readback, confirm the physical LCD and explicitly Receive Multi to replace it (save local edits first). Clean mixers retain automatic offline retrieval. Failure leaves automatic navigation enabled for a subsequent explicit retry. No new wire commands or live authority. Version label uses JUCE build version. Diagnostics record request, blocking reason and transport rejection.

Test: stop sequencer, open diagnostics (unpause), select Song 1 then Song 2, wait for readback. If local mixer retained, save if needed, confirm LCD and Receive Multi. Repeat with clean mixer. Test a failed readback then retry. Windows/JUCE and physical tests pending; portable suite and static wiring checks run here.


## V083.md

# v0.83
Direct descendant of v0.82. User verified remote Song selection and manual Receive Multi. Clean or empty local mixers now automatically load and arm after matching SS navigation and addressed MU readback on the same MIDI epoch. Manual fallback remains for unverified selection and dirty/recalled local data; save before explicitly receiving. Automatic read-only Song catalogue scan is scheduled on Multi entry when transport is ready and no operation is active. No new wire commands or Song writes. Keep sequencer stopped and avoid touching hardware controls during navigation. Windows/JUCE compilation and hardware testing remain pending. Portable suite and static source checks are recorded in V083-tests.txt.


## V084.md

# v0.84 — automatic initial Multi synchronisation
Derived from the hardware-tested v0.83 source. On entering Multi, scan Song names and read the current hardware Song number using the verified remote SONG/SS path, without INC/DEC. Request the addressed mixer and arm live editing only after matching readback. Standalone differing local mixer bytes are backed up under the user application data directory, SY85Studio/Recovered Mixers, before replacement; a failed backup retains local data. Host recalled mixer protection remains explicit. Refresh from Synth replaces the Receive Multi label; the existing confirmation checkbox remains available for fallback. No Song bulk writes introduced.

Portable verification: V084-tests.txt; reproduce with `python Tests/run_portable.py --jobs 4`. Windows/JUCE compilation and hardware validation remain pending. Test with stopped sequencer, connected MIDI, enter Multi from Voice, wait for catalogue and mixer, verify LCD and browser match hardware without manual confirmation. Repeat with a different current Song and with offline local data. Verify recalled Ableton state is not silently replaced.


## V085.md

# v0.85 — incremental interface cleanup
Direct descendant of v0.84. Multi recovery operations moved to Patch Actions; confirmation remains an explicit fallback there. Multi header shortened by 56 logical pixels, with read-only sync/modified indicator. Song browser hides redundant load/read/detail controls; catalogue refresh is available in Patch Actions while offline. Performance capture and format verification moved to Patch Actions. Existing callbacks and enable gates retained. No MIDI protocol or renderer changes.

Deferred: first-entry Voice/Performance synchronisation with recalled data, diagnostics filters, contextual Voice graphs and further layout changes. Existing mode recall policy is intentionally unchanged to avoid overwriting unconfirmed recalled data. Windows/JUCE compilation and hardware validation are pending. Portable tests were run against this revision (46/46); they do not compile JUCE UI code.


## V09.md

First panel prototype: seven parameter pages, eight vertical sliders and F buttons, LCD patch display, friendly labels, toggleable diagnostics. Existing single-parameter controls retained for comparison. No new parameter addresses. Not a full front-panel replica; envelope graphs, device persistence and Windows JUCE validation pending. Portable tests passed (3/3). Test moving multiple sliders, hardware readback and incoming parameter updates before relying on it.

## v0.93

See V093.md for the source candidate: Shift precision drag, usable Multi Send track, read-only dry-path diagnostics, one default VST3 with bundled native helper.

## v0.99.0
- Incorporate tested installer fixes; preserve application behaviour. See V099.md.
