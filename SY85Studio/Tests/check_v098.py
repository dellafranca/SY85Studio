from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
cpp=(root/'Source/Plugin.cpp').read_text()
bridge=(root/'Bridge/NativeBridge.cpp').read_text()
cmake=(root/'CMakeLists.txt').read_text()
effects=(root/'Source/EffectsPanel.h').read_text()
panel=(root/'Source/PerformancePanel.h').read_text()
picker=(root/'Source/SlotPicker.h').read_text()
assert 'VERSION 0.98.0' in cmake or 'VERSION 0.99.1' in cmake or 'VERSION 1.0.0' in cmake
assert 'PLUGIN_CODE Sy85 FORMATS Standalone' in cmake and 'PLUGIN_CODE SyFx FORMATS VST3' in cmake
assert 'NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE VST3_CATEGORIES Fx' in cmake
assert 'midi.clear();return; // exact audio passthrough' in cpp
assert 'full?sendPreviewBuffer(previewBase):sendReference' in cpp and 'previewEnd=previewBufferAt+300' in cpp
assert 'previewEnd=nowMs()+4500' not in cpp
assert 'juce::TextButton hear' not in picker
assert 'listBoxItemClicked' in picker and 'selectedRowsChanged' in picker and 'intent.queue' in picker
assert 'automatic(layer&&canHear)' in picker and 'intent.cancel();stopTimer()' in picker
assert 'multiLive.arm(hardware)&&multiLive.settled(saved)' in cpp
assert 'Hardware differs; no automatic mixer writes' in cpp
assert 'fx::observe' in cpp and 'chooseEffectCommand' in cpp
assert 'fx::captureReport(snapshot,baseline)' in effects and 'captureState.canCopy(blocked)' in effects
assert 'captureState.begin();refresh()' in effects and 'voiceEffects.finishRead(true)' in cpp
assert 'performancePanel.finishEffectRead(sy85::pf::layout' in cpp
assert 'mergeMonitoredFxReadback(tx.base,tx.held,reply' in cpp
assert 'processor.rememberPerformance(*merged,true)' in cpp
assert 'monitor=tx.held' in cpp and 'fxMaskUncertain&&!verifyOnly&&!slotRead' in cpp
assert 'if(fxMonitor){' in cpp and 'if(held.active()){fxMonitor=FxMonitorTransaction' in cpp
assert 'onEffectRouting=[this](int value){return chooseEffectRouting(value,true);}' in cpp
assert 'fxPanel.setMonitoring(m.active())' in panel
assert 'manuallyDisconnected()||window->panel->reconnectSaved()' in bridge
assert 'setAlwaysOnTop(false)' in bridge and bridge.count('juce::MidiInput::openDevice(')==1
assert 'parseHostKeys' in bridge and 'hostKeyPort,"127.0.0.1"' in bridge
patch=json.loads((root/'Ableton/SY85KeyMonitor.maxpat').read_text())['patcher']
links=[(l['patchline']['source'][0],l['patchline']['destination'][0]) for l in patch['lines']]
assert ('in','out') in links and ('in','tap') in links and ('tap','send') in links
assert ('tap','out') not in links and ('send','out') not in links
browser=(root/'Source/HardwareBrowser.h').read_text()
keys=cpp[cpp.index(' bool keyPressed('):cpp.index(' bool editBusy() const')]
assert '!processor.standalone()' not in keys
for guard in ['showLibrary','showSamples','showWaves','processor.isNative()','browserBusy()','hasOutgoingMidi()','hasPendingUiCommands()','!hasInput()','!hasOutput()','!mods.isAltDown()','isShiftDown()','isCtrlDown()','isCommandDown()','juce::TextEditor','juce::ComboBox','juce::Slider','getCurrentlyModalComponent()','!belongs','hardwareBrowser.navigateShortcut']:
    assert guard in keys, guard
