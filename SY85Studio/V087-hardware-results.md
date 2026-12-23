# 0.87 user hardware validation — 20 December 2026

Confirmed by the user in standalone: Performance keyboard lights correctly, endpoint and whole-band dragging, MIDI Learn and reset; both mute/solo controls and muted-layer volume retention; automatic voice assignment; ordinary-internal Find Preview (factory-reference limitation); Multi controls during mute/solo, logical level restoration on channel 1; Part 2 preview; Multi verification preserves Live status.

Confirmed in Live 12 Suite on Windows: both VST3s discovered and the audio-effect plug-in opened and connected. Two MIDI tracks direct to UMC404HD channels 1 and 2, one audio track monitoring 1/2 through SY85 Studio Audio. Piano and bass played independently, bridge preview worked with both MIDI monitors off, part volumes edited independently. Saved Multi state recalled locally with bass volume 77. With browser closed, Voice and Performance modes loaded correctly. Returning to Multi retained the mixer but required Enter SONG mode, physical confirmation and Apply saved mixer; those actions worked. Real-time Voice cutoff through the audio effect worked.

Issues observed: no obvious handles or learn feedback, malformed heading character, M/S reset on voice assignment, factory-reference preview disabled until assignment converted the reference, pan fader cramped. Audible pan issue established earlier on physical hardware too; effects routing suspected, not resolved. A61 played via the direct MIDI tracks but its notes were not visible in the Performance mapping of the audio-track plug-in.

These user reports are hardware evidence for 0.87, not final validation for 0.88.
