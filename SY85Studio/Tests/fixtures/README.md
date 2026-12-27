# Synthetic Voice protocol fixtures

Both .syx files in this directory are generated from scratch by
`generate_synthetic.py`. They contain no original hardware capture or factory
patch bytes used as a template. The fixture name, parameter values and opaque
byte sentinel are artificial. The Yamaha-compatible message envelope and field
locations are used solely to exercise the editor's protocol code.

Generate: `python Tests/fixtures/generate_synthetic.py`

Verify (read-only): `python Tests/fixtures/generate_synthetic.py --check`

The two 239-byte frames differ only at the cutoff field (62 versus 8) and
checksum. Tests cover parsing, edit-buffer safety, catalog/search, automation,
packed effects, and byte preservation. They are **offline test data** and
are not validated sounds; never transmit them to hardware. The old captured
fixtures have been replaced, not renamed or embedded in the generator.

## Frozen v1.0 host-project fixtures (2.0 migration)

`v100-project-state.hex` has five labelled rows (name, byte count, lowercase
hex), generated with the **v1.0.0** encoder and artificial Voice, Performance,
Multi and dependency records. These are opaque host-state bytes, not playable
patches or approved MIDI commands. Do not send to hardware.

The historical generator is retained as `generate_v100_project_state.cpp`.
For provenance, compile it against unchanged v1.0.0 headers in a separate
checkout and run it from the application root. Compare stdout to the frozen
file; **never regenerate the expected data against a changed 2.0 encoder**.
The checked-in fixture SHA-256 is
`6caa734fec29ebe3e4df99271eeb7b9b0e2a0e62067bce83407a6cdd48e4844f`.

The golden regression checks original routing flags, active modes, exact
embedded frames, patch slot metadata, backup data, byte-for-byte re-encoding
and corruption rejection. UI behavior and hardware recall have separate tests.
