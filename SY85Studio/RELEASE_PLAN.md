# Towards the public SY85 Studio 1.0 release

## Agreed scope
- Windows x64 standalone editor and one audio-track VST3 for the physical Yamaha SY85.
- The VST3's native MIDI helper must ship in its bundle, automatically launch as required, and preserve one-time port configuration. No separately installed bridge/Python/Max for Live requirement for normal use. A native helper process is an internal implementation detail.
- Free open-source release through GitHub; link to the release in the Yamaha SY85 forum. An installer and portable binary download should accompany source.
- Community contribution is welcome but no commitment to individual fixes, feature requests, support, or a release schedule.

## Release gates
1. v0.95 Windows compile and focused hardware regression; validate clean install, update and uninstall (including renamed audio identity and reversible legacy retirement).
2. Multi dry controls/FX send and pan passed v0.94 hardware testing; recheck briefly; only expose additional writable packed parameters after evidence. Confirm automatic Voice/Performance project recall (including with the editor closed), safe reconnect, existing FX controls and state safeguards; retain explicit protected status for any unknown mappings.
3. Freeze public feature scope; automate a reproducible Windows release build and tests. Test a clean Windows machine with no JUCE, developer tools or Python. Verify the helper auto-launches from the actual installed bundle and releases the ports on exit. Test a second DAW before claiming compatibility with it.
4. Prepare one clear quick-start guide with hardware connections, physical stereo audio return, MIDI ports, DAW configuration, patch selection/editing, backup and restore, MIDI setup, Song mode, FX protection, troubleshooting and known limitations. Document the optional Ableton note-monitor workflow separately.
5. Audit dependencies, branding, fonts, sample/ROM/patch data, fixtures, evidence and all other assets for redistributability; exclude private and third-party material lacking permission. Verify the JUCE edition and licence, VST3 dependency terms and any ASIO redistribution terms against actual versions. Select the final repository licence only after that audit; preserve required third-party notices. Build tools and SDKs are not copied into the installer.
6. Produce versioned source, installer, portable binaries, release notes and hashes. Include warnings about experimental hardware editing, back up patches/Songs before use. Note unsigned-binary status if applicable. Test installation from downloaded artifacts.
7. Publish only after all release gates and user approval. Suggested support wording: "This is a personal project shared in the hope that it is useful. It is provided as-is. There is no promise of ongoing maintenance or individual support." Include a concise forum announcement, link to GitHub Releases and quick-start. The current source candidate is not yet the public release.

No factory audio-ROM dumps are needed for the core editor; it controls the physical instrument. Do not redistribute Yamaha manuals, ROMs or third-party waveforms without permission.

## Status at private 1.0.0 candidate

- v0.97 hardware and portable package accepted.
- v0.98 planned installer tests passed with local fixes; see V098-hardware-results.md.
- v0.99 incorporates fixes; unmanaged refusal and user-data preservation have been tested.
- v0.99.1 clean Sandbox setup, automatic runtime installation, standalone startup,
  ownership/hash checks, uninstall and portable standalone tests passed on the maintainer’s machine.
- 1.0.0 private candidate substitutes two synthetic test fixtures and corrects the developer
  installation checker. Windows acceptance of this exact candidate remains outstanding.
- Investigate the physical SY85 key playback issue in Multi in 1.0.1; no runtime fix here.
- v1.0 requires final licence/asset clearance and explicit publication approval.
