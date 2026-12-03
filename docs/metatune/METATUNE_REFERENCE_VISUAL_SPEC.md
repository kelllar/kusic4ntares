# MetaTune — Reference Visual Specification

Reference-lock document. **No production code was modified.** This is the visual
specification for the MetaTune experience, derived from the supplied screenshot
and the official Slate Digital GUI captures already in the research set.

## 1. Sources

| Source | What it is | Use |
|---|---|---|
| User-supplied MetaTune screenshot (700×527) | The exact image supplied in this conversation, **Presets browser open** | Primary visual target |
| `metatune-gui.png` (1700×1344, docs.slatedigital.com/MetaTune) | Official GUI capture, browser closed | Pixel measurements, palette, proportions |
| `topbar.png` (1700×68) | Official top bar | Top-bar ordering |
| `heatmaps.png` (1296×70) | Official heat strips | HeatMap treatment |
| `minor-hold.png` (575×61) | Official chord/Hold row | Chord selector states |
| Official guide (docs.slatedigital.com/MetaTune) | Textual behaviour | Control semantics, animation claims |

The supplied image and the official capture show the same interface; the
supplied one adds the open Presets browser. Measurements below are from the
1700×1344 capture, expressed in pixels and as percentages of that frame.

## 2. Overall composition

The interface is a **single dark window, no tabbed pages**, split into four
regions:

1. **Top bar** — 0…60 px (4.5 % of height).
2. **Hero area** — 60…810 px: group rail left, huge Orb centre, Speed/Sustain/
   Amount right.
3. **Control row** — 810…885 px: chord selector and Note Stabilizer / Low
   Latency.
4. **Lower area** — 885…1344 px: HeatMaps, tone volume, keyboard, right-hand
   utilities (eyes, bypass, pitch reference), Chromatic.

The whole layout is **asymmetric**: the Orb occupies the left-centre, the
three tuning controls sit in a separate angled panel on the right, and the
keyboard runs full width beneath.

## 3. Measured element bounds (1700×1344)

| Element | Approx. bounds (px) | Proportion |
|---|---|---|
| Top bar | 0, 0, 1700, 60 | 100 % × 4.5 % |
| Preset name | 200, 10, 400, 40 | 23.5 % × 3 % |
| `metaTune` wordmark | 830, 8, 170, 44 | centred |
| Undo / redo | 1230, 10, 170, 40 | 10 % × 3 % |
| A / › / B | 1450, 10, 130, 40 | 7.6 % × 3 % |
| Help | 1650, 10, 40, 40 | 2.3 % × 3 % |
| Group rail | 0, 220, 60, 460 | 3.5 % × 34 % |
| Orb bounding box | 290, 155, 580, 570 | 34 % × 42 % |
| — centre | (580, 440) | 34.1 %, 32.7 % |
| — outer halo radius | 290 | 17.1 % of width |
| — violet ring radius | 120 | 7.1 % |
| — inner particle disc | 80 | 4.7 % |
| Speed knob | 1195, 140, 250, 250 | centre (1320, 265), r 125 |
| Sustain knob | 1470, 275, 150, 150 | centre (1545, 350), r 75 |
| Amount knob | 1340, 455, 260, 260 | centre (1470, 585), r 130 |
| Chord row | 0, 815, 760, 70 | 45 % × 5.2 % |
| — Note | 210, 820, 135, 60 | |
| — Major + Hold | 365, 820, 225, 60 | Hold is a segment of the pair |
| — Minor + Hold | 590, 820, 145, 60 | |
| Stabilizer row | 885, 830, 700, 55 | |
| — None / Short / Mid / Long | 885…1310 | 4 segments |
| — Note Stabilizer label | 1310, 840, 170, 40 | |
| — Low Latency | 1520, 830, 140, 50 | toggle |
| HeatMap block | 0, 885, 1500, 80 | input + output rows |
| HeatMap eye / swap | 1520, 900, 60, 30 | |
| Tone Volume | 0, 960, 190, 60 | slider 20, 990, 170, 18 |
| Keyboard | 205, 955, 1295, 375 | 76 % × 28 % |
| — note names | 205, 975, 1295, 60 | |
| — keys | 205, 1035, 1295, 295 | |
| Detected Notes eye / swap | 1520, 1000, 60, 30 | |
| Global Bypass | 1520, 1050, 180, 100 | power icon |
| Pitch Reference | 1500, 1170, 200, 150 | slider + `0cts 440.0Hz` |
| Chromatic | 0, 1280, 190, 64 | bottom-left pill |
| "hover to set scale" | 20, 1150, 150, 90 | two-line hint |

