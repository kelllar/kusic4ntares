# Kusic Auto-Tune Suite

A vocal-production suite for macOS and Windows: a real-time pitch corrector and
a companion key detector, both built on an original DSP engine. The macOS build
is verified here; the Windows build configuration is present, but native Windows
runtime validation is still pending.

| Plug-in | What it does |
| --- | --- |
| **Kusic Auto-Tune Suite** | Real-time vocal tuning with voice-type presets, key/scale targeting, cents feedback, formant shaping and a full vibrato section. |
| **Kusic KeyFinder** | Analyses incoming audio and reports the likely key and scale, with a confidence score and a chromagram. |

![Kusic Auto-Tune Suite](docs/ui.png)

![Kusic KeyFinder](docs/keyfinder.png)

---

## Formats and platforms

| Item | Value |
| --- | --- |
| macOS | 11 or newer |
| macOS architectures | **Universal** — arm64 (Apple silicon) + x86_64 (Intel / Rosetta hosts) |
| macOS formats | **VST3**, **AU (v2)**, **Standalone** |
| Windows | x64, Windows 10/11; VST3 + Standalone (build prepared, native runtime validation pending) |
| Windows formats | **VST3**, **Standalone** — AU is macOS-only |
| Channel layouts | mono and stereo |
| Hosts | FL Studio 21–2026, REAPER, Logic Pro, GarageBand, Ableton Live, Studio One, Cubase (see [docs/FL-STUDIO.md](docs/FL-STUDIO.md)) |

---

## Build

```sh
./scripts/bootstrap.sh        # fetches JUCE 8.0.10 into .tooling/JUCE
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
```

Artifacts:

```
build/Kusic4ntares_artefacts/Release/VST3/Kusic Auto-Tune Suite.vst3
build/Kusic4ntares_artefacts/Release/AU/Kusic Auto-Tune Suite.component
build/Kusic4ntares_artefacts/Release/Standalone/Kusic Auto-Tune Suite.app

build/REATechKeyFinder_artefacts/Release/VST3/Kusic KeyFinder.vst3
build/REATechKeyFinder_artefacts/Release/AU/Kusic KeyFinder.component
build/REATechKeyFinder_artefacts/Release/Standalone/Kusic KeyFinder.app
```

Windows:

```powershell
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64
cmake --build build-windows --config Release -j 8
```

Windows artifacts are VST3 and Standalone only. See `docs/DISTRIBUTION.md`.

(The build folder still carries the project's historical name; the products are
Kusic Auto-Tune Suite and Kusic KeyFinder.)

### Install

```sh
./scripts/install.sh          # macOS: both plug-ins, AU + VST3
```

Copies into `~/Library/Audio/Plug-Ins/`, strips the quarantine metadata that an
iCloud-synced folder adds, signs each bundle, and removes older bundle names so
your DAW does not list two products.

Windows: copy the `.vst3` to `C:\Program Files\Common Files\VST3` (or
`%LOCALAPPDATA%\Programs\Common\VST3`) and rescan. Packaging scripts:
`scripts/package-macos.sh` (`--slim` for the tuner alone, `--with-windows
<folder>` to fold a validated Windows build into one ZIP) and
`scripts/package-windows.ps1` (`-Slim`). Distribution and signing details are in
`docs/DISTRIBUTION.md`.

Then rescan in your DAW. If the AU does not appear:

```sh
killall -9 AudioComponentRegistrar
```

---

## Pitch Correction

### Signal path

```
input gain → YIN pitch detector → key/scale targeting → retune smoothing
           → TD-PSOLA shifter → formant correction → dry/wet → output gain
```

### Controls

**Tuning**

| Control | Behaviour |
| --- | --- |
| **Retune** | 0–400 ms. How fast the pitch is pulled to target. 0 ms is instant hard tune; 30–60 ms is natural. |
| **Humanize** | Slows the retune on the sustained part of long notes only. |
| **Flex** | Leaves a zone around each note untouched, preserving slides and vibrato. |
| **Amount** | Blend between the original pitch and full correction. |
| **Input** | Input trim, −24…+24 dB, before the detector. |
| **Output** | Output trim, −24…+24 dB, after the mix. |

**Character**

| Control | Behaviour |
| --- | --- |
| **Transpose** | ±12 semitones, applied after tuning. |
| **Formant** | ±12 semitones of resonant-structure shift, independent of pitch. |
| **Preserve** | How strongly the original timbre is kept (0–100 %). |
| **Vibrato** | Cut or boost the singer's own vibrato. |
| **LINK** | Moves Transpose and Formant together, 1:1. |

**Input**

| Control | Behaviour |
| --- | --- |
| **Voice type** | 14 detector ranges — Bass, Low Male, Baritone, Tenor, Contralto, Alto, Low Alto, Mezzo-Soprano, Soprano, High/Mid, Bass Instrument, Custom, Alto/Tenor, Baritone/Bass. |
| **Latency** | Live / Low / Standard / Studio. Standard and Studio enable formant shaping. |
| **Reference** | A4 calibration, 415–466 Hz (440 default). Changes what "in tune" means. |
| **Tracking** | Detector choosiness. 20–35 studio, 50–70 stage. |
| **AUTO** | Listens 5 s and picks the voice type from the material. |