assert 'return step(delta)' in browser and 'list.addKeyListener(listener)' in browser
assert 'adjacentBrowserRow(rows,selected(),delta,songScope)' in browser
assert cmake.count('EDITOR_WANTS_KEYBOARD_FOCUS TRUE')==2
assert 'hardwareBrowser.addNavigationListener(this)' in cpp and 'hardwareBrowser.removeNavigationListener(this)' in cpp
assert 'centreSurface.setWantsKeyboardFocus(true)' in cpp and 'browserWing.addKeyListener(this)' in cpp
assert 'deferredBrowse.start(p,epoch,nowMs())' in cpp and 'tickDeferredBrowse()' in cpp
assert 'setMonitor(0,3)' in cpp and 'return editBusy()||(monitor.active()&&!showPerformance)' in cpp
assert 'getToggleState()&&synced&&!blocked&&!monitoring&&!captureState.pending' in effects
assert 'sl.onDragEnd=[this]{dragging=false;if(onHistoryGesture)onHistoryGesture(false);finishAuto();}' in effects
assert 'c->shared&&!sharedMappings.getToggleState()' in effects
assert 'withPatchAuthority(epoch,performance' in cpp
assert 'setAudioKeySource(processor.audioEffect())' in cpp
print('PASS v0.98 source wiring; scoped shortcuts, deferred browse and guarded optional FX; original class identities, optional tap, Multi recall and bridge safeguards preserved')
assert 'songCatalog.begin(nowMs(),missingOnly)' in cpp
assert 'multiLive.active()||(multiAuthority()&&multiLive.settled' in cpp
assert 'withMultiAuthority(songCatalogEpoch' in cpp
assert 'startSongScan(true)' in cpp
assert 'panReport=juce::String(sy85::multi::panReport(saved,hardware))' in cpp
assert 'Copy Multi pan report' in cpp
assert 'processor.readMulti().raw==panReportExpected' in cpp
assert 'history.step(before,epoch,redo' in cpp
assert 'Undo (Ctrl+Z)' in cpp and 'Redo (Ctrl+Y)' in cpp
assert 'if(historySnapshot()!=expected)return;' in cpp
assert 'recordHistory(expected,next,sy85::fx::candidateEdit(expected,next,true))' in cpp
assert 'velocities[l].onHistoryGesture=' in panel
print('PASS v0.98 read-only catalogue/report, guarded history and verified FX wiring')

fine=(root/'Source/FineSlider.h').read_text()
location=(root/'Source/BridgeLocation.h').read_text()
build=(root/'Build.ps1').read_text()
multi=(root/'Source/MultiPanel.h').read_text()
assert cmake.count("FORMATS VST3")==1 and "BUILD_LEGACY_MIDI_VST3" not in cmake
assert 'PLUGIN_CODE SyFx FORMATS VST3 PRODUCT_NAME "SY85 Studio"' in cmake
assert 'sy85_bundle_helper(SY85StudioFX)' in cmake and '/Resources/SY85Bridge.exe' in cmake
assert 'GetModuleHandleExW' in location and 'bundledBridgePath' in location
assert 'Install-SY85Bridge -Source' not in build and 'Assert-BundledHelper $installedFx' in build
assert 'setSliderSnapsToMousePosition(false)' in fine and 'fineDragExtent' in fine and 'restoreNormal()' in fine
assert 'FineSlider volume,pan,shift,tune,send' in multi and 'multiColumnWeights' in multi
assert 'rangeDragMotion' in (root/'Source/LayerRangeSlider.h').read_text() and 'rangeDragMotion' in (root/'Source/PerformanceRangeView.h').read_text()
assert 'routeDescription' in (root/'Source/Multi.h').read_text()
assert 'bridgeIdleExpired(openedAt,lastHello,now())' in bridge and '!isShowing()' in bridge
print('PASS v0.98 precision, single default VST3, loaded-module helper, dry routing and hidden helper idle release wiring')

recall=(root/'Source/ProjectRecall.h').read_text()
assert 'if(size>0&&!standalone()){if(multiActive)beginMultiRecallLocked();else beginRecallLocked(true);}' in cpp
assert 'if(!projectRecall.active()&&connected&&!lost&&reconnectVerificationPending)' in cpp
assert 'reconnectVerificationPending=false;beginRecallLocked(false)' in cpp
assert 'void serviceRecallTransport()' in cpp and 'bridgeClient.start();' in cpp
assert 'serviceRecallTransport();\n  juce::ScopedLock guard(sessionLock);' in cpp
assert 'setTransactionListening(true)' in cpp and 'drainBridgeUi' in cpp
assert 'if(normalise(b,perf)!=target)' in recall
assert 'else request(Phase::verify)' in recall
assert 'if(!restore){finish(Result::verified);return;}' in recall
assert 'case Phase::beforeWrite:step(target' in recall
assert 'Syst PLUGIN_CODE SyFx' in cmake and 'JUCE_VST3_CAN_REPLACE_VST2=0' in cmake
assert 'Field::dry1' in multi and 'Field::dry2' in multi and 'DRY 1/2' in multi
assert 'Move-Item -LiteralPath $old -Destination $archive' in build
assert 'Assert-BundledHelper $stagedBundle' in build
print('PASS v0.98 headless recall, read-only reconnect, single renamed VST, dry controls and reversible install wiring')