### Presets browser (from the supplied 700×527 image)

When open, a panel overlays the left side, **about 27 % of the width** and
**44 % of the height** (≈ 0, 60, 460, 590 at 1700 scale). It contains:

- `Presets` / `Groups` tabs.
- Toggle rows: **Keep My Scale**, **Note Stabilizer**, **Low Latency**.
- `+ New preset…`, `+ New folder…`.
- Numbered preset list (`01. Hip-Hop`, `02. Pop & Electronic`,
  `03. Natural Tuning`, `04. Signature`).
- The group rail remains visible below/behind it.

## 4. Palette (sampled from the official capture)

| Token | Value | Use |
|---|---|---|
| Window background | `#111112` | base |
| Right panel | `#373737` | angled tuning panel |
| Knob face | `#212121` | Speed / Amount / Sustain faces |
| Orb halo | `#838385` | soft outer particle aura |
| Orb ring | `#A38ECD` | violet ring |
| Orb core | `#563D70` | inner particle disc |
| Value arc | pink-lilac ≈ `#D895D5` bright, `#AE708F` edge | Speed / Amount illuminated arcs |
| Active pill | violet ≈ `#8A7BF0` | Note pill, Low Latency, keyboard tint |
| Keyboard tint | `#8A6FF4` / `#9A83F4` | white keys |
| Text | `#FFFFFF` bright, `#E8E8EA` body | labels / values |
| Secondary text | `#9A9A9F` | captions |

The palette is **violet + pink**, not teal. The Orb is the only element with a
large soft glow; the knobs are dark with thin luminous value arcs.

## 5. Typography

| Role | Character |
|---|---|
| Wordmark | `metaTune` — lowercase `meta`, capital `T`, white, ≈ 44 px |
| Section labels | uppercase, ≈ 18–20 px, 0.08–0.12 em tracking, grey |
| Knob names | Title Case (`Speed`, `Amount`, `Sustain`) under the value |
| Values | digital/mono, ≈ 40 px, white (`25.0`, `100`, `0`) |
| Small readouts | `0cts 440.0Hz`, uppercase captions |

## 6. Component character

- **Orb:** very large, soft white/grey particle halo, a violet ring, and a
  purple particle core. Two drag zones: inner = Speed, outer = Amount.
- **Speed:** large knob, thick pink tick-ring with a luminous arc, small notch
  at the arc end, dark face; a separate Sustain gauge arc sits at its top
  edge; value `25.0` above the name.
- **Sustain:** small knob with a vertical-pill icon and value `0`.
- **Amount:** large knob with the same pink tick-ring; value `100`.
- **Chord row:** Note / Major|Hold / Minor|Hold as pill segments; active pill
  filled violet.
- **Stabilizer:** four-segment pill row; Low Latency is a violet toggle.
- **HeatMaps:** two thin horizontal strips (input above output) with numeric
  placeholders and an eye/swap control.
- **Keyboard:** full width, violet-tinted white keys, dark black keys, note
  names above.
- **Right column:** eye/swap pairs, power-icon bypass, pitch-reference slider
  with both `cts` and `Hz`.
- **Group rail:** five small buttons 0–4 with instance counts.
- **Preset browser:** folder tree, toggles, list, tabs.

## 7. Animation and interaction — verified vs uncertain

**Verified from the official guide:**

- The **Speed readout shows the live effective speed** during playback, and the
  **Sustain gauge around the Speed knob moves with the note** (positive sustain
  shortens the effective speed; negative lengthens it).
- **HeatMaps** update from the input and output pitch; **Detected Notes**
  updates from the processed output.
- The Orb's inner zone edits Speed, the outer zone edits Amount.
- The pitch-reference value is shown in cents and Hz.

**Not established (do not invent):**

- The exact motion of the Orb's particle field (rotation, turbulence, audio
  reactivity, timing).
- Whether the Orb halo pulses with level or only with parameter changes.
- Exact easing constants for the gauges, any idle animation, and frame rates.
- Any animation beyond the audio-driven gauges and HeatMaps.

The particle look is a **rendering style**, not documented behaviour. A faithful
implementation may reproduce it as a static textured orb plus parameter-driven
ring motion, but must not claim a specific animation it cannot evidence.

## 8. Implementation before the first slice (historical)

At the time of this reference lock, META was a **DSP mode that reused the
Pro/Artist console with violet accents** (`docs/ui-pro-meta-20261110.png`,
`docs/ui-artist-meta-20261110.png`). The table below records that state; §11
records what replaced it on 10 Nov 2026.

