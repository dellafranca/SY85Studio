# Studio 2.0-dev.5 — combined Sound tier

After the Windows visual review of dev.4, the hierarchy now has five
visual bands: Arrangement, Tracks, Instrument, Layers and Sound.
Voice/Performance retain the last three.

The Sound band contains three separately selectable, labelled cards —
Sound, Waveform and Sample — rather than three full-width bands.
They retain their violet/coral/blue accents and their own inspector,
selection, tooltip and status. Their native relationship remains visible
through the connecting lines when known. A mapped waveform keeps a
zone picker below the cards; unverified PCM remains unavailable.

At narrower sizes the cards stack **inside the same band**, ensuring
that a long asset name does not force other bands to shrink unnecessarily.
Where needed, the combined band receives a little extra vertical space
for the zone picker; other bands remain evenly spaced.

This is a presentation-only change: graph identity, shared references,
multi-zone waveforms, draft persistence, assignment and undo/redo remain
unchanged. It sends no MIDI and writes no hardware data.

Portable regression tests cover wide/narrow, Multi/Performance, snapshot/
draft, with and without sample zones, bounds, non-overlap, and focus across
a multi-zone waveform. Native Windows/JUCE visual acceptance remains to
be performed.
