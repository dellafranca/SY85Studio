# Studio 2.0-dev.6 — temporary Voice audition

The Windows dev.5 screenshots confirmed both the five-tier Multi and
three-tier Performance views and branch/inspector navigation. Compact
track numbers are now fitted rather than abbreviated.

The Sound inspector adds **Audition on SY85** for a preserved, valid
normal Voice with matching recognised preset-wave metadata. A ROM
waveform reference is sufficient for hardware audition; the application
does not synthesise or claim to possess its sample data. Missing,
unresolved, card/RAM, opaque/drum and graph-edited sample mappings are
not eligible. The first increment is standalone only: put the main
editor/hardware in Voice mode and receive/synchronise a Voice first.
No implicit mode switch, program select, bank write or host/draft edit.

An explicit audition:
1. Takes ownership of the session while the editor is modal.
2. Requests and checks the existing hardware edit buffer against the
   current editor snapshot, before sending anything that changes a Voice.
3. Saves the original to a uniquely named recovery SYX in the existing
   application-data Recovered Patches folder before any candidate write.
4. Sends only the candidate's device-1 **Voice edit buffer**, reads it back
   and requires an exact normalised match before a timed C4 MIDI note.
5. Re-reads the candidate before attempting the original restoration,
   then reads back and verifies the original. Uses the existing remote
   EXIT and settling delays between bulk operations.
6. If already auditioning the same Voice, skips both bulk transmissions.

An interruption, unexpected parameter/program change, rejected queue,
backup failure or readback mismatch fails closed without blindly
restoring over a possibly different hardware Voice. The recovery
file remains available; if restoration is not confirmed, receive the
hardware again or explicitly load the saved recovery Voice. Do not
operate the hardware, MIDI settings or quit during the audition.
MIDI readbacks have no transaction ID; timing and device/address checks
reduce but cannot eliminate races with external hardware edits. This is
not a command to store or overwrite permanent patches.

First Windows acceptance: select a normal factory Voice in the existing
Voice editor, wait for live editing, open Asset workspace and click layer A
then Audition on SY85. Expect a brief C4 and original Voice verified.
Second: import a backed-up preset-wave Voice into a local draft,
assign it to layer A and audition; the candidate should sound briefly,
then the main editor's original Voice should be heard again. Save any
important current edits before testing. In Performance/Multi the action
instructs switching the main editor to Voice first; missing backups
cannot preview. There is no whole Performance/Arrangement preview yet.

Portable tests simulate phase pacing, exact wire scope, backup and
Voice readback, missed/mismatched responses, cancellation, note failure,
same-Voice preview and invalid graph data. Windows/JUCE and physical
MIDI acceptance remain pending.
