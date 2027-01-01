"""Run portable C++ test targets using a C++20 compiler."""
import argparse, os, pathlib, shlex, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
parser=argparse.ArgumentParser()
parser.add_argument('--jobs', type=int, default=1, help='Number of independent compile/test workers')
options=parser.parse_args()
if options.jobs<1: parser.error('--jobs must be positive')
root=pathlib.Path(__file__).resolve().parents[1]
compiler=shlex.split(os.environ.get("CXX","g++"))
subprocess.run([sys.executable, str(root / "Tests/fixtures/generate_synthetic.py"), "--check"], cwd=root, check=True)
fixture="Tests/fixtures/test.syx"
tests=[("v097","V097Tests.cpp",[]),("v095","V095Tests.cpp",[fixture]),("v094","V094Tests.cpp",[fixture]),("v093","V093Tests.cpp",[]),("v092","V092Tests.cpp",[fixture]),("v091","V091Tests.cpp",[fixture]),("v090","V090Tests.cpp",[fixture]),("v089","V089Tests.cpp",[fixture]),("v088","V088Tests.cpp",[]),("v087","V087Tests.cpp",[fixture]),("device_info","DeviceInfoTests.cpp",[]),("song_navigation","SongNavigationTests.cpp",[]),("audition_monitor","AuditionMonitorTests.cpp",[]),("startup_motif","StartupMotifTests.cpp",["Assets/audio/startup_motif.wav"]),("multi_dependencies","MultiDependencyTests.cpp",[fixture]),("multi","MultiTests.cpp",[fixture]),
 ("workspace_layout","WorkspaceLayoutTests.cpp",[]),("musical_values","MusicalValuesTests.cpp",[]),("hardware_follow","HardwareFollowTests.cpp",[]),("ui_scale","UiScaleTests.cpp",[]),("monitor","MonitorTests.cpp",[]),("core","CoreTests.cpp",[]),("edit","EditTests.cpp",[fixture,"Tests/fixtures/test_cutoff2.syx"]),
 ("parameters","ParameterTests.cpp",[fixture]),("combined","CombinedTests.cpp",[]),
 ("native_voice","NativeVoiceTests.cpp",[fixture]),("remote_exit","RemoteTests.cpp",[]),
 ("session_voice","SessionTests.cpp",[fixture]),("routing_policy","RoutingTests.cpp",[]),
 ("bridge_frame","BridgeTests.cpp",[]),("bridge_safety","BridgeSafetyTests.cpp",[fixture]),
 ("bridge_state","BridgeStateTests.cpp",[fixture]),("voice_automation","AutomationTests.cpp",[fixture]),("automatic_connection","ConnectionTests.cpp",[]),("editor_layout","EditorLayoutTests.cpp",[]),("envelope_graph","EnvelopeGraphTests.cpp",[fixture]),("waveform_catalog","WaveformTests.cpp",[fixture]),("patch_library","PatchLibraryTests.cpp",[fixture]),("performance","PerformanceTests.cpp",[fixture]),("exit_sequence","ExitSequenceTests.cpp",[]),("patch_browser","PatchBrowserTests.cpp",[fixture]),("performance_live","PerformanceLiveTests.cpp",[]),("effects","EffectsTests.cpp",[fixture]),("voice_readback","VoiceReadbackTests.cpp",[fixture])]
tests.append(("v100_state_compatibility","V100StateCompatibilityTests.cpp",["Tests/fixtures/v100-project-state.hex"]))
tests += [("studio_asset_graph","StudioAssetGraphTests.cpp",[]),("studio_project_codec","StudioProjectCodecTests.cpp",[fixture,"Tests/fixtures/v100-project-state.hex"])]
tests.append(("studio_dependencies","StudioDependenciesTests.cpp",[fixture]))
tests.append(("studio_arrangement_plan","StudioArrangementPlanTests.cpp",[fixture]))
tests.append(("studio_hierarchy","StudioHierarchyTests.cpp",[fixture]))
tests.append(("studio_draft","StudioDraftTests.cpp",[]))
tests.append(("studio_library_import","StudioLibraryImportTests.cpp",[fixture]))
tests.append(("studio_hierarchy_layout","StudioHierarchyLayoutTests.cpp",[]))
tests.append(("studio_voice_audition","StudioVoiceAuditionTests.cpp",[fixture]))
tests.append(("studio_sound_parameters","StudioSoundParameterTests.cpp",[fixture]))
tests.append(("studio_performance_parameters","StudioPerformanceParameterTests.cpp",[]))
tests.append(("studio_track_parameters","StudioTrackParameterTests.cpp",[]))
tests.append(("studio_patch_backup","StudioPatchBackupTests.cpp",[fixture]))
tests=[(name,"Tests/"+src,args) for name,src,args in tests]
tests += [(name,"Wave/test_"+name+".cpp",[]) for name in
 "wave1 pcm envelope filter sds sds_receive sds_session midi_framer sds_transport wav audition panic sds_encode".split()]
with tempfile.TemporaryDirectory() as temp:
 def run(test):
  name,src,args=test
  exe=str(pathlib.Path(temp)/name)
  subprocess.run(compiler+["-std=c++20","-O2","-UNDEBUG","-ISource","-IWave",src,"-o",exe],cwd=root,check=True)
  subprocess.run([exe]+args,cwd=root,check=True)
  print("PASS",name,flush=True)
 with ThreadPoolExecutor(max_workers=options.jobs) as pool: list(pool.map(run,tests))
print(f"{len(tests)}/{len(tests)} portable tests passed")