assert 'recallStartup.ready(now,prepared,link)' in cpp
assert 'recallEpoch=midiEpoch();recallStartup.hostTransition(clockMs())' in cpp
assert 'if(lost&&projectRecall.restoring()&&!projectRecall.waiting())' in cpp
assert 'projectRecall.cancel("MIDI lost after selection; no automatic write retry")' in cpp
assert 'processor.takeRecallTrace()' in cpp
assert 'if(!processor.recallBusy()&&!active&&!launchAttempted' in cpp
assert 'RecallStartup::timeoutMs' in recall
assert 'if(!(projectRecall.active()&&projectRecall.waiting())&&!(multiRecall.active()&&multiRecall.waiting()))return;' in cpp
print('PASS v0.98 worker-owned startup, host lifecycle preservation, bounded lease retries, startup gate and trace wiring')

package=(root/'Release/Package.ps1').read_text()
installer=(root/'Release/SY85Studio.iss').read_text()
assert '[switch]$Package' in build and 'if ($Package -and $Configuration -ne' in build
assert build.index('ctest.exe') < build.index("Release\\Package.ps1")
assert 'Assert-X64Pe' in package and '0x8664' in package and '0x20b' in package
assert 'Bundled MIDI helper is stale' in package and 'Version mismatch' in package
assert 'Unexpected VST3 bundle file' in package and 'ReparsePoint' in package
assert 'CreateFromDirectory' in package and 'Get-FileHash -InputStream' in package
assert 'ZIP byte verification failed' in package and 'PAYLOAD-SHA256.txt' in package and 'SHA256SUMS.txt' in package
assert 'Move-Item -LiteralPath $artifacts -Destination $final' in package and 'finally' in package
assert 'Contents\\Resources\\SY85Bridge.exe' in package
assert 'Source: "{#PayloadDir}\\VST3\\SY85 Studio.vst3\\*"; DestDir: "{commoncf64}\\VST3\\SY85 Studio.vst3"' in installer
assert 'ArchitecturesInstallIn64BitMode=x64compatible' in installer
assert 'CloseApplications=no' in installer and 'RestartApplications=no' in installer
assert '[Run]' not in installer and '[UninstallDelete]' not in installer
assert 'SY85 Studio Audio.vst3' in installer and 'DirExists(Legacy)' in installer
for name in ['QuickStart.txt','UserGuide.md','KnownIssues.md','ThirdPartyNotices.md']:
    assert (root/'Docs'/name).is_file() and name in package
for name in ['Barlow-OFL.txt','DMMono-OFL.txt']:
    assert name in package and (root/'Assets/fonts'/name).is_file()
probe=(root/'Tests/Probe-ControllerSharing.ps1').read_text()
assert 'if($DeviceId -lt 0)' in probe and 'Read-only device list; no MIDI ports opened.' in probe
assert 'midiInOpen' in probe and 'midiOut' not in probe
assert 'midiInClose' in probe and 'finally' in probe
assert 'DAW|UMC|SY85' in probe and 'Probe-ControllerSharing' not in package
assert not (root/'test_decoder.py').exists()
assert '/Evidence/' in (root/'.gitignore').read_text()  # private evidence must not be published
assert 'Physical MIDI only by default' in (root/'Source/PerformanceRangeView.h').read_text()
print('PASS v0.98 release staging allowlist, installer scope, notices, optional diagnostic and source-cleanup wiring (static checks)')

