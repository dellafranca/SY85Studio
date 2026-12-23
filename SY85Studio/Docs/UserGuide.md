# SY85 Studio — User guide (1.0.0 private candidate)

This Windows editor is designed for the physical Yamaha SY85. It is not a software recreation of its sample ROM or sound engine. It provides a standalone application and **one** VST3 audio effect for a stereo hardware return. No separate helper installation is needed. See QuickStart.txt for the first-time setup.

## 1. Preparation

- Back up any patch, Performance, sample and Song you care about using your normal SY85 backup method. Keep a second copy of important DAW Sets and exported SYX files.
- Connect the interface MIDI out to the SY85 MIDI in, the SY85 MIDI out to the interface MIDI in, and the SY85's stereo audio outputs to two line inputs. A connected editor needs MIDI in **and** out; audio is separate. Avoid feedback and duplicated monitoring.
- Ensure MIDI Rx/Tx, device number and bulk settings allow the intended exchange. The editor's verified single-patch workflow uses Yamaha device 1. Consult your hardware manual for exact settings; don't disable protections for unrelated operations. No hardware STORE is required to audition a patch or recall a Voice/Performance edit buffer.
- Run only one editor/plug-in against a physical instrument. A DAW project with multiple instances is not a supported shared-hardware workflow.

## 2. Installation

Use the setup executable if supplied. Close hosts first, back up previous VST3 folders outside scanner directories. Setup refuses to overwrite a manually installed bundle or a manually replaced core binary. Move the complete manually installed bundle outside the scanner before first using setup; do not mix portable copying with setup-managed installation. Existing setup-managed installations can be repaired or updated by setup. Uninstall through Windows Settings > Apps; settings and libraries are retained. The installer places the standalone in Program Files and the VST3 in Common Files/VST3. Or extract the portable ZIP: run the standalone and copy the *whole* VST3 folder including its Contents/Resources helper. No JUCE, SDK, Python, Max for Live or development environment is required to run the compiled program. The x64 Visual C++ runtime may be required. See READ-ME.txt for details.

Do not run the setup helper manually in everyday use. It is a private part of the VST3. If the first connection needs configuration, open MIDI Diagnostics > MIDI Setup, select input/output, Connect, then Hide. The editor remembers the device choices. Close the visible setup dialog and Live before running standalone; allow the hidden helper time to exit (15 seconds after last heartbeat in normal use). Don't force-close an unsaved DAW.

## 3. Standalone

Options > Audio/MIDI Settings selects the audio driver, interface and MIDI ports. The standalone can use JUCE settings MIDI, or Direct SysEx with explicit ports in MIDI Diagnostics. In the latter mode, host/managed MIDI output is muted to prevent double forwarding. ASIO is available only in builds compiled with the SDK. A standard non-ASIO build can use available Windows audio backends. Audio routing depends on the interface and host settings. Start at a low monitoring level.

## 4. DAW configuration (tested: Ableton Live 12 Suite)

### Voice and Performance — recommended single-track setup

1. Close standalone and create one MIDI track in Live.
2. Add Ableton External Instrument. Set MIDI To to the interface MIDI output and hardware receive channel (channel 1 in the tested setup).
3. Set Audio From to the stereo interface inputs connected to the SY85. Adjust gain and hardware latency as needed.
4. Insert SY85 Studio VST3 **after External Instrument** on the same track. Arm the track or set Monitor In.
5. Select Voice or Performance, play the controller and edit the hardware. Save the Live Set for project recall.

This configuration combines MIDI clips, hardware audio return and the editor on one track. The separate MIDI/audio-track configuration below is also supported.

### Multi — separate MIDI tracks and shared audio return

Create one MIDI track per required part, routed to the hardware interface and corresponding MIDI channel. Set Monitor In (or arm with Auto). Create one stereo audio track from the physical synth, set Monitor In, and insert one SY85 Studio VST3 on that return. Avoid duplicate monitoring and multiple editor instances. See section 8 for Song recall precautions.

