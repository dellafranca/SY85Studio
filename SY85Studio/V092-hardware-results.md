# v0.92 hardware acceptance (21 December 2026)

User-tested on the physical Yamaha SY85, Windows standalone and Ableton Live 12.
This record is based on the user's screenshots and test replies, not a local Windows build.

- Voice, Performance and Multi Undo/Redo worked.
- Hall 2 and the existing guarded FX workflows worked in the tested cases.
- Automatic Song catalogue displayed all ten names (Song 1 Synergy, Song 2 custom name, Songs 3–10 InitSong). Local mixer required explicit refresh/apply when saved and hardware data differed.
- Ableton VST3 temporarily appeared missing after a build/rescan and returned. Audio-track editor worked subsequently.
- Channel 1 FX Send field displayed only a usable number box, not a visible track.
- Desired precision interaction: hold Shift while dragging for slower adjustment.
- Multi pan verification: Channel 1 L31 raw 01 and R31 raw 3F both matched the hardware readback, with both checksums valid and zero compared mixer field differences. Channel 1 FX send zero silenced the sound; changing send back to 127 restored it. With Channel 2 disabled, the user initially still heard no useful change of pan. Subsequent "works" response does not independently establish the exact dry-routing configuration.
- Channel 1 stored FX source raw 0C, bank raw 00, assignment C8. The subsequent report confirms correct pan value transmission, not the acoustic stereo path.

These are regression observations, not a claim that every hardware configuration or effect has been validated.
