# EPS-16 PLUS: user manual (1.0.0)

A Windows VST3 instrument and standalone app: an Ensoniq EPS-16 PLUS with a modern panel on top.
Independent work, not made or endorsed by Ensoniq.

## Play in one button
**PLAY starts the sequencer. PLAY again stops it.** The green key on the keyboard, the PLAY button on the panel and, in the
standalone app, the space bar all do the same. **REC** starts recording at once, or punches in while the sequence plays.
With SYNC lit the sequencer follows your DAW: tempo, start, stop and position. Pressing PLAY while the DAW drives it
stops the sequencer and turns SYNC off.

## The panel
| Part | What it does |
|---|---|
| SAMPLE | One button. Waits for sound, records (40 s at most), press again to stop. The sample lands on the selected track. SOURCE: audio input (the plugin's side-chain input) or RESAMPLE, the plugin's own output |
| NORM, REV, TRUNC, LOOP, X-FADE, FADE | Edits the selected wavesample. LOOP searches a loop, X-FADE smooths it |
| SONG, CLICK, SYNC, SEQ -/+, ERASE | Song mode, metronome, follow the DAW, choose a sequence, erase the selected track from it |
| Sliders, PAN, PITCH, CUTOFF, RESO | Live offsets for the selected track, on top of the sound's own settings |
| FX MIX, FX ON, BUS | Effect amount for the track's bus; effects on/off; BUS1-3 or DRY |
| HD | Lit: 64 voices at your DAW's rate with finer interpolation. Dark: the machine's own voice count and clock |
| PATCH | The four patch-select states (also the two buttons over the wheels) |
| OPEN, SAVE, NEW, UNDO | Undo covers sounds and sequences, 60 steps. SAVE writes to Documents\EPS-16 PLUS |

Drag up or down on knobs and sliders. Shift = fine, double click = default, the mouse wheel works too.

## The display
- **PERFORM**: spectrum, wavesamples, output, step grid. Click steps to set them, right click for soft ones. Drag a row name to change its note.
- **EDIT**: ten pages, as on the machine's number keys. Drag envelope points, the filter curve or the loop markers. COPY TO ALL sends a page to every wavesample.
- **EFFECTS**: the effects with their variations and parameters.
- **TRACKS**: mixer, 16 sequences, song. **UTILITY**: engine, MIDI, sampling level, ROM.

The keyboard's own arrows, YES/NO and DATA slider edit the parameter in the green display.

## The ROM
The 13 original effects are the real programs of the Ensoniq signal processor, read from **your** EPS-16 PLUS ROM (1.00F).
The plugin contains no ROM. It looks in `%APPDATA%\NutsoSix\EPS16Plus\rom`, then for `eps*.zip` in Downloads, and keeps a
copy of what it found in the first folder. You can also drop the ROM on the window. Without it you get four built-in effects.

## Files
Drop WAV, AIFF, FLAC, OGG or MP3; several files or a folder become a kit from C2 up. Sampler disk images open in the file list: Ensoniq
EPS/ASR, Akai, Roland, E-mu, Kurzweil. From disks the samples, key ranges, tuning and loops come across; not every
filter and envelope setting does.

## MIDI and outputs
Normally every channel plays the selected track. MIDI "CH 1-8 = TRACK 1-8" (UTILITY) makes it multitimbral.
Besides the main output there are eight stereo outputs, one per track, taken before the effects.

## How close is it?
**Taken from the machine:** the effect programs, tables and variations from the ROM; the voice counts and rates
(20 at 29.76 kHz, 13 at 44.64 kHz, set by the effect); the filter modes and 9-bit pitch fraction of the voice chip; the envelope shapes.
**Worked out, not measured:** how some front-panel values map to the effect processor, the exact envelope and LFO speeds, and the volume curve.
There was no hardware here to compare with.
**Added:** HD engine, resonance, drive, one-button transport, graphical editing. The factory sounds are synthesised for this plugin, not Ensoniq's.
