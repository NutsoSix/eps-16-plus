# EPS-16 PLUS

[![CI](https://github.com/NutsoSix/eps-16-plus/actions/workflows/ci.yml/badge.svg)](https://github.com/NutsoSix/eps-16-plus/actions/workflows/ci.yml)

An emulation of the Ensoniq EPS-16 PLUS sampling workstation for Windows: VST3 instrument and standalone app with ASIO.
**One button starts the sequencer.** Independent work, not affiliated with or endorsed by Ensoniq or its successors.

![EPS-16 PLUS](docs/screenshot.png)

## Download
Get **EPS16Plus-1.0.0-Windows-Setup.exe** from the [latest release](https://github.com/NutsoSix/eps-16-plus/releases/latest).
Windows 10/11 x64. A portable zip and the full source are on the same page.

## What it does
- 8 tracks, 16 sequences, song mode, step grid. PLAY is one button, REC is one button. Can follow the DAW.
- Two engines: EPS (20 voices at 29.8 kHz or 13 at 44.6 kHz, set by the effect) and HD (64 voices at the DAW's rate).
- The 13 original effect programs, run from **your own** EPS-16 PLUS ROM. **The ROM is not included** and is not needed:
  without it you get four built-in effects.
- Sampling from the input or from the plugin's own output, with loop search, crossfade, truncate and undo.
- Opens WAV, AIFF, FLAC, OGG and MP3, and Ensoniq, Akai, Roland, E-mu and Kurzweil disk images.
- 31 factory sounds, synthesised for this plugin (not Ensoniq's). Main output plus one stereo output per track.

## How close is it?
The effect programs come from the ROM, and voice counts, sample rates and filter modes follow the machine. Envelope and LFO
speeds, the volume curve and some effect parameter ranges are worked out, **not measured against hardware**.
Corrections from EPS owners are welcome in the issues.

[User manual](plugins/EPS16Plus/Documentation/USER_MANUAL.md) · [Build from source](BUILD.md) · [Changelog](CHANGELOG.md)

## License
GNU AGPLv3, see [LICENSE](LICENSE). Third-party notices: [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
Ensoniq and EPS are trademarks of their owners, used here only to say what is emulated.
