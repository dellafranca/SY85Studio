# v0.1.3 — portable playback increment
- v0.1.1: historical ten-file candidate PCM evidence, retained unchanged.
- v0.1.2: recovered C++ candidate reader and Python tests.
- v0.1.3: reconstructed unpublished playback prototype from prior description; added explicit half-open forward loops and CMake tests. GNU 14.2 Linux: 2/2 CTest and 3/3 Python tests passed.
Build: `cmake -S . -B build`, `cmake --build build --config Release`, `ctest --test-dir build -C Release --output-on-failure`, `python -m unittest -v`.
Caller must retain immutable PCM storage. Mono dry output, unbounded mix (host must manage gain), immediate note-off, first-slot stealing, no envelopes, filters or LFOs. Loop settings are user supplied, not decoded Yamaha fields. No real-time threading guarantees. No original binaries available in this run; no Windows, JUCE or hardware validation. Main v0.2.3 application archive not recovered in this run. No proprietary PCM distributed.

# v0.1.4 — amplitude envelope
Resumed actual v0.1.3 archive. Added per-voice linear ADSR, release from current level, repeated note-off protection, parameter validation and deterministic envelope test. Default envelope preserves prior behavior. CMake Release Linux: 3/3 CTest and 3/3 Python tests passed. Generic ADSR is not a verified Yamaha envelope model; no mapping from Yamaha parameters, filters, LFOs, JUCE or hardware testing. Original binary evidence unchanged. Main application archive not integrated. 

# v0.1.5 — resonant low-pass
Resumed actual v0.1.4 archive. Added optional static per-voice biquad low-pass (cutoff Hz, Q), bypass by default, independent state reset on note allocation, validated cutoff and Q. Tests cover DC convergence, high-frequency attenuation, resonant gain, reset and invalid cutoff. Linux CMake Release: 4/4 CTest and 3/3 Python tests passed. Generic filter, not Yamaha emulation; no dynamic modulation, clipping protection, JUCE integration or hardware validation. Original binary evidence unchanged. Main application archive not integrated.

# v0.1.6 — SDS transport primitives
Resumed v0.1.5 archive. Added generic universal MIDI SDS read-request construction, header parser, packet framing/device/sequence/checksum validation and 16-bit offset-binary decoding. Synthetic fixtures only; exhaustive 65,536 sample values tested. Linux Release: 5/5 CTest, 3/3 Python tests passed. No MIDI I/O, handshake, full transfer assembly, Yamaha-specific sample addressing or hardware ROM accessibility verified. No original binaries inspected this increment. No Windows/JUCE build. Chose SDS over further generic DSP to advance waveform retrieval. No hardware writes.

# v0.1.7 — offline SDS receiver
Resumed v0.1.6. Added bounded 16-bit sample assembly, packet sequence wrap, exact duplicate ACK, final packet padding exclusion and completion guard. Synthetic 5121-sample transfer tests cover corruption, out-of-order packets and sequence wrap. Linux Release: 6/6 CTest and 3/3 Python passed. ACK bytes returned to caller only; no MIDI I/O, timeout, NAK/CANCEL policy or header handshake implemented. No Yamaha-specific verification or original disk analysis; no hardware writes. Main JUCE application not integrated. Archive is the persisted conversation deliverable.

## v0.1.8
Transport-independent SDS receive session: request, header ACK, packet ACK/NAK, bounded retries, cancellation, duplicate final ACK and timeout polling. Linux CMake/CTest 7/7; Python 3/3. Synthetic fixtures only. Caller must serialize MIDI events and timer calls, provide monotonic milliseconds, and send returned messages; no hardware I/O included. Defaults 2 seconds and two retries are provisional. SY85 handshake and ROM access unverified. No changes to Yamaha disk decoding.

## v0.1.9
Recovered v0.1.8. Added bounded MIDI byte-stream SysEx framer, including fragmented and concatenated messages, interleaved realtime bytes, malformed status recovery and size limits. Default maximum frame 65536 bytes, configurable; not a physical MIDI driver. Linux Release CTest 8/8 and Python 3/3 passed. Main v0.2.3 archive and original disk ZIP not located in Library title search; no new Yamaha format claims. No hardware or Windows tests. Next: recover main app and integrate serialized transport; do not send unverified hardware writes.

## v0.1.10
- Transport adapter connects MIDI framing, SDS session, outgoing callback and completed PCM. Linux: 9/9 CTest and 3/3 Python tests passed.
- Integration contract: serialize input/start/tick/cancel on one worker; outgoing callback must not reenter or throw. Use monotonic milliseconds. No physical port opened. Main JUCE source still missing; no Yamaha-specific verification.
