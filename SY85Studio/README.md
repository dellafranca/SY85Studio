# SY85 Studio 1.0.0 — release candidate

Independent Windows x64 editor/librarian for the physical Yamaha SY85.
Standalone and **one** audio-track VST3; its native MIDI helper is bundled
and starts automatically. No wave ROM or software synthesizer.

- [Quick start](Docs/QuickStart.txt) — installation, hardware and Ableton
- [User guide](Docs/UserGuide.md) and [known limitations](Docs/KnownIssues.md)
- [Build and package](BUILD.md), [v0.98 installer acceptance plan](V098.md)
- [v0.97 hardware and build sign-off](V097-hardware-results.md)
- [Release preflight](Release/PREFLIGHT.md) and [release plan](RELEASE_PLAN.md)
- [Third-party notices](Docs/ThirdPartyNotices.md)

No promise of individual support, maintenance or compatibility with untested
hardware. Back up patches/Songs and your DAW projects. v0.97 Windows build, Multi recall and portable packaging were accepted by the maintainer.
v0.98 passed the planned maintainer Windows installer and hardware tests after local fixes.
v0.99 incorporates those fixes; see [release candidate notes](V099.md).
v0.99.1 adds offline runtime prerequisite handling; see [V0991.md](V0991.md).
v0.99.1 subsequently passed maintainer host/Sandbox installer and portable standalone tests.
The 1.0.0 private candidate replaces historical SysEx test captures with deterministic synthetic fixtures and corrects the developer installation checker; see [V100-RC.md](V100-RC.md).
The original outlined SY85 branding was restored at the maintainer’s request. The final Windows build and smoke tests are required before publishing.

Original project code: AGPL-3.0-only ([licence information](Docs/ProjectLicense.md)).
Independent, unofficial Yamaha SY85 editor; not affiliated with, endorsed by or sponsored by Yamaha Corporation.
[Final release checklist](Release/PUBLICATION-AUDIT.md).