In both setups the VST passes audio through and sends patch/setup SysEx via the bundled helper; Live sends performance notes directly to the hardware. The routing selector should read **Ableton MIDI + automatic SysEx**. Use MIDI Diagnostics > MIDI Setup if ports are not connected; leave Key monitor Off for normal operation. Do not send notes via the helper a second time. Save a Live template or track preset if useful. The optional key tap is not required; DAW notes may not illuminate the editor keyboard.

## 5. Voice mode

Open Browser, search or select a bank, category or slot. Clicking a hardware Voice performs the corresponding selection and reads the current edit buffer. Factory-reference names may differ from your instrument's customised memory. The LCD shows the actual received name after successful readback. A green Live editing status permits supported changes to be sent as you adjust controls; a local/offline status means values are staged only.

Pages include filter, amplitude/pitch envelopes, LFO, modulation, assignable controls, voice/effects and FX parameters. Use Restore selected to restore the original received value for the selected parameter. Show EG Graph enables graphical envelopes where supported. Waveforms displays the reference catalogue and supported sample tools; this is not a ROM audio extraction facility.

Shift-drag for finer adjustment. Use Undo (Ctrl+Z) and Redo (Ctrl+Y) where available in Patch Actions. Undo is scoped to the current patch/authorised editing session, not a replacement for exported backups. Alt+Left/Right or the browser Previous/Next controls navigate in the relevant scope when a text-edit or modal control is not active (see actual button tooltips; host keyboard shortcuts can intercept keys).

## 6. Performance mode

Select a Performance in Browser. Up to four layers can be enabled, assigned to Voices, auditioned and edited with volume, tuning, transpose, pan, FX send and velocity ranges. Use M/S for temporary mute/solo; reset before saving or comparing a permanent patch. FIND opens the Voice picker for the chosen layer; auditioning is temporary, and Assign commits the selection.

Drag key-range edges or the band in the keyboard view; double-click a range handle and play the physical SY85 or click an on-screen key to learn. A clicked key can audition via the synth. When using the VST, direct hardware input can light the graphic; notes sent by your DAW straight to the synth aren't necessarily visible here. Use the physical keyboard or click the graphical key for reliable Learn without extra setup.

## 7. Effects

The Voice and Performance effects panels display routing, processor types, levels and supported parameters. Read synth reads the current state. Optional advanced controls include Mark baseline, Copy FX report, Shared FX and Auto apply where supported. The safe editable subset is based on verified mappings; unsupported/packed/inferred parameters remain protected or read-only. Do not assume all Yamaha effect types have a fully editable parameter mapping. If a parameter is greyed/protected, edit it on the physical instrument and receive/read back. Beware that receiving replaces local values.

## 8. Multi (Song mixer)

Enter Multi, stop the hardware sequencer and select a Song. The editor can read Song names and associated mixer data; it verifies the current Song number and mixer before arming Live mixer. If it requires confirmation, check the actual hardware LCD and confirm the matching Song. The 16-part mixer supports enable, patch type and bank/slot, volume, pan, shift, tune and supported routing/sends. Set each DAW track to its corresponding MIDI channel.

VCE pan delegates to the selected sound; disable it to use Multi pan. For the Multi FX source, the DRY 1/2 switches control direct routing, and Send controls the FX send: with dry paths disabled, Send 0 can produce silence. Patch FX source uses patch settings, so the Multi dry/send controls are intentionally inactive. Individual effects can affect stereo results. Use stereo meters and listen with dry routing for pan tests.

On explicit Multi selection, a saved mixer is retained locally if hardware differs. Use Verify mixer to compare; Apply saved mixer is an explicit write to the matching Song's mixer. Never confirm an unrelated Song. Confirm, apply only if intended, then verify 16 parts. The built-in sequencer's musical data is not edited by this application.

When a saved DAW Set containing Multi is opened, the VST attempts a **one-shot automatic mixer restore**, even with the editor closed. Use this workflow only with the SY85's internal sequencer stopped and not recording; leave front-panel mode, Song selection and other external control changes alone while restoring or editing live. The editor sends the documented remote STOP and SONG commands, navigates using Song Setup (SS) readbacks, checks the addressed mixer and matching eight-character Song name, then applies supported mixer parameters in small batches with SS checks. STOP/SONG have no acknowledgement and SS does not report playback or active mode; the editor cannot independently guarantee either. The final numbered Song and mixer readback must match before offering Live Multi editing. A matching number and name are not a unique identifier: if you have replaced or renamed Songs, check before opening a saved Set.

