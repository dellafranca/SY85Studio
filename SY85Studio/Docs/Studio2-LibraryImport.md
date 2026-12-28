# Studio 2.0-dev.3 — library banks in the offline designer

The same Voice/Performance/Multi Asset workspace can now **import bank copies** into
a local graph draft. Open Asset workspace (offline), click Edit Local Draft and use:

* **Import bank** — select any nonempty bank from the existing Librarian. To refresh
  available banks, close/reopen the Asset workspace; a current draft is retained.
* **Import SYX** — open a local user-owned SY85 SysEx bank. Original library files
  and Librarian collection are not modified.
* Select a track (Instruments) or layer (Sounds); type name, bank, native address,
  source kind or asset ID into **Search name / bank**, choose a matching dropdown
  result, and click Assign. Clear the search to show the full candidate list.
  An import itself never changes assigned patches, enabled state, volume, key/velocity
  ranges or the active arrangement.

The bank is imported transactionally. Unique addressed records resolve Performance
layer references only within that bank. Identical frames in one bank count once.
Distinct records at the same address are available as explicit choices; implicit
Performance dependency resolution at ambiguous addresses remains incomplete.
No guessing cross-bank, external or factory references. Supported unaddressed
Voice/Performance snapshots are also imported, but cannot establish slot contents.
Addressed opaque Drum/alternate layouts are retained as incomplete candidates;
System, Multi, sequence and unsupported/checksum-exception records are skipped.
Invalidly framed SYX files or graph-limit failures do not change the draft.
A repeated bank import creates new separate assets; use Undo if unintended.

The original legacy snapshot and independent native metadata remain exact. Imported
assets are not qualified as the original hardware-slot mappings. No MIDI, playback,
sample decoding, writes, or changes to DAW host state. New assets persist in .sy85graph
with source provenance; the original Librarian remains a separate collection.

Undo/redo includes the whole bank import as a single transaction. The status line
now distinguishes selected position and the last action (including its target).
The 4096-asset graph and existing SYX / graph file limits still apply.

## Acceptance

1. Build and verify version 2.0-dev.3. Start a Multi draft.
2. Import a user-owned bank from the Librarian or via Import SYX. Check count/status.
3. Select track 1, filter by a known patch name, choose an imported Instrument and
   Assign. Select its Layer A, filter for another Sound, and assign.
4. Check full provenance in the inspector and mapping required in Allocation preview.
5. Undo assignment and import, redo, save/reopen; verify the original hardware sound
   and Librarian files are unchanged. Test Performance with the bank's actual Voices.
6. Bank-local ambiguity and limits are covered by synthetic headless tests. No
   automatic binding of the original snapshot's missing-backup placeholders occurs.

Use Build-Development.ps1 -Launch in the development checkout to build Release,
run the CTest suite without packaging/installing, refresh the separate development
desktop shortcut, and launch the successful build. The script asks the user to
close the running standalone; it does not terminate it or alter the installed app.
