# Private 1.0.0 candidate staging and publication gates

## Build/package

Use the usual Windows Build.ps1 command (Release automatically packages); -SkipPackage validates only, -Package remains a compatibility option. Inno Setup 6.3+ (6.x) is needed only by the builder
for an installer EXE; the portable ZIP needs no Inno Setup. Package.ps1 locates
ISCC.exe or takes -IsccPath, and -SkipInstaller deliberately produces only a
portable candidate. -RequireInstaller ensures the compiler and setup output are mandatory. The package folder is unique per invocation. Obtain the signed runtime prerequisite before packaging (see V0991.md).

- Build.ps1 archives a stale-version generated build tree, configures/compiles and runs CTest before invoking Package.ps1, with explicit JUCE target versions. Release verification must succeed before installing the replacement VST.
- Package.ps1 verifies x64 PE headers, three binary version resources, exact
  helper SHA256, the VST3 bundle allowlist, and copies verified files. It
  verifies the expanded ZIP bytes and includes a payload manifest. Candidate
  checksums cover the two final distribution artifacts where present.
- Test the standalone, installed VST3 and hidden helper from the package, not
  just the build directory. The public installer is a plain Inno Setup
  installer, embedded runtime prerequisite when needed, no automatic DAW closing/launching, downloads or controller
  probing. Keep user libraries/preferences and don't delete unowned files.
- The dev Build.ps1 -Install path continues backing up historical bundles
  reversibly. The separate candidate setup refuses coexistence with the
  old "SY85 Studio Audio.vst3" name, refuses unmanaged directories and
  checks registered hashes of the previous installer-owned core binaries.
  Backup-ManualVst.ps1 -Backup moves prior manual bundles reversibly;
  Test-Installation.ps1 verifies installed bytes and ownership, and
  -Uninstalled checks removal. Neither ships in binary packages. Close all hosts before installation.
  Inno log tracks only files added by it, so prior manual installs are not
  automatically restored by uninstall. Do not ship the installer until this
  behavior is tested.
- Validate clean Windows x64 without development tools, installed runtime
  prerequisites, clean removal and reinstall, old-set migration, helper
  release, and actual hardware recall. Unsigned binaries may trigger trust
  warnings; don't claim signing or encourage bypassing security warnings.
- Test both ASIO (private developer build) and Windows non-ASIO candidate as
  needed. Confirm actual JUCE checkout, SDK variants and licence before
  sharing binaries.

## Release content audit

| Category | Candidate action |
|---|---|
| Source code | Keep, review attribution/rights, select compatible licence |
| JUCE/VST3 dependencies | Confirm exact revision and applicable licence; retain notices and corresponding-source instructions |
| ASIO SDK | No SDK files copied; confirm exact licence of linked code, prefer no-ASIO first |
| Fonts | Include Barlow/DM Mono OFL texts; verify face metadata |
| Generated startup audio | Keep original generation source, no external samples |
| Branding | Confirm own rights and nominative compatibility wording |
| Factory directory / names / effect table | Review provenance, factual metadata and redistributability |
| Tests/fixtures/test*.syx | Replaced with independently generated synthetic fixtures; check reproducibility and test coverage. No original captures in these fixture paths. |
| Evidence / historical logs / screenshots | Do not commit; review any needed release notes for private details |
| Manuals, factory ROM/bulk dumps, external patches | Exclude unless explicitly cleared |
| Private archives, personal settings | Exclude |
| Legacy Python bridge and Max files | Optional developer experiments; not in binary package, review public scope |
| Installer | Build tool only, confirm current Inno terms before final release |

The current ZIP is an internal developer candidate, not the final GitHub source.
The maintainer has selected AGPL-3.0-only for original project code. Review the actual binary dependencies, source rights and data before publishing. No publication yet.

## Optional no-extra-track controller diagnostic

Microsoft documents multi-client device access through Windows MIDI Services
in full mode on supported newer Windows systems, including compatibility-layer
access for WinMM apps. See https://microsoft.github.io/MIDI/overview/ and
https://microsoft.github.io/MIDI/sdk-reference/MidiApiModeEnum/ . Legacy mode
does not provide this functionality. The v0.88 direct A61 input approach
previously disturbed the working helper, so this version does NOT add or
auto-open a controller port.

The separate developer-only script Tests/Probe-ControllerSharing.ps1 first
enumerates names with no port open. With a specific A61 MIDI input ID (not
the control/DAW port or the SY85 interface), it temporarily opens a WinMM
input and counts note-on/off while Live already uses it. It opens no output,
changes no configuration or registry setting, and is never shipped with
the normal compiled binaries. If the driver hangs, quit the probe console.
Even successful capture of A61 live notes cannot observe DAW clip playback.
No request for users to install extra MIDI drivers, tracks/devices, or
enable an experimental Windows mode. Do not restore direct bridge access
on the strength of a single test without isolating it from core MIDI.

## Release acceptance

- v0.95: four functional hardware tests passed (see V095-hardware-results.md).
- v0.96: Windows clean build and verified portable ZIP completed; installer compiler absent. Existing Set and functional smoke tests passed with Multi retained offline on hardware mismatch.
- v0.97: background Multi restore and automatic portable packaging passed maintainer tests.
- v0.98: maintainer installer and protection tests passed; see V098-hardware-results.md. v0.99: unmanaged refusal and user-data preservation on uninstall confirmed. v0.99.1: maintainer reports successful host and fresh Sandbox setup, runtime handling, startup, payload hashes, uninstall, and portable standalone. See V100-RC.md; rerun Windows acceptance with 1.0.0.
- Documentation review against live UI; source audit/choice of licence;
  then and only then create repository and publish approved binary/source.

For the current selected project licence, restored artwork and final publication gates, see [PUBLICATION-AUDIT.md](PUBLICATION-AUDIT.md).
