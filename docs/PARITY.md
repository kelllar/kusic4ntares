# Parity matrix — REA Tech vs Auto-Tune

## Read this first

The three statuses below are used exactly as requested, but one caveat decides
how to read them:

**No lawful reference implementation was available on this machine.** There is
no licensed Auto-Tune install, and no native analysis engine (Hopper / Ghidra /
IDA / Kuna) is installed to inspect one. That means:

* **Verified equivalent** = the behaviour matches the *publicly documented*
  behaviour, and is measured by this project's own conformance harness.
  It is **not** a claim of audio-identical output.
* Nothing in this document is a comparison against Antares' audio, because that
  comparison was never performed. Anyone claiming otherwise without the binary
  is guessing.

## Status summary

| Status | Count |
| --- | --- |
| Verified equivalent (to documented behaviour, measured) | 14 |
| Implemented, not yet verified against a reference | 19 |
| Not implemented | 2 |

---

## 1. Verified equivalent (documented behaviour, measured)

| Feature | Evidence |
| --- | --- |
| Retune Speed 0 ms = instant | settle 13 ms vs 328 ms at 200 ms |
| Pitch accuracy to the nearest note | worst error 1.04 ct across 110/220/440 Hz |
| Pitch stability on a held note | jitter 0.02 ct std-dev |
| Cents readout accuracy | 0.08 ct between reported and measured |
| Latency reporting | worst case 34.4 ms, reported to host |
| Output continuity | discontinuity 0.97× the input's own |
| Formant preservation | preserved/shifted envelope ratio 0.01 |
| Key detection, major and minor | 15/15 across three sample rates |
| KeyFinder confidence on noise | 19–35 %, never a false certainty |
| Silence handling | no output, no NaN |
| Block-size independence | identical level and pitch 32…2048 |
| A/B state switching | full parameter state swap |
| Preset save / load round trip | verified |
| Harmony interval accuracy | energy lands at the interval, 0 → 746 |

## 2. Implemented, not yet verified against a reference

These work and are covered by tests, but the reference behaviour could not be
compared, so equivalence is unproven.

| Feature | Notes |
| --- | --- |
| Humanize | sustain-timed retune multiplier; exact curve proprietary |
| Flex Tune | dead zone up to ±50 ct; exact shape proprietary |
| Correction strength | linear blend |
| Preserve Vibrato | correction follows a 2.6 Hz low-passed pitch |
| Vibrato Cut / Boost | ±100 % on the re-added vibrato |
| Vibrato Threshold | continuous dead zone, reference uses Wide/Narrow |
| Vibrato FX rate / shape / delay / attack / variation | original LFO design |
| Vibrato FX amplitude depth | tremolo on the same LFO |
| Vibrato FX timbre depth | formant follows the LFO |
| Transpose ±12 st | exact range, original implementation |
| Formant ±12 st | spectral envelope shift |
| Transpose/Formant Link | 1:1 link |
| Reference tuning 415–466 Hz | applied to every note mapping |
| Key & Scale (13 + custom) | masks verified |
| 78-note keyboard + Octave Sync | mask verified, sync verified |
| Per-note inclusion/exclusion | excluded notes never chosen; outside-scale notes can be enabled |
| Reset-to-scale | explicit action; key changes do not overwrite manual edits |
| KeyFinder key/scale/reference transfer | 2 instances applied; targeted send reached one; 500 sequential transfers consistent |
| Reference tuning in KeyFinder | 440 default, sent with the key, used by detection |
| Manual note forcing | forced note overrides the scale target |
| MIDI-guided correction | note stack with octave snapping |
| Graph mode, live drawn curve | output follows the drawn curve within 20 ct |
| Graph mode, offline render | `reat-tech-render` follows a preloaded curve within 2.5 ct |
| Harmony (2 voices) | intervals and level verified |
| Preset favourites | persisted to disk, verified |
| Input / output gain | smoothed, no zipper (0.017 step) |
| Dry/wet mix | bit-exact at 0 % |
| Classic / Modern mode | measured difference in settle time and formants |
| Latency modes (4) | measured per range |
| Vocal range menu (14 entries) | every Antares name is present (Soprano, Alto/Tenor, Baritone/Bass, High/Mid, Bass Instrument) plus granular voices; each entry sets the detector bounds and the latency floor |