| Reference element | Current state | Verdict |
|---|---|---|
| Full MetaTune composition | Pro/Artist console | **wrong layout** |
| Orb | none | **missing** |
| Speed / Sustain / Amount triad | Retune knob + Humanize | **generic / mislabelled** |
| Pink tick-ring value arcs | teal/violet knob arcs | **wrong treatment** |
| Chord row Note/Major/Hold/Minor/Hold | SET MAJOR/SET MINOR buttons + grid (Pro) | **missing / different** |
| Note Stabilizer + Low Latency | latency mode list (Pro) | **not implemented** |
| HeatMaps | none | **missing** |
| Tone generator / Tone Volume | none | **missing** |
| Keyboard | present, teal accent | **visually recoloured, not MetaTune** |
| Right column eyes / bypass / pitch ref | partial (bypass, Hz only) | **partial** |
| Group rail | none | **missing** (key transfer only) |
| Preset browser with folders | flat combo (Pro) | **partial** |
| Violet/pink palette | violet console accents | **colour only, not parity** |
| Signed Sustain / live speed gauge | `humanize` positive-only | **missing** |
| Orb animation | none | **missing** |

At that time the Meta mode was therefore a **recoloured Auto-Tune console**,
which is exactly the failure mode this specification was written to prevent.

## 9. Implementation implications (for the gated phase)

A faithful MetaTune layout requires the Step 1–3 work already planned:

1. `metaSpeedMs`, `metaSustain`, `noteStabilizer`, `doublerWidth/Mix`,
   `toneVolume` parameters (append-only).
2. Signed-sustain DSP on the existing note-age factor; Note Stabilizer with a
   real 280 ms delay; Doubler; HeatMap/Detected Notes history.
3. A dedicated `MetaEditor` with the measured layout above, an Orb, the
   Speed/Sustain/Amount triad, chord row, stabilizer row, HeatMaps, tone row,
   keyboard, right column, group rail, preset browser.
4. Audio-driven animation only for the gauges, HeatMaps and Detected Notes;
   the Orb particle motion must be documented as a style choice, not a
   verified behaviour.

## 10. Approval gate (updated 10 Nov 2026)

The gate was opened **only for the first slice**: Meta Speed/Amount/signed
Sustain, Note Stabilizer with the real 280 ms delay, Low Latency, the Orb and
the dedicated META editor. `docs/PHASE-STATUS.md` records the decision.

Still gated / deferred: HeatMaps, Detected Notes, Doubler, tone generator,
chord-row Hold latches, preset folders, group rail and machine-wide Groups.

## 11. First-slice implementation (10 Nov 2026)

`docs/ui-meta-20261110.png` is the built META editor at 1280×1012;
`docs/ui-meta-small-20261110.png` is the 1024×810 minimum;
`docs/ui-meta-hold-20261110.png` shows HOLD engaged.

| Reference element | Implemented state | Verdict |
|---|---|---|
| Full MetaTune composition | dedicated META layout with angled right panel | **implemented** |
| Orb | 436×436, inner = Speed, outer = Amount, one violet ring + particle core; static texture, no invented motion | **implemented** |
| Speed / Amount / Sustain | separate knobs, value above / name below, pink-lilac arcs, signed sustain | **implemented** |
| Pink tick-ring value arcs | pink-lilac arcs on dark faces | **implemented** |
| Chord row | Note / Major / Minor pills (filled violet) + the existing HOLD button | **partial** — latches deferred |
| Note Stabilizer + Low Latency | combo + toggle, real 280 ms delay reported to the host | **implemented** |
| HeatMaps | none | **deferred** |
| Tone generator / Tone Volume | none | **deferred** |
| Keyboard | full width, violet-tinted keys, META accent | **implemented** |
| Right column eyes / bypass / pitch ref | bypass, pitch reference in Hz | **partial** — eyes and cents readout deferred |
| Group rail | none | **deferred** |
| Preset browser with folders | top-bar preset combo | **partial** |
| Violet/pink palette | measured palette applied | **implemented** |
| Signed Sustain / live speed gauge | signed sustain implemented; the readout is the parameter, not a live effective-speed gauge | **partial** |
| Orb animation | none by design | **not claimed** |

Recorded differences: left-aligned wordmark, Sustain as its own knob instead of
a gauge around Speed, faint outer drag boundary instead of a second ring, and a
combo box where the reference shows four Stabilizer segments.
