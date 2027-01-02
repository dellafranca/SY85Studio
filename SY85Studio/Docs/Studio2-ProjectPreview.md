# 2.0-dev.26 - audition the actual project patch

Standalone SY85 only. Stop the physical sequencer before auditioning; keep it stopped and do not operate its panel while the short preview transaction runs. The project graph stays unchanged on screen.

Click a track, choose an Instrument; click a layer, choose a Voice; click its Sound, choose a waveform. The Browser makes one local assignment and schedules an automatic preview when enabled. Click the current Browser row again to replay, even with automatic preview off. Normal selection/history/refresh does not replay stale assignments. A busy MIDI transport can delay a request briefly; selection or connection changes cancel it.

For a confirmed live Song, the preview verifies the actual Song number and mixer, then temporarily switches to Voice or Performance, backs up the original edit buffer, loads and reads back the candidate, plays a short note, then verifies and restores the original buffer and Song. No stored patch or Song bank is written. The Sound/waveform audition uses its modified Voice bytes (including the new waveform), not the original stored Voice. A Layer or Sound is auditioned in isolation. A full Performance requires every enabled layer to resolve to the exact supported internal stored Voice and to have matching ranges and enable states. Those Voice bytes must be read and matched before hardware modes change. Otherwise no full-Performance preview is attempted; there is no misleading fallback to a single Voice.

A preview does **not** deploy a changed graph to Song playback. Graph assignments are still project-local. Permanent project playback/reallocation, DAW project recall, audio return/master bus, TG500 and AU remain separate milestones. The preview header and Browser status identify the temporary operation and outcome; the graph draft no longer claims live Multi editing. Native track previews may wait briefly for transport to settle instead of dropping the click.

On a mismatch, the existing session fails closed; the recovery file is retained and no blind restore is attempted. A mismatch between the expected and actual stored Voice during Performance preflight occurs before hardware mode changes: the current Song remains verified. Restore the original Song manually if a later transaction fails and follow the recovery diagnostic.

## Hardware acceptance
- With Song 2 selected and MIDI confirmed, choose track 1, assign a backed-up single Voice, and wait for the automatic preview and verified Song return.
- Select the layer or Sound, choose a drastically different preset waveform (e.g. P002 HardEp to P012 Harpsi). Listen for the new oscillator during the short automatic preview. The original Song sounds as before after return.
- Click the current waveform again to replay; undo/redo should update the local graph without emitting stray notes. Replay the current waveform to compare.
- Try an exact complete Performance and a Performance with missing or differing enabled Voices; only the exact complete candidate should be played.
- Check the original Song and mixer, and that no stored program changed. Share MIDI diagnostics/readback report if an audition stops.
