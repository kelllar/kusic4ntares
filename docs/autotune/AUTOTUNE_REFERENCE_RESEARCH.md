# Auto-Tune Pro — Reference Research

Phase 1 deliverable for the existing AUTO-TUNE mode. Read-only; no production code
was modified.

## 1. Sources actually accessed

| Source | URL | Use |
|---|---|---|
| Supplied reference screenshot (ProducerSpot, Auto-Tune Pro, 2020) | local `docs/reference/autotune-pro-2020.jpg` (900×572) | Primary visual target: layout, control positions, labels |
| Supplied video frame (Auto-Tune Pro / 21-Audio, VIEW: ADVANCED) | user-supplied image this session | Confirms 2×2 knob console, Orb-less centre display, THROAT slider, stacked CLASSIC/FORMAT |
| Auto-Tune Pro user guide (2018) | antares…/Auto-Tune_Pro_User_Guide.pdf (search excerpts) | Detune range −100…+100 cents; Humanize workflow |
| Auto-Tune Pro 11 user guide | antares…/Auto-Tune_Pro_11_User_Guide.pdf (excerpts) | Input Type list, Tracking default 50, Learn Scale / All Octaves |
| AutoTune 2026 FAQ + user guide | help.antarestech.com, antares…/AutoTune_2026_User_Guide.pdf (excerpts) | Vocal Range names, scale list, Classic/Modern, Flex Tune in Classic |
| AutoTune 2026 product page | antarestech.com/products/pitch-correction/at2026 | Retune Speed / Humanize / Flex Tune positioning |
| Sound On Sound / mixing guides | search excerpts | Retune Speed behavioural ranges (0–10 ms hard, 25–50 ms natural) |

Not accessed: the plugin binary, any Antares manual PDF in full (the CDN serves PDFs that
this environment cannot parse), or a screenshot of the current 2026 build.

## 2. Which version the reference represents

The supplied screenshot is **Auto-Tune Pro (2018–2020 era)** with `VIEW: ADVANCED`.
Its console shows four knobs around a circular display, a CREATE VIBRATO strip, a target
button row, a cents/BYPASS/REMOVE grid, and a piano keyboard with a scrollbar.

Where the 2026 product differs (grouped Vocal Range names, `Baritone/Bass`, `High/Mid`),
that is called out separately so features from different versions are not mixed silently.

## 3. Verified interface facts (from the screenshots)

Top bar, left to right: Antares logo · `SETTINGS` · `VIEW / ADVANCED` · `INPUT TYPE`
(`ALTO/TENOR`) · `KEY` (`D#`) · `SCALE` (`CHROMATIC`) · product title · `AUTO | GRAPH`
· `CLASSIC` · `FORMAT` · `THROAT` (horizontal slider, value 105) · `TRANSPOSE` (0)
· `DETUNE` (440.0 Hz) · `TRACKING` (50) · settings/help icons.

Console: one panel split by two diagonal seams.
- Left: `RETUNE SPEED` (top) and `FLEX-TUNE` (bottom), labels below with the value inline.
- Centre: large circular display, `G#` in the middle, scale marks 0 / ±50 / ±100, `HOLD`
  pill at the bottom, live arc at the top.
- Right: `HUMANIZE` (top) and `NATURAL VIBRATO` (bottom).

Below the console: `CREATE VIBRATO` strip — SHAPE, RATE, ONSET DELAY, ONSET RATE,
VARIATION, PITCH AMT, AMPLITUDE AMT, FORMANT AMT.

Target row: `SET MAJOR`, `SET MINOR`, `SET ALL`, `BYPASS ALL`, `REMOVE ALL`, `MIDI`,
`TARGET NOTES`, `LEARN SCALE`, `ALL OCTAVES`, with a `TARGETING / IGNORES VIBRATO`
indicator at the right.

Note grid: note names with `CENTS` 0…1100, a `BYPASS` row and a `REMOVE` row.
Left label `KEYBOARD EDIT`; right label `KEYBOARD MODE` with `LATCH` and `MOMENTARY`.

Keyboard: piano keys, orange markers on selected notes, blue marker on another, arrows and
a horizontal scrollbar beneath.

## 4. Control ranges — what is verified

| Control | Verified range / behaviour | Confidence |
|---|---|---|
| Retune Speed | Unitless, `0` = fastest/hardest. Reference screenshot shows 15 and 55. Behavioural guidance: 0–10 ms hard, 25–50 ms natural. Some third-party guides describe a 0–400 scale for older versions. | Partially verified |
| Flex-Tune | 0–100, 0 = always pull to target | Verified (guide) |
| Humanize | 0–100; set to 0 while dialling Retune Speed | Verified (guide) |
| Natural Vibrato | Signed cut/boost, reference shows −3.0 | Verified (screenshot) |
| Throat | 0–100, horizontal slider in this version | Verified (screenshot) |
| Transpose | Semitones, 0 in the reference | Partially verified (range not in excerpts) |
| Detune | A4 reference; guide: "range of adjustment is −100 cents to +100 cents" | Verified (guide) |
| Tracking | 0–100, **default 50** | Verified (guide) |
| Input Type | Pro X/11: Soprano, Alto/Tenor, Low Male, Instrument, Bass Instrument. 2026: Soprano, Alto/Tenor, Baritone/Bass, High/Mid, Bass | Verified (guides) |
| Scales | Chromatic, Major, Minor + modes (Dorian, Phrygian, Lydian, Mixolydian, Locrian) | Verified (2026 FAQ) |
| Classic / Modern | Classic = Auto-Tune 5 character; Flex Tune and HQ Formant unavailable in Classic | Verified (guides) |
| Latency | Low Latency mode available; HQ/Formant in modern mode | Verified (guides) |
| Learn Scale / Target Notes / All Octaves | Present in Pro 11 | Verified (guide) |
| Graph mode / Time correction | Present in Pro/Pro 11, absent from the 2026 tier | Verified (guides) |
| ARA2 | Pro 11 | Verified (guide) |

## 5. Uncertain

- Exact pixel geometry, colours, and typeface of the reference. I compared visually against
  the screenshot; I did not measure it.
- Exact numeric precision of each readout in the reference (the screenshot shows integers
  for Retune Speed, one decimal for Natural Vibrato).
- Whether Retune Speed is 0–100 or 0–400 in the referenced build.
- Knob drag sensitivity and fine-adjust gestures (not observable from a still).

## 6. Design language to reproduce (not copy)

Dark charcoal surfaces, a single centred circular display, four primary knobs with
name+value capsules, a thin uppercase micro-label style, a restrained cyan accent, and a
piano keyboard with per-note state. `@KUSIC 4NTARES` branding stays; no Antares assets.
