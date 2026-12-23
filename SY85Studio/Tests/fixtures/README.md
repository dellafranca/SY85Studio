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