The editor never transmits a Song bulk dump, sequence event data, tempo, setup edits or shared FX algorithms during recall. It keeps the destination's individual output and FX stage flags; supported dry/send controls follow the saved mixer as appropriate. A timeout, mismatch, unsupported assignment, observed conflicting edit or cable loss aborts without auto retry; the local saved mixer is retained, but any changes already sent may remain on the synth. Use a backup/test Song for first-time testing. If the editor has been closed after a live handover, confirm/verify again whenever its authority is uncertain.

## 9. Save, restore and reconnection

Patch Actions exposes Receive, Send to Edit Buffer, import/export SYX and librarian commands appropriate to each mode. Receive can replace local changes; Send replaces the hardware edit buffer (not a permanent stored bank write). Back up first and select the correct Voice/Performance slot before manual Send. An edit-buffer name appearing on the physical display is not confirmation of a permanent stored slot. The programmer can separately choose hardware STORE only if they really wish to preserve edits.

DAW saves embed the active Voice/Performance snapshot and a reference to the slot when available. On reopen, validated projects wait until MIDI/host readiness, select the slot, recall the saved edit buffer and read back before enabling Live editing. Allow up to about 50 seconds from loading. If local state is retained, do not overwrite the Set; copy diagnostics and manually recover if needed. A1 is a fallback carrier for older saves without slot metadata.

Reconnecting is different from loading a project. It reads and compares without automatic writes or program selection. Matching hardware re-enables live editing. If hardware differs, keep the local edits, or explicitly Receive or Send from Patch Actions after checking the target. Multi reconnection does not automatically reapply the mixer; verify/select the intended Song before using the explicit Apply command. Automatic Multi restore is limited to loading a saved DAW Set, not subsequent reconnects.

## 10. Library, samples and diagnostic tools

Librarian collects patches locally; supported import/export uses SYX. Do not publish or redistribute other creators' patches without permission. Device Information is available through the connection indicator; diagnostic data include supported readbacks and raw messages. Sample Tools can request compatible sample data via SDS and export received audio as WAV, or audition supported samples in standalone. Transfers depend on available SY85 sample RAM and supported hardware/SDS behaviour. Factory wave ROM and original synthesizer audio are not included; protected mappings are not inferred as writable.

## 11. Troubleshooting

| Symptom | Check |
|---|---|
| No sound | Physical volume, line inputs, audio monitor, MIDI To channel, Song/channel enable, mute/solo, FX routing/dry/send |
| No connection | Correct interface ports; two MIDI cables; device 1; quit standalone/other helpers; reconnect from MIDI Setup |
| Plug-in missing after upgrade | Rescan VST3 system folder; do not save the broken Set over the original; restore the backup bundle |
| Local edits only | MIDI ready does not prove patch authority; Receive or Send deliberately after checking current patch; compare mixer |
| Keyboard graphic not illuminated | Physical SY85 notes work; the audio VST cannot directly see notes on other MIDI tracks. Playback is unaffected |
| Failed startup restore | Copy MIDI Diagnostics before changing slots; note physical mode/slot, editor version and routing |
| Sample audition unavailable | Return to hardware mode; dry audition is standalone-only, not the audio VST |
| Locked files during installation | Save/quit DAWs and standalone, hide/close setup window, wait 15 seconds, try again |

## 12. Community project

Independent personal project, provided as-is. No promise of support, bug fixes, release schedule or compatibility with untested hosts/hardware. Back up before editing. Public release and dependency/asset clearance are pending. SY85 and Yamaha identify the compatible instrument; this is not a Yamaha product.

Click the SY85 STUDIO title for About information. This independent, unofficial editor is not affiliated with, endorsed by or sponsored by Yamaha Corporation. Original project code: AGPL-3.0-only; see ProjectLicense.md.