# v0.98 guarded background Multi recall/Release versioning
mr=(root/'Source/MultiProjectRecall.h').read_text()
assert 'remoteStop(true)' in mr and 'remoteStop(false)' in mr
assert 'nav.begin(song()' in mr and 'sameSongName(raw,saved_)' in mr
assert 'target_=mergeMixer(raw,saved_)' in mr and 'stream.flush(target_,3' in mr
assert 'case Phase::checkAfter:requestFrame(songsetup::request()' in mr
assert 'differences(target_,raw)' in mr
assert 'serviceMultiRecallLocked(connected,lost)' in cpp and 'if(!projectRecall.active()&&!multiRecall.active()&&!multiRecallProof)bridgeClient.drain(frames);' in cpp
assert 'multiRaw=multiRecall.actual();multiRecallProof=true' in cpp and 'processor.takeMultiRecallProof()' in cpp
assert 'Multi restore stopped' in cpp and 'observeVerified' in cpp
assert 'if(!processor.recallBusy()&&!processor.multiRecallOwned())processor.bridgeConnection().discardCommands()' in cpp
assert "$autoPackage=($Configuration -eq 'Release' -and !$SkipPackage)" in build
assert 'Move-Item -LiteralPath $build -Destination $oldBuild' in build
assert '.sy85-configured-version' in build and '-ValidateOnly' in build
assert build.index('ctest.exe') < build.index('Release\\Package.ps1') < build.index('Move-Item -LiteralPath $stagedBundle')
assert cmake.count('VERSION ${PROJECT_VERSION}')==3
assert 'getApplicationVersion() override{return SY85_STUDIO_VERSION;}' in bridge
assert 'SY85_STUDIO_VERSION="${PROJECT_VERSION}"' in cmake
assert 'if($ValidateOnly)' in package
print('PASS v0.98 worker ownership, no blind automatic writes, Release version stamp and packaging-before-install wiring')

assert '[switch]$RequireInstaller' in build and '-RequireInstaller:$RequireInstaller' in build
assert build.index('Find-InnoSetup $IsccPath') < build.index('& $cmake -S')
assert 'Get-SY85InstallOwnership' in build and 'Setup owns the installed bundle' in build
assert '[switch]$RequireInstaller' in package and 'Assert-SetupPe $setup' in package
assert 'Unexpected staged release artifacts' in package
for define in ['StandaloneSHA','VstSHA','BridgeSHA']:
    assert '/D'+define+'=' in package
    assert '#ifndef '+define in installer and 'ValueName: "'+define+'"' in installer
assert 'AppId=SY85Studio.Windows' in installer and 'VersionInfoVersion={#AppVersion}.0' in installer
assert 'SetupLogging=yes' in installer and 'PrepareToInstall' in installer
assert 'InitializeUninstall' in installer and 'CurUninstallStepChanged' in installer
assert 'CheckCore' in installer and 'GetSHA256OfFile' in installer and 'ComparePackedVersion' in installer
assert 'Existing manual or incomplete installation' in installer and 'A binary was replaced outside setup' in installer
assert 'FileExists(Bundle)' in installer and 'SafeTree(Bundle)' in installer
assert 'OPEN_EXISTING' in installer and 'OpenExistingFile(Path, $C0000000, 0, 0, 3, $80, 0)' in installer
assert 'Root: HKLM64' in installer and 'uninsdeletevalue' in installer
assert '[InstallDelete]' not in installer and '[UninstallDelete]' not in installer
assert 'PAYLOAD-SHA256.txt' in installer
backup=(root/'Release/Backup-ManualVst.ps1').read_text()
verify=(root/'Release/Test-Installation.ps1').read_text()
owner=(root/'Release/InstallOwnership.ps1').read_text()
assert 'RegistryView]::Registry64' in owner and 'SY85Studio.Windows_is1' in owner
assert 'if(!$Backup)' in backup and 'Move-Item -LiteralPath $p -Destination $archive' in backup
assert 'Remove-Item' not in backup and 'Stop-Process' not in backup
assert 'Get-SY85InstallOwnership' in backup and 'ReparsePoint' in backup
assert 'if($Uninstalled)' in verify and 'Installed file differs or is missing' in verify
assert 'Unexpected/duplicate ZIP entry' in verify and 'Installer ownership mismatch' in verify
assert 'Remove-Item' not in verify and 'Move-Item' not in verify
assert 'Backup-ManualVst.ps1' not in package and 'Test-Installation.ps1' not in package
print('PASS v0.98 required installer, staged PE/hash checks, unmanaged-install refusal, guarded upgrade/uninstall and read-only verification (static checks)')
