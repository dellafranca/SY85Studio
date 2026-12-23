# Third-party notices — SY85 Studio 1.0.0 

The original project is offered under AGPL-3.0-only; see ProjectLicense.md.
Third-party materials are separate and retain their respective terms.
SY85 Studio is independent, unofficial and not affiliated with, endorsed by
or sponsored by Yamaha Corporation. Yamaha and SY85 identify compatibility.

## Build inputs reported by the maintainer, 22 December 2026

| Component | Version and selected route | Source / licence |
|---|---|---|
| JUCE framework | 9.0.4; AGPLv3 | https://juce.com/get-juce/ — AGPLv3 option confirmed in the supplied exact local LICENSE.md; see inventory below |
| Steinberg VST3 SDK | 3.8.0, MIT (local SBOM and four supplied SDK notices agree) | https://www.steinberg.net/developers/ — retain actual SDK notices |
| Steinberg ASIO SDK | external 2.3.5; GPLv3 route; JUCE SBOM also lists 2.3 | https://www.steinberg.net/developers/ — both supplied ASIO licence texts offer GPLv3 for files referencing them; inspect other file-level terms |
| Microsoft Visual Studio | 2026 Community; build tool | https://visualstudio.microsoft.com/vs/community/ |
| Microsoft Visual C++ Redistributable | x64 14.52.37025.0, valid Microsoft signature reported | https://learn.microsoft.com/en-us/visualstudio/releases/2026/redistribution |
| Inno Setup | 6.7.3 | supplied local licence copied to Licenses/InnoSetup.txt |

The Microsoft redistribution listing includes the unmodified runtime subject
to applicable Visual Studio licence terms, including the validly licensed
user condition. The runtime is a separate vendor-licensed prerequisite,
not AGPL-covered project source. Its reported SHA-256 is
7ACA0477C32519E54D888102ECF02495C8C05F83D61858A73BF75958DDC29835.
The maintainer has directed release preparation on the assumption that
applicable eligibility and redistribution rights have been resolved.

The JUCE/ASIO version declarations and SBOM do not uniquely identify every
source file used by the build. Section 13 of GPLv3 and AGPLv3 permits the
combination of the GPLv3 and AGPLv3 covered portions, which retain their
respective terms. The selected paths are AGPLv3 for JUCE project modules
and GPLv3 for ASIO files offering that alternative. No proprietary ASIO
licence is asserted. Supply
exact corresponding source, per-file notices and required notices for all
compiled dependencies, rather than relying on a generic download URL.

Inno Setup is used to generate setup and uninstall programs; the actual
Inno Setup copyright notices and site references must be preserved. The
supplied local licence is included, not a licence for this project's code.

## Exact local dependency notices

36 supplied files are retained without modification under
`Licenses/Dependencies/`, preserving the upstream paths and SHA-256
in `NOTICE-SHA256.txt`. The set includes the JUCE SPDX 2.x SBOM,
JUCE framework licence, both ASIO licence trees, VST3 notices, and
notices for vendored graphics, codecs and other modules. This is a
conservative inventory, not a declaration that all 63 SBOM packages
are linked into this product. In particular, the Windows outputs are
Standalone and VST3 only, not AU or AAX plug-ins.

| Vendored component | Version in local SBOM | Licence identified by local SBOM / notice |
|---|---|---|
| zlib | 1.3.2 | Zlib |
| HarfBuzz | 14.2.1 | MIT-Modern-Variant |
| SheenBidi | 2.9.0 | Apache-2.0 |
| LunaSVG | 3.5.0 | MIT |
| PlutoVG | 1.3.2 | MIT |
| libpng | 1.6.58 | libpng-2.0 |
| libwebp | 1.6.0 | BSD-3-Clause |
| FLAC | 1.5.0 | BSD-3-Clause |
| libogg, libvorbis | 1.3.6, 1.3.7 | BSD-3-Clause |
| Opus, opusfile, libopusenc | 1.6.1, 0.12-59-g6dfd29e, 0.3 | BSD-3-Clause; retain relevant IPR notices |
| Oboe, AudioUnitSDK | 1.10.0, 1.1.0 | Apache-2.0 |
| AAX SDK | 2.9 | GPLv3 option, if included |
| LV2, lilv, serd, sord, sratom | 1.18.0, 0.24.12, 0.16.9, 0.6.8, 0.6.8 | ISC |
| CHOC | 123d322c7ed4de8f0db2c30edea07b248dfe14c4 | ISC |
| JUCE webview interop | 1.0.0 | AGPLv3 option |

The corresponding upstream notices, with copyright holders and limitations,
are in the preserved collection. Copyright notices cannot be replaced by
this summary. The companion Embedded-Notices.txt is a supplemental inventory of
source-embedded notices and provenance documents. Complete original
source notices remain in the corresponding source. In particular, the supplied inventory identifies IJG libjpeg,
the Chromium cubic-bezier component, PreSonus extension headers, Box2D,
QuickJS and OpenGL registry headers without a separate named licence file
in this 36-file collection. The SBOM alone is not verification of their
complete terms or the file-level ASIO terms.

The project uses JUCE's vendored JPEG implementation; the following
acknowledgment is included conservatively: This software is based in part
on the work of the Independent JPEG Group.

## Source delivery

The corresponding source snapshot was independently built on Windows,
using the recorded JUCE and ASIO trees, with 59 of 59 automated tests passing
on 22 December 2026. This establishes buildability, not byte-identical
reproducibility or the legal completeness of source delivery. The final
public download must provide the exact corresponding source for the
released binaries from the same release location, with actual build and
installation scripts, dependencies and licence notices. See SourceAccess.txt for the corresponding source filename and instructions.

## Bundled font software

The TTF internal name records were inspected, including copyright, family,
style, version and OFL licence fields. File renaming has not altered the
internal names. Exact upstream file match has not been established.

| File | Internal name/style | Version | Licence |
|---|---|---|---|
| panel_regular.ttf | Barlow Condensed Regular | 1.408 | OFL-1.1 |
| panel_bold.ttf | Barlow Condensed Bold | 1.408 | OFL-1.1 |
| panel_italic.ttf | Barlow Condensed Bold Italic | 1.408 | OFL-1.1 |
| panel_digits.ttf | DM Mono Regular | 1.000 | OFL-1.1 |

Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow).
Copyright 2020 The DM Mono Project Authors (https://github.com/googlefonts/dm-mono).
The full texts are in Assets/fonts in source and Docs/Licenses in binaries.

## Original and reference assets

- The original SY85 Studio badge, ICO/PNG assets and outlined/italic vector
  wordmark from the earlier candidate are restored at the maintainer’s request.
  These are the project’s existing assets, not newly extracted manufacturer artwork.
- Assets/audio/generate_startup.py synthesizes the original startup motif.
  No external recording is used.
- Tests/fixtures/generate_synthetic.py produces the two artificial Voice
  messages without reading Yamaha patches. Never transmit these test inputs.
- FactoryDirectory.h includes 384 named factory slots and factual waveform/
  layer indices derived from user-supplied factory data; WaveformCatalog.h
  includes names/indices; EffectsCatalog.h includes documented names and
  parameter labels. This material is not claimed as project-owned or
  relicensed under AGPL. No factory patch dump, ROM or manual is included.
  The maintainer has directed that outstanding rights be treated as resolved.
  The rights of their respective holders remain unaffected.

See Release/PUBLICATION-AUDIT.md in the source for scope and release checks.
The maintainer’s rights instruction is an assumption, not independent legal certification.
