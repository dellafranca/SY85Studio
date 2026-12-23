# SY85 Studio — Windows build

Extract the replacement ZIP so that the source is at C:\Development\SY85Studio (or use your own folder). Keep the v0.97 ZIP and a copy of the original Live Set. Save and close Ableton Live and all other DAWs before building. Close standalone and any old MIDI bridge.

For the private 1.0.0 installer test, first install Inno Setup 6.3 or newer on the developer machine from its official distribution, or run:

```powershell
winget install --id JRSoftware.InnoSetup -e -s winget -i
```

First obtain the signed runtime prerequisite as described in [V0991.md](V0991.md).

Then build in PowerShell (do **not** use -Install for the setup acceptance test):

```powershell
Set-Location "C:\Development\SY85Studio"; powershell.exe -ExecutionPolicy Bypass -File .\Build.ps1 -Configuration Release -AsioSdkDir "C:\SDKs\asiosdk" -RequireInstaller 2>&1 | Tee-Object -Variable buildOutput; $buildExit = $LASTEXITCODE; $buildOutput | Out-String -Width 4096 | Set-Clipboard; "Build exit code: $buildExit"
```

Save and close all hosts manually first. The build must yield a setup EXE, portable ZIP and SHA256SUMS.txt in one unique dist folder. Follow V098.md before moving a previous bundle or running setup.

Specify `-JuceDir` if JUCE is not under OneDrive Documents; omit `-AsioSdkDir` if standalone ASIO is not needed. `-OpenIDE` opens the generated solution. Developer -Install is opt-in and refuses a setup-owned installation. The default builds **only one VST3**, plus standalone, helper and regression tests. The complete VST3 folder includes the helper; do not copy just the internal VST3 module.

- VST3: `build\SY85StudioFX_artefacts\Release\VST3\SY85 Studio.vst3`
- Private bundled helper: `Contents\Resources\SY85Bridge.exe` inside the above folder.
- Standalone: `build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe`

The native helper needs neither Python nor a separate installation. The setup dialog uses the existing saved MIDI port preferences.

**Developer migration:** since v0.94, -Install installs a single VST3 named `SY85 Studio.vst3` using the previously tested audio-effect class codes (Syst/SyFx) and unchanged session format. Both old historical bundle names are automatically moved into a uniquely named backup under %LOCALAPPDATA%\SY85Studio\VST3-backups. `-RetireLegacyVst3` is accepted for compatibility but no longer required. The previous experimental MIDI VST3 is no longer built; use an archived v0.93 source if that old class is required. Custom VST scan directories are not modified. Rescan and test a copy of any existing Set. The rename was tested in the existing Ableton Set in v0.94; other hosts and clean installations still need validation. If an old project reports a missing plug-in, don't save it over your backup. Close all DAWs, move the newly installed bundle out of the scanned folder, restore the previous audio bundle from the backup and rescan.

Close standalone before starting Live; close Live and the visible MIDI Setup window before running standalone again. The hidden helper should exit after 15 seconds without a heartbeat. Do not open multiple editors against the same physical synth. See [V098.md](V098.md) for installer tests, [Ableton/README.md](Ableton/README.md) for the optional host MIDI note monitor, and [V087.md](V087.md) for the initial audio-track workflow.

## v0.98 private distribution preparation

A successful Release build now automatically verifies binary versions and
packages a portable ZIP before installing. Use **-SkipInstaller** for only
the ZIP; if no Inno Setup is found, the default also produces only the ZIP.
Use -SkipPackage to skip creation of distribution artifacts while still
validating the Release binaries. Debug builds never generate release packages.
-Package is still accepted for compatibility.

To prevent the v0.96 stale Win32 version-resource problem, Build.ps1 compares
the configured-version stamp with CMake's project version. If it is absent
or differs, the previous generated build tree is moved to a unique folder
under build-backups, and a clean build is made. This preserves the old files;
the backups can consume several GB, so manually remove unneeded backups after
confirming the new build. A matching version reuses the directory normally.
The stamp is written only after the build, tests and metadata/package checks.
Do not copy old files from backups into the new build tree.

Use -RequireInstaller to fail before building if the compiler is absent, and
fail packaging if setup cannot be generated/verified. Normal Release builds
still support a portable-only candidate. Do not use -Install for testing
setup: that option would first create a manual VST installation. Developer
-Install is blocked when a machine installer ownership record exists.

The installer refuses pre-existing unmanaged directories and altered core
binaries, rather than silently overwriting them. It uses a stable AppId and
tracks installer ownership in the native HKLM registry. For manual migration,
use Release/Backup-ManualVst.ps1 after closing all hosts (read-only by default;
-Backup makes a unique reversible backup outside scan directories). Use
Release/Test-Installation.ps1 to verify package hashes and installed bytes,
or -Uninstalled after uninstalling. Both are developer scripts, not bundled
with binaries. See V098.md for the sequence and known limits.

v0.98 passed maintainer installation and reinstallation tests. v0.99.1 passed maintainer clean-machine validation; rerun Windows acceptance for 1.0.0. See V100-RC.md. Per-user Inno Setup 6 installations are detected automatically. Use Inno Setup 6.x (6.3 or newer); other compiler architectures are not validated.

For initial publication preparation, see Release/PUBLICATION-AUDIT.md. After a successful build, run `powershell.exe -ExecutionPolicy Bypass -File .\Release\Collect-DependencyEvidence.ps1` to create and copy the local audit summary. It collects fingerprints, not a complete corresponding source bundle.

## 1.0.0 final distribution

See Docs/SourceAccess.txt. The release maintainer can invoke Release/Finalize-Release.py with the verified private dependency snapshot and the original Microsoft runtime. This runs the Release build and tests, verifies notices and packages corresponding source alongside the binaries. It never installs or uploads.
