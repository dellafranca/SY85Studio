# v0.94 hardware acceptance — 21 December 2026

The maintainer compiled and tested standalone and the audio-track VST3 in Ableton Live 12 with the physical SY85.

- Single renamed plug-in, SY85 Studio, was installed and displayed; existing Set opened.
- Automatic Voice and Performance project hardware recall did not pass. The restored editor snapshot was retained, but the physical Voice remained at a different slot. A manual Send to Edit Buffer sounded/displayed the recalled patch while the previous program slot was still selected. Selecting another stored Voice and returning restored the original slot's stored sound; no permanent Store operation was reported.
- Example: project saved with SP Makro cutoff 43; synth physically on SP Movie. Diagnostics reported host snapshot restored, then "Patch synchronisation incomplete | Local patch retained", then "SysEx bridge connected". This is evidence of premature recall failure, not definitive evidence of the exact cancellation path.
- Read-only matching reconnect restored live edit authority; changing the physical patch while disconnected left the local snapshot intact and live editing disabled.
- Multi dry 1/2 routing and pan passed. Multi explicit saved-mixer application passed after confirming the matching Song on the physical instrument.

v0.95 targets startup sequencing and diagnostics. Do not retest all unrelated features unless a regression appears.
