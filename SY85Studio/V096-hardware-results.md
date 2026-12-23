# v0.96 — Windows and hardware results, 21 December 2026

User reported successful focused functional tests and reopened the existing
Ableton project with the single renamed VST. Standalone Multi screenshot
showed live, synchronised mixer; saved VST Multi screenshot showed local
mixer retained with Song names and saved levels (automatic restoration was
not yet implemented). The user confirmed the subsequent test worked.
No claim of automatic Multi restoration on this version.

Release Package.ps1 initially rejected a stale standalone version resource:
expected 0.96.0, found 0.86.0. After clearing the prior generated build and
rebuilding, the packaging script successfully validated the private candidate:
- SY85Studio-v0.96.0-win-x64-portable.zip — 13,225,913 bytes
- SHA256SUMS.txt — 107 bytes

Inno Setup was not installed. No installer was generated, and no clean-machine
installation/uninstallation or public publication was performed. This is the
verified baseline for the v0.97 build versioning change.