## 3. Not implemented

| Feature | Why |
| --- | --- |
| **Time correction** | Needs note segmentation plus a time-warping pass over a rendered region. The offline workflow (`reat-tech-render`) is the correct place to build it, but the segmentation and warping are not implemented. |
| **Artist presets** | Licensed content. 14 original factory presets cover the same use cases. |

## 3b. Custom note selection — evidence

| Requirement | Status | Evidence |
| --- | --- | --- |
| Exclude notes from a scale | verified equivalent | excluded note is never chosen (target 56, not 57) |
| Add notes outside the scale | verified equivalent | A# becomes a target while outside C major |
| Custom set survives a key change | verified equivalent | A# stays enabled after switching to D major |
| Explicit reset re-derives | verified equivalent | reset restores the D-major set |
| Persists in project state | verified equivalent | state round trip keeps the set |
| DSP follows the set, not the UI | verified equivalent | target selection uses the enabled mask |

## 3c. Key transfer architecture

VST3 and AU give an effect no supported way to reach another instance's memory,
and instances may live in different processes. REA Tech therefore uses a small
file transport in `~/Library/Application Support/REA Tech/`:

* KeyFinder writes a message with a monotonically increasing sequence number.
* Every Pitch Correction instance polls it on the message thread (200 ms) and
  applies key, scale and reference, then writes an acknowledgement.
* KeyFinder reads the acknowledgements and reports how many instances applied.

Safety: no cross-instance pointers, so a closed instance cannot dangle; atomic
file rename so a reader never sees half a message; sequence numbers make repeats
idempotent; a targeted send reaches only the named instance.

**Limitation:** the transport is machine-wide, not project-scoped. The host does
not expose a project identifier to an effect, so an instance in another open
project would also apply a broadcast. That is documented rather than hidden.

**FL Studio evidence (7 Nov 2026):** FL Studio's plugin database contains 11
stale `@kusic 4ntares` entries and **zero** REA Tech entries. The host has not
rescanned since the rebrand, and FL does not auto-register new plug-ins on
launch (verified: launched, waited, database unchanged). A manual
`Options → Manage plug-ins → Find more plug-ins` rescan is required, and the
stale entries should be deleted. Until then the plug-ins will not appear in FL
Studio's browser even though both `auval` validations pass.

## 3a. Offline workflow (Graph Mode)

`reat-tech-render` is the separate offline path for editing audio that has
already been played:

```sh
build/reat-tech-render_artefacts/Release/reat-tech-render input.wav curve.txt output.wav 0 0 0
```

`curve.txt` holds `<seconds> <midi-cents>` lines. Because the whole target is
known in advance there is no lookahead constraint: the renderer preloads the
curve, processes the file, and trims the algorithm latency from the output.

Verified: a 2 s render with a C4→D4 curve measured **+2.4 ct** and **+2.5 ct**
error at 0.5 s and 1.5 s. This is a real offline Graph Mode; it is not a
realtime insert feature and is not exposed in the plugin.

## 4. Deliberate differences

| Area | Reference | REA Tech |
| --- | --- | --- |
| Branding | Antares Auto-Tune | REA Tech |
| Interface | blue / dark | dark charcoal + cyan console, independent reconstruction (no Antares assets, logos or code) |
| Access | paid tiers, subscriptions | every feature unlocked, offline, no account |
| Companion | Auto-Key (separate product) | REA Tech KeyFinder, key transfer is manual |

## 5. Acceptance thresholds used

Fixed before the run, in `Tests/TestMain.cpp` (`namespace conformance`):

