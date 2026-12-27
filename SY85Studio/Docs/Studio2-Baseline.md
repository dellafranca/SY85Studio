# Studio 2.0 foundation baseline (A01 / #2)

27 December 2026 — development branch only. No stable release, production
signal path, firmware bytes, installer or plug-in identifier changed.

## Baseline pins and evidence

- Stable v1.0.0 commit: `c00599968e9e5e3bf8eba8f55cfc8080a375d384`.
- Development start (main): `06d2f094fcbb0cb65d5353e8612df3fecf550801`.
- Maintenance branch develop/v1.0.1 remains separate.
- Repository tree comparison: the application subtree differs between the tag
  and main only in Docs/KnownIssues.md, Docs/UserGuide.md and README.md.
- Test source recovered from the maintainer's saved v1.0.0 FinalRelease archive.
  330 application blobs matched main using Git's SHA-1 blob identity, including
  **every Source, Tests, Wave and Assets file** and CMakeLists.txt. Three updated
  documentation files differed; one embedded dependency notice was absent
  from the saved archive. Neither affects the portable test execution.
- The unchanged app/test baseline was executed with Debian GCC 14.2.0 and
  Python 3, Linux x86-64, C++20, assertions enabled: **57/57 passed**.
  Synthetic VC fixture SHA-256 fingerprints:
  - test.syx: `a3a8be43240fe9106938537fe54e8be22bdb76852a95dc467f79926d128e8499`
  - test_cutoff2.syx: `d7df6e51fc382b370b080df53da59ab86c72bd8d1d915b7942dc04c2a2f13e26`

## Compatibility contract

- Standalone bundle ID com.sy85studio.editor, manufacturer Syst, plug-in Sy85.
- Single audio-effect VST3 bundle ID com.sy85studio.audioeditor, Syst / SyFx,
  no host MIDI input/output. Matching mono/stereo buses; physical hardware
  sound is returned via the DAW audio track. Do not change the VST3 identity
  or introduce a second owner of the same synth during refactoring.
- Host state is an opaque byte sequence in BridgeState.h (not XML):
  empty or legacy raw 239-byte VC; optional SY85ST routing header; SY85PF
  Performance state, SY85MU Multi wrapper, SY85DP dependency archive and
  outer SY85SL optional confirmed-slot wrapper. Keep old decode bounds,
  validation and exact original bytes. New state versions must migrate
  explicitly; a stored slot is a hint, never hardware authority.
- Preserve unknown bytes, mode and selected patch state, read-only reconnect,
  explicit automation arming, epoch/ownership gates, finite recall timers,
  no automatic replay after partial failures, installer ownership safeguards.
- Five artificial golden state fixtures pin v1.0 behaviour independently of
  the current encoder; see Tests/fixtures/README.md. Golden test is registered
  in the portable runner and CTest (Windows CMake build not executed here).
  Expanded portable suite: **58/58 passed**. The historical generator independently
  reproduced the frozen hex file byte for byte.

## Coverage and outstanding acceptance

| Behaviour | Evidence | Status |
|---|---|---|
| Voice/Performance/Multi/slots/dependency state | BridgeStateTests, PerformanceTests, MultiTests, MultiDependencyTests, V087Tests, frozen state test | Offline |
| Recall and fail-closed routing | V094, V095, V097, BridgeSafety, PerformanceLive | Offline |
| Browser closed, mode changes, last confirmed patch | V087 offline; historical check_v086.py requires exact version 0.86.0 and is not applicable to 1.0.0; real GUI required | Partial |
| Automation and audition monitoring | AutomationTests, AuditionMonitorTests, V095 | Offline |
| Installer ownership and rollback, actual DAW state restoration | Release/Test-Installation.ps1; historical maintainer evidence | Fresh Windows run pending |
| Physical SY85 keyboard in Multi/Song | KnownIssues.md; #3 | Reproduction pending |

Historical maintainer reports describe SY85 firmware 1.10, Windows x64,
UMC404HD and Ableton Live 12; no new physical device, Mac or other DAW
qualification was performed. No fresh Windows build, installer or host smoke
test. Do not close #2 solely on the portable results.

## Maintainer Windows / Live smoke test

Use a **separate** checkout of develop/2.0, with a copy of the known-working
Live Set. Save and close Live/other DAWs and standalone before building.
Retain the stable installer and original Live Set; never update the only
copy of the set. Build only; do not pass -Install. In PowerShell from the
repository root:

```powershell
Set-Location .\SY85Studio
powershell.exe -ExecutionPolicy Bypass -File .\Build.ps1 -Configuration Release -AsioSdkDir "C:\SDKs\asiosdk" -RequireInstaller 2>&1 | Tee-Object -Variable buildOutput
$buildExit = $LASTEXITCODE
$buildOutput | Out-String -Width 4096 | Set-Clipboard
"Build exit code: $buildExit"
```

Run installer acceptance in Windows Sandbox (or dedicated test machine)
before any actual installation. Follow BUILD.md, V098.md and
Release/Test-Installation.ps1; verify hashes, rollback and preservation of
user data. For hardware use one editor and one private bridge only.

In the backed-up Live Set confirm existing Voice/Performance/Multi state
recall; A1 on first entry, last confirmed patch on reentry, browser closed;
cutoff/resonance and armed automation; read-only reconnect; mute/solo and pan;
no duplicate note routing. Capture build/diagnostic output and copy to
clipboard. Keep physical keyboard and A61 results distinct. For #3 capture
current Song, selected track/channel, local control and MIDI In/Out route
observations and note-on/off telemetry; do not send blind setup changes or
overwrite patches. Report actual audio independently of logged note events.

After this evidence, proceed to #3 diagnosis and #4 core/host boundary work.