Voice types are **detector ranges, not vocal classifications** — they set the
lowest and highest note the tracker will accept, and the lowest note sets the
latency floor. **Custom** lets you set both limits yourself.

**Key & Scale**

| Control | Behaviour |
| --- | --- |
| **Key** | C through B. |
| **Scale** | Chromatic, Major, Minor, Harmonic Minor, Melodic Minor, Blues, both Pentatonics, Dorian, Phrygian, Lydian, Mixolydian, Locrian, plus a user-editable Custom scale. |
| **MIDI** | Incoming MIDI notes become the pitch targets. |
| **Low/High Limit** | Custom detector bounds (active only in Custom). |

The keyboard spans **78 notes (C1–F#7)**. Click a note to disable it; with
**OCT SYNC** on the edit applies to that pitch class in every octave. **FORCE**
turns a click into a pin: the output is held on that note (snapped to the octave
nearest the input) until you switch FORCE off.

### Harmony

Up to **two harmony voices** above the corrected pitch, each with its own
interval (±12 semitones) and a shared level. They run on their own PSOLA
shifters, so they follow the tuning rather than the raw input.

**Vibrato FX** — synthesised vibrato with rate, pitch depth, **amplitude depth**,
**timbre depth**, delay, attack, shape (sine/square/saw/triangle) and Variation
(slow random drift so a held note never sounds mechanical).

### Cents feedback

The display shows the corrected note, the live deviation in cents, a
**FLAT / SHARP** meter with a centre detent, an **IN TUNE** chip inside ±5 cents,
the detected pitch trace in muted lavender and the corrected pitch in blurple.

### Workflow

* **A/B** — two complete parameter states, toggled instantly.
* **RESET** — every control back to its default.
* **Favourites** — the FAV button marks the current preset; the list persists in
  `favourites.txt` and favourites are starred in the preset menu.
* **Presets** — 14 factory presets (natural, modern melodic rap, hard tune,
  robotic, trap hard, subtle studio, vibrato keeper, chipmunk, deep formant,
  live monitor, doubled stack, choir wide, low male, high vocal) plus user
  presets saved as XML.
* **Tooltips** on every control; double-click restores a control's default.
* **State** saves with the host session.

---

## KeyFinder

Analyses the incoming audio and reports the most likely key and tempo. Audio
passes through unchanged.

* **Key + confidence** — big detected key, 12-bar chromagram with the root
  highlighted, and a confidence bar that blends profile fit with the margin over
  the runner-up.
* **BPM** — spectral-flux onset detection, autocorrelated over 100–200 BPM, then
  voted into a stable histogram. `1/2`, `1.5x` and `2x` correct a half, dotted
  or double reading; the confidence strip shows when the estimate is solid.
* **Audio files** — `LOAD FILE` (or drag a file onto the window) analyses WAV,
  AIFF, FLAC, MP3, M4A or OGG offline: the whole track is scanned for key and
  BPM, no transport needed. `LIVE` returns to the plug-in input.
* **Status** — `Listening`, `Analysing…`, `Detected`, `Ambiguous`, `No signal`,
  `FILE` while a file result is shown.
* **LOCK** — freezes the current result; the key and mode menus then act as a
  manual override.
* **COPY** — puts e.g. `A minor - 124 BPM` on the clipboard.
* **SEND** — broadcasts the key, scale and reference to every Kusic Auto-Tune
  Suite instance through the shared transfer file.

**Transferring the key to the tuner** uses a small file handshake, not a host
audio-effect channel (FL Studio does not provide one). `COPY` remains the
fallback: paste into the tuner's Key and Scale menus.

### How it works

The key path uses a rate-scaled window (~2.7 Hz resolution at 48 kHz) folded into
12 pitch classes with fractional bin assignment and harmonic suppression,
accumulated with decay, then correlated against the Krumhansl-Kessler major and
minor profiles. File analysis averages the whole track instead of following the
last couple of seconds.

The tempo path runs a short FFT every 10 ms, takes the positive spectral-flux
change as an onset envelope (so a loud pad does not hide the kick), and
autocorrelates that envelope at fractional lags. Estimates vote into a 0.5 BPM
histogram, which is what the display and the half/double buttons use.

Both are statistical estimates. They are reliable on harmonic, rhythmic
material and honest about being unsure on noise, silence and short bursts.

---

## Latency (48 kHz, reported to the host)

| Voice type | Live | Low | Standard | Studio |
| --- | --- | --- | --- | --- |
| Bass | 20.7 ms | 23.0 | 35.3 | 42.2 |
| Low Male | 18.3 | 20.3 | 31.7 | 37.7 |
| Baritone | 15.8 | 17.5 | 27.8 | 37.3 |
| **Tenor (default)** | **11.7** | 14.0 | 27.3 | 37.3 |
| Contralto | 9.3 | 14.0 | 27.3 | 37.3 |
| Alto | 8.6 | 14.0 | 27.3 | 37.3 |
| Low Alto | 9.1 | 14.0 | 27.3 | 37.3 |
| Mezzo-Soprano | 8.0 | 14.0 | 27.3 | 37.3 |
| Soprano | 8.0 | 14.0 | 27.3 | 37.3 |
| High/Mid | 15.8 | 17.5 | 27.8 | 37.3 |
| Bass Instrument | 34.4 | 38.2 | 54.8 | 66.0 |
| Alto/Tenor | 13.2 | 14.7 | 27.3 | 37.3 |
| Baritone/Bass | 22.2 | 24.7 | 37.5 | 45.0 |
| Custom | 19.4 | 21.6 | 33.3 | 39.8 |

PSOLA cannot finalise a sample until one grain window exists, so the floor is
roughly one period of the lowest note in the selected range. A higher voice type
is the single biggest latency lever. Values are recomputed from the current
engine formula at 48 kHz; Low/Baritone is 838 samples = 17.5 ms.

---

## Offline rendering (Graph Mode)

```sh
build/reat-tech-render_artefacts/Release/reat-tech-render input.wav curve.txt output.wav 0 0 0
```

`curve.txt` is one `<seconds> <midi-cents>` point per line. The renderer
preloads the curve, processes the file with unlimited lookahead and trims the
algorithm latency. This is the separate workflow for editing audio that has
already been played — Graph Mode as an offline render rather than a realtime
insert.

## Testing

```sh
# DSP: 521 assertions at 44.1, 48 and 96 kHz
./build/Kusic4ntaresTests_artefacts/Release/Kusic4ntaresTests

# plug-in self test: 147 assertions
./build/kusic4ntares-ui-snapshot_artefacts/Release/kusic4ntares-ui-snapshot --selftest

# KeyFinder file analysis + tempo: 28 assertions
./build/kusic4ntares-kf-snapshot_artefacts/Release/kusic4ntares-kf-snapshot --selftest

# host integration: 50 assertions, both plug-ins, AU and VST3 (AU on macOS only)
./build/kusic4ntares-plugin-test_artefacts/Release/kusic4ntares-plugin-test

# Apple validation (macOS only)
auval -v aufx Pch1 REAt
auval -v aufx Kfnd REAt
```

| Check | Result |
| --- | --- |
| Pitch accuracy, −38 ct detune, 110–587 Hz | within 2.4 cents, typically < 0.5 |
| Retune 0 ms vs 250 ms | 13 ms vs 397 ms to reach 80 % of target |
| Key detection, 5 keys × 3 sample rates | 15/15 correct |
| White noise | < 35 % confidence, never a false certainty |
| Block sizes 32…2048 | identical level and pitch |
| Adversarial input (DC, impulses, square, polyphonic) | finite and bounded |
| CPU, stereo, formant on, 48 kHz | 12.6–17.7× realtime (5.7–7.9 % of one core) while other work runs, 11 Nov 2026; 29× on an idle machine earlier. Suite threshold: >5× |
| AU + VST3 load, both plug-ins | 50/50 |

Full results: [docs/TESTING.md](docs/TESTING.md).

---

## Known limitations

* **Latency** is 11.7 ms in the default Live/Tenor configuration and 8 ms for
  soprano ranges. It cannot go below about one period of the lowest tracked
  note.
* **Live and Low have no formant shaping.** Those modes spend the whole budget on
  latency; the Formant and Preserve knobs dim.
* **Key transfer is manual.** See above.
* **KeyFinder is statistical.** It is reliable on harmonic material and reports
  low confidence on noise, silence and short bursts.
* **Monophonic material only** for the tuner. Chords confuse the detector.
* **Large transposes** (±5 semitones and beyond) smear more than small
  corrections.
* **No graph/melody editor and no time correction.** Both need to edit audio that
  has already been played; a real-time insert cannot do that without an offline
  buffer and a second render pass. See [docs/PARITY.md](docs/PARITY.md).
* **Not tested inside a DAW by the author.** Both plug-ins are validated with
  `auval` and loaded through JUCE's host layer, but no FL Studio session was
  driven automatically. That final check is yours.

---

## Project layout

```
Source/
  dsp/            FFT, YIN detector, TD-PSOLA, formant, scales, key detector
  ui/             blurple look and feel, knobs, pitch scope, keyboard
  keyfinder/      KeyFinder processor and editor
  PluginProcessor.* / PluginEditor.*   pitch correction
Tests/            offline DSP suite (521 assertions)
Tools/            offscreen renderers + plug-in self test + host test
docs/             research, DSP design, test results, parity, REA conformance
Assets/           application icon
backup/           the previous working @kusic 4ntares binaries
```

---

## Credits

Independent implementation. No Antares source, binary, preset or artwork was
used; behaviour was derived from publicly documented product information, and the
investigation is recorded in [docs/RESEARCH.md](docs/RESEARCH.md). Parity is
documented honestly in [docs/PARITY.md](docs/PARITY.md) — audio-identical output
is **not** claimed.

Built with [JUCE](https://juce.com) 8.0.10 (AGPLv3 / commercial dual licence).