| Metric | Threshold | Measured |
| --- | --- | --- |
| Pitch error, worst of 110/220/440 Hz | ≤ 15 ct | 1.04 |
| Settle time at 0 ms retune | ≤ 40 ms | 13.3 |
| Settle time at 200 ms retune | ≥ 100 ms | 328 |
| Worst-case reported latency | ≤ 45 ms | 34.4 |
| Pitch jitter on a held note | ≤ 8 ct | 0.02 |
| Formant deviation, preserved vs shifted | ≤ 0.50× | 0.01 |
| Output discontinuity vs input | ≤ 1.6× | 0.97 |
| Cents readout vs measured change | ≤ 12 ct | 0.08 |

## 6. Interface — historical snapshot (9 Nov 2026, v2.3)

> **Historical.** This section records the layout as it was on 9 Nov 2026. The
> current build is 1.2.0, opens at 1080×660 in the host test, and replaces the
> old `AUTO-TUNE | META` toggle with the **ENGINE** menu (Auto-Tune / MetaTune)
> plus the **Artist / Pro** layout selector. The descriptions below are kept for
> provenance; do not treat them as the current control set.

Rebuilt against `docs/reference/autotune-pro-2020.jpg` (the ProducerSpot
Auto-Tune Pro screenshot). Design size is **1280×1060**, resizable
**1024×848 … 1920×1590** with a fixed aspect ratio; the window opens at the
design size but is clamped to the display's usable area.

Composition, top to bottom: a 92 px header, the tuning console, the CREATE
VIBRATO strip, the target button row, the note grid (or SCOPE / ADVANCED band),
the keyboard, and the preset/status footer.

### Header

the `4ntares` wordmark (teal accent bar, Futura Bold, teal `4`, `@kusic` and
`REA TECH` on the second tier) · `VIEW` with `SCOPE` and `ADVANCED` toggles (the
note grid is the default state) · `INPUT TYPE` · `KEY` · `SCALE` · `PITCH CORRECTION`
· `AUTO-TUNE | META` (now the ENGINE menu) · `CLASSIC` / `FORMAT` · `THROAT` slider · `TRANSPOSE` ·
`DETUNE` · `TRACKING` · `BYPASS`.

### Console

One brushed panel split into three sections by two **folded seams**. The centre
section is a keystone — wide at the top edge, tapering inwards towards the
bottom — with a dark seam line on the centre side and a light bevel on the outer
side, so the middle reads as recessed. Two knobs sit either side of the centre
meter: `RETUNE SPEED` and `FLEX-TUNE` left, `HUMANIZE` and `NATURAL VIBRATO`
right. Each knob draws its name and value on one line in a capsule below the
body, and the whole cell (name, value and dial) is draggable.

The centre meter shows the live target note, the cents arc, the ±50/±100 scale
marks and the `HOLD` pill, all from `getTelemetry()`.

