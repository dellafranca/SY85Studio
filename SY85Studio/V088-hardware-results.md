# Hardware validation of v0.88 (20 December 2026)

Tested with the user's physical Yamaha SY85, UMC404HD, Komplete Kontrol A61,
Windows standalone and Ableton Live 12 Suite / SY85 Studio Audio.

- Performance keyboard lighting, key band handles and MIDI Learn passed.
- Mute/Solo controls retained through assignment and muted level editing.
- Preview during Solo, real Assign, factory-reference preview and restoration
  passed. Reversion at 4.5 seconds was confirmed and considered undesirable.
- Physical F3 BR Tromb Voice leaked above F4 even when its layer volume
  was zero, including when adjusting the physical synth. Other lower notes
  faded. Behavior followed that Voice to another layer, and disabling the
  layer stopped it. Changing FX sends affected left/right behavior. Exact
  cause unproven; not a generic M/S transmission fault.
- Multi M/S, changing Voice while muted, then restoring volume 80 passed.
- Multi pan UI and hardware parameter tracking passed; acoustic pan still
  patch-dependent / not resolved.
- Standalone and Live automatic Multi mode selection restored the intended
  Song. Live project recall kept local state including channel 2 volume 77.
  Verified mismatch permitted Apply saved mixer without manual confirmation;
  after matching, return to Multi armed live without another Apply.
- Live audio-plugin core playback/editing and physical keyboard display passed.
- Direct second A61 port monitor FAILED: opening it caused bridge
  disconnections / window disappearing. Resetting bridge-controller.txt to
  off and restarting the helper restored normal operation. Root cause (e.g.
  driver sharing) not confirmed. Do not enable a direct second input.
- MIDI setup window did not always come forward. Disconnect was overridden by
  automatic reconnect.

0.89 changes address the preview and bridge management defects. Exact new
Windows and hardware results are pending.
