# v0.95 hardware sign-off — 21 December 2026

The maintainer confirmed successful Windows build and all four focused functional acceptance tests with Ableton Live 12 and the physical SY85.

1. Voice saved edit buffer restored to the correct slot with editor closed; live editing works.
2. Performance saved edit buffer restored; layer values and live editing work.
3. Reconnection: same hardware state resumes live editing. Changed hardware is preserved and does not overwrite the saved local state.
4. Multi saved mixer retained, explicit matching-Song confirmation and Apply/Verify work.

Graphical Performance keyboard lights when playing the physical SY85. A61 notes play the correct sound when routed from the DAW but do not light the graphic. The user rejects unnecessary tracks or mandatory additional devices; core functionality is signed off. This is a known cosmetic/MIDI Learn input limitation, not a recall or playback failure.

Preserve the single audio VST3 identity, bundled helper, MIDI routing and verified project state behavior.