`HOLD` is a real momentary control, not a painted label: pressing it freezes the
pitch display, the cents readout and the detected-pitch readout at the values on
screen, and releasing resumes live updates. That is the documented reference
behaviour ("clicking and holding the word Hold ... will freeze both the Pitch
Display and the blue detected pitch indication"), so it is a display hold rather
than an audio freeze. It is intentionally not a parameter: no automation entry,
no saved state, and it cannot stick — release outside the control, hiding the
editor, or a lost mouse-up all clear it (polled global mouse state).

### Create Vibrato

A 158 px strip: `SHAPE` dropdown, then `RATE`, `ONSET DELAY`, `ONSET RATE`,
`VARIATION`, `PITCH AMT`, `AMPLITUDE AMT`, `FORMANT AMT` in 140×120 cells
(≈80 px dials, 13 % / 17 % text bands), plus `ON` and `PRESERVE` in the strip
header. Labels are 11.5 px Medium, values 12.65 px bold mono, matching the
console scale. The whole cell is the hit area.

### Target row and grid

`SET MAJOR`, `SET MINOR`, `SET ALL`, `BYPASS ALL`, `REMOVE ALL`, `MIDI`,
`TARGET NOTES`, `LEARN SCALE`, `ALL OCTAVES`, `FORCE`, with the
`TARGETING / IGNORES VIBRATO` readout and waveform glyph at the right.

The grid shows note names, `CENTS`, and per-pitch-class `BYPASS` / `REMOVE`
rows; `KEYBOARD MODE` (`LATCH` / `MOMENTARY`) sits to the right. The selected
vocal range is stated in text (`RANGE  Tenor  A#2 - D5`) instead of a stripe on
the keys. `LEARN SCALE` runs `k4::KeyDetector` over 3 s of input.

### Keyboard and footer

78 keys C1–F7 with layered black keys, C labels, an in-scale band and an orange
forced key. Footer: preset browser, favourite, prev/next, save, A/B, reset,
draw, clear, auto range, undo, redo, latency, status and detected Hz.

### Typography

`Source/ui/Theme.h` resolves fonts at runtime: it enumerates installed families
and styles, picks the first available family and applies a style only if that
style exists. This replaced a set of requests for `SF Pro Text` / `SF Pro
Display` / `SF Mono`, which are not installed here and were silently falling
back to the default regular face. Current roles:

| Role | Face | Use |
| --- | --- | --- |
| display | Helvetica Neue Bold | headings |
| label | Helvetica Neue Medium, 0.13 tracking | micro labels, section titles |
| labelTight | Helvetica Neue Medium, 0.02 tracking | knob names |
| value | Menlo Bold | every numeric readout |
| bold | Helvetica Neue Bold | buttons, menus, note names |
| logo | Futura Bold | `4ntares` wordmark |
| note | Helvetica Neue Light | the large note glyph |

A self-test asserts that every role resolves to an installed style, so a future
machine cannot silently collapse the hierarchy again.

### Control audit (automated)

The self-test walks the real editor and proves the wiring rather than assuming
it:

| Check | Result |
| --- | --- |
| Knobs found in the editor | 24 |
| Every knob changes exactly one parameter | 24 / 24 |
| Every one of the 24 knob parameters is reachable from a knob | all covered |
| Every switch is driven by its parameter | 9 / 9 |
| Every visible control has a tooltip | all |
| Global bypass is a click-free dry crossfade | max sample delta 0.0078 at the toggle |
| Knobs follow the reference's measured proportions | `docs/ui-knob-detail-20261110.png` |
| Mode switching preserves each mode's Speed | Auto 50 survives a Meta round trip |
| Contrast tiers: primary / secondary / tertiary | `#eef6f5` / `#b9c7ca` / `#8fa0a5` |
| Every button is wired to an action or a parameter | all |
| HOLD freezes the display and releases cleanly | 7 assertions |
| Every font role resolves to an installed style | 7 / 7 |
| Visible controls that overlap | 0 |

### Remaining visual differences from the reference

| Difference | Reason |
| --- | --- |
| Detune readout is Hz only (`440.0`) | the reference screenshot shows Hz; the guide's ±100 cents figure describes the correction range, not this control |
| Vocal Range has 14 entries instead of Antares' 5 | the five Antares names are all there, plus granular voice types; every entry is a real detector range |
| No pixel-for-pixel match | the layout is an independent reconstruction; exact geometry was not measured against Antares |
| No Graph page | the engine has no time-editing pass, so a full page would imply features that do not exist |

Current screenshots (10 Nov 2026): ARTIST `docs/ui-artist-20261110.png`, PRO `docs/ui-pro-20261110.png`; the earlier `docs/ui-auto-20261110.png`,
`docs/ui-meta-20261110.png`, `docs/ui-meta-hardlock-20261110.png`,
`docs/ui-hold-20261110.png`, `docs/ui-modes-20261110.png`.

Historical note: earlier builds used a 1280×830 then 1280×1100 design with a
`MORE` tab and a blue accent. Those notes are superseded by the current build
above; the audio measurements in sections 1–5 are unchanged.

## 7. What would turn "not verified" into "verified"

1. A licensed Auto-Tune install (the 3-day trial is enough).
2. A native analysis engine — Ghidra is free.
3. A rendered comparison: identical input through both, then per-note pitch
   error, transition timing, formant envelope and artifact metrics side by side.

Until that exists, the honest label for most of this matrix is **functional
similarity, not proven equivalence**.
