"""Source integration checks only. No JUCE window or hardware is required."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
panel=(root/'Source/PerformancePanel.h').read_text()
fit=s.split('void fitWings(',1)[1].split('void showSamplePage(',1)[0]
split_at='  const auto plan=wingResize(' if '  const auto plan=wingResize(' in fit else '  const int centre=pref.width;'
fixed,resize=fit.split(split_at,1)
assert 'setSize(' not in fixed and ('setSideVisibility();' in fixed or fixed.count('layoutWorkspace(true)')==1)
assert resize.count('setSize(')==resize.count('layoutWorkspace(true)')==1
assert 'batch(batchingWings,true)' in fit and 'if(!batchingWings)layoutWorkspace(false)' in s
for marker in ('diagnostics.onClick=[this]{','void showHardwareBrowser(bool visible){'):
    code=s.split(marker,1)[1].split('}',1)[0]
    assert code.count('fitWings(')==1
    assert not any(t in code for t in ('updateRoutingControls(', 'resizeForPanels(', 'resized(', 'repaint(', 'sendMidi('))
layout=s.split('void layoutWorkspace(bool wingsOnly){',1)[1]
assert layout.index('editorViewport.setBounds(r)')<layout.index('if(reuseBody)return;')<layout.index('scrollBody.setSize')
assert 'scrollBody.repaint();repaint();' not in s
assert 'lcd.setBufferedToImage(true)' in s and 'scrollBody.setBufferedToImage(true)' in s
assert 'const int bank=pf::directoryBank(snapshot,l)' in panel
assert 'pf::layerFactoryVoice(snapshot,l)' in panel
assert all(k+'[l].setEnabled(internal&&!busy)' in panel for k in ('banks','programs'))
graph=(root/'Source/PerformanceRangeView.h').read_text()
ranges=(root/'Source/LayerRangeSlider.h').read_text()
assert 'if(!enabled)continue;' in graph and 'if(!active(l))return;' in graph
assert 'lamp.tint=PerformanceRangeView::laneColour(l)' in panel
assert 'enabled?PerformanceRangeView::laneColour(l)' in panel
assert 'keyRanges.onEndpoint(l,lo,n)' in panel and 'lo?pf::Field::velLow:pf::Field::velHigh' in panel
assert 'track.pickLow' in ranges and 'track.drag' in ranges and 'sendMidi' not in ranges
print('PASS matching layer colours, inactive lanes and two endpoint controls (source checks)')
print('PASS v0.58 display lookup, protected selectors and batched layout source checks')
if len(sys.argv)>1:
    archive=Path(sys.argv[1])
    assert hashlib.sha256(archive.read_bytes()).hexdigest()=='82f7df7612b8efa729f4d860cba82cd2b01d194dd44623568ce837b6999db487'
    with zipfile.ZipFile(archive) as z:
        changed={f.filename for f in z.infolist() if not f.is_dir() and (root/f.filename).read_bytes()!=z.read(f)}
        assert changed=={'CMakeLists.txt','Source/Plugin.cpp','Source/PerformancePanel.h','Source/PerformanceVoiceNames.h','Tests/PerformanceTests.cpp','Source/PerformanceRangeView.h','Tests/MusicalValuesTests.cpp','Source/EditorLayout.h','Tests/check_v053_ui.py'},changed
        old=z.read('Source/Plugin.cpp').decode()
        assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
        for start,end in [('bool sendMidi(', 'void startSds('),('void requestPerformance(', 'void showHardwareBrowser('),('void transmit(){','void timerCallback()'),('performancePanel.onEdit=', 'performancePanel.onCapture=')]:
            def section(src):return src.split(start,1)[1].split(end,1)[0]
            assert section(old)==section(s)
    print('PASS v0.57 archive digest, file comparison, processor and MIDI path checks')
