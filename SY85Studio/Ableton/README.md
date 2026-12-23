# Optional SY85 key monitor for Ableton Live Suite (0.89)

This replaces the 0.88 second physical input experiment. **The bridge never opens
the A61.** The normal two MIDI tracks and stereo audio-track editor stay in
place. A Max for Live MIDI effect on the existing MIDI track copies the host's
MIDI bytes for display, but the pass-through cable carries the unchanged MIDI
stream directly to midiout. The bridge uses a separate loopback UDP port
45887; it cannot forward these note-state packets to hardware. This also sees
notes played from clips in that track. Use one monitor device instance for
the Performance track. Multi-track merging is not supported by this prototype.

## Test the receiver without Max first

1. In SY85 Studio Audio, choose Performance and open MIDI Diagnostics > MIDI
   setup. Disconnect, set Key monitor to **Ableton MIDI monitor (UDP)**, leave
   both UMC404HD ports unchanged, Connect. Manual Disconnect must remain
   disconnected until you click Connect. The bridge status should initially say
   Waiting for Ableton MIDI monitor.
2. Hide the setup window. From the source root run:
   `powershell.exe -ExecutionPolicy Bypass -File .\Ableton\Test-KeyMonitor.ps1`
3. C3 should light for roughly two seconds and release, with no synth sound or
   new MIDI routing. If it does not, stop and capture the bridge status. This
   isolates OSC reception from the Max device authoring step.

## Create the MIDI effect in Live

The supplied .maxpat and .js are **Max source**, not a precompiled .amxd.
Live Suite includes Max for Live. These files have been checked as JSON/JS
but have not been opened in Max or Live in the development environment.

1. Save a copy of the Live Set; leave the SY85 Studio Audio device on the audio
   track. In the Live browser, add a blank **Max MIDI Effect** to the MIDI track
   that sends channel 1 to the UMC404HD. It must be a MIDI effect, not an
   instrument. Verify its MIDI From and MIDI To remain unchanged.
2. Click the device's Edit button to open Max. Open
   `SY85KeyMonitor.maxpat` from this Ableton folder in Max as a second patcher.
   Unlock the source patcher and switch out of presentation mode. Select its
   boxes and connections and copy them. In the unlocked new Max MIDI effect
   replace its default patcher contents with the copied source.
3. Keep `SY85KeyMonitor.js` in the Max device's folder or use Max File
   Preferences to add this Ableton directory to the search path. Save the new
   device as **SY85 Key Monitor.amxd** in your User Library. Confirm the Max
   console has no missing-JS or patch-cord errors; if necessary save the JS
   alongside the device, reopen the device, or freeze dependencies in Max.
4. Close the editing window and return to Live. The bridge controller status
   should report **Ableton key monitor active (display only)**. Play a single
   note, a chord, and release. Play a MIDI clip. Confirm the synth audio sounds
   exactly as before and there are no doubled notes. Test Performance MIDI
   Learn. The Clear message clears the display should a controller ever stop
   sending a note-off.
5. Delete/bypass the experimental device if playback changes or it does not
   load. Turn the bridge Key monitor Off and reconnect. The normal three-track
   workflow remains independent.

The source snapshot sender uses OSC integers (16 bitmap bytes, one note event
counter), with a 50 ms heartbeat. No additional software MIDI driver or
physical MIDI input is opened by this mechanism. A disconnected device's
telemetry expires automatically. Only use it on a single existing track;
it is not a general-purpose MIDI router.

References for implementing the Max device:
- Cycling '74, Creating MIDI Effects:
  https://docs.cycling74.com/userguide/m4l/live_midieffects/
- Cycling '74, udpsend:
  https://docs.cycling74.com/reference/udpsend/
