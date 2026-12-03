# @KUSIC M3TATUNE — UI Specification

**Status: parity pass 1 implemented (10 Nov 2026).** This document describes
the editor that ships in the build and keeps the deferred items explicit. It is
not a claim of full MetaTune parity.

> **Layout authority:** `METATUNE_REFERENCE_VISUAL_SPEC.md` (10 Nov 2026) is the
> measured reference specification. This document records what was actually
> built from it and where the build deliberately differs.

## 1. Branding

**Wordmark:** `M3TATUNE` — original lettering, no Slate assets.

- Accent bar at x 16, `M3TATUNE` at x 30, `@KUSIC` second tier above the left
  edge, `3` in the mode accent (`#D895D5`).
- The META lockup is left-aligned in the top bar. The reference centres its
  wordmark; the left placement keeps INTERFACE / PRESET / KEY reachable and is
  a recorded difference, not an oversight.
- Same font roles as the Auto-Tune build (Futura Bold wordmark, Helvetica Neue
  labels, Menlo values); no new faces.

## 2. Palette

Base charcoal is shared with Auto-Tune; the Meta identity is carried by violet
and pink-lilac.

| Token | Value | Use |
|---|---|---|
| Window background | `#111112` (gradient `#17171a → #101012` top bar) | base |
| Right tuning panel | `#38383d → #232326` | angled panel |
| Knob face | `#212121` | Speed / Amount / Sustain |
| Orb violet ring | `#A38ECD` | the single bright orb ring |
| Orb core | `#563D70` | particle disc |
| Value arc | `#D895D5` | Speed / Amount knobs |
| Mode accent | `#7C6BFF` | pills, keyboard, reference knob |
| Value text | white mono | Speed / Amount / Sustain readouts |
| Secondary text | `#9A9A9F` | captions |

The Orb is the only large glow; knobs are dark with thin luminous arcs. Values
are white, not tinted; only the arcs and active pills carry the accent.

## 3. Implemented layout (1280 × 1012)

```
┌────────────────────────────────────────────────────────────────────────────┐
│ [bar] M3TATUNE   INTERFACE  PRESET  SAVE A/B UNDO REDO   KEY       BYPASS │ 0–56
├───────────────────────────────────────────────┬────────────────────────────┤
│                                               │  SPEED (240 box)           │
│                                               │         SUSTAIN (126)      │
│                  ORB (436 × 436)              │                            │
│                                               │  AMOUNT (230 box)          │
│                                               │                            │
├───────────────────────────────────────────────┴────────────────────────────┤
│ SELECT   [NOTE] [MAJOR] [MINOR] [HOLD]                                     │ 600–642
│ NOTE STABILIZER  [combo]  [LOW LATENCY]                                    │ 648–694
│ KEYBOARD                                                                   │ 704
│ [piano keyboard 975 × 260]                        [REFERENCE knob]         │ 730–990
└────────────────────────────────────────────────────────────────────────────┘
```

Measured bounds in the 1280×1012 design space:

| Element | Bounds (x, y, w, h) |
|---|---|
| Top bar | 0, 0, 1280, 56 |
| Interface / preset / key | 190,16 / 300,16 / 700,16 |
| Orb | 247, 141, 380, 380 (centre 437, 331); animated fluid core. Intentionally ~13 % smaller than the literal 1700×1344 scale to open negative space |
| Speed knob | 887, 92, 214, 214; inside-face readout |
| Sustain knob | 1111, 180, 126, 126; no-arc dial |
| Amount knob | 1004, 352, 206, 206; inside-face readout |
| Angled panel | (850,56) (1280,56) (1280,620) (900,620) |
| Note / Major / MajorHold / Minor / MinorHold | 160 / 252 / 338 / 394 / 480, y 606, h 36 |
| Stabilizer segments | 590, 606, 360, 36 |
| Low Latency switch | 1080, 602, 180, 44 |
| HeatMaps | 110, 660, 470, 16 and 110, 682, 470, 16 |
| Keyboard | 154, 730, 975, 260 (one octave, 12 keys) |
| Global bypass | 1150, 764, 90, 42 |
| Pitch reference slider | 1140, 892, 116, 12; Hz + cent readouts below |

The compact pass reduces the orb by ~13 % and Speed/Amount by ~10 %, while the
keyboard, chord row, Stabilizer, HeatMaps and right utilities keep their sizes.
The orb remains concentric and the controls keep their centres close to the
reference; Sustain stays smaller than Speed to preserve hierarchy.

### Differences from the reference

| Reference element | Implemented | Reason |
|---|---|---|
| Wordmark centred | left-aligned lockup | keeps INTERFACE / PRESET / KEY in the top bar |
| Bindable group rail 0–4 | absent | Groups deferred |
| HeatMaps + eyes | absent | deferred |
| Detected Notes + eyes | absent | deferred |
| Doubler | absent | deferred |
| Tone volume / tone generator | absent | deferred |
| 4-segment Stabilizer row | four-segment control + Low Latency switch | matched |
| Major+Hold / Minor+Hold latches | Note / Major+Hold / Minor+Hold; Hold changes the key and keeps the chord | matched (single-click latch) |
| Preset browser overlay with folders | top-bar preset combo | folders deferred |
| Pitch reference slider with cts + Hz | horizontal slider with live Hz + ct readouts | matched |
| Sustain gauge around Speed | separate Sustain knob | clearer precise control |
| Orb particle motion | animated fluid blob + cached particle halo, level-responsive | motion character is a restrained approximation; exact motion is undocumented |

The outer Orb drag zone is marked by a very faint circle rather than a second
bright ring, so the screen keeps the reference's one-ring / one-halo look.

## 4. Typography

| Role | Face | Size in META |
|---|---|---|
| Wordmark | Futura Bold | 20 px in the bar |
| `@KUSIC` | Helvetica Neue Medium, wide tracking | 7.5 px |
| Knob values | Menlo Bold | 0.135 × knob width (≈32 px Speed, ≈19 px Sustain) |
| Knob names | Helvetica Neue Medium, Title Case | 0.062 × knob width (≈14 px Speed) |
| Section labels | Helvetica Neue Medium, uppercase | 9.5–10 px |
| Status | Menlo Bold | 9 px |

Values sit **above** the dial and names **below** it, matching the reference
stack; digits use a fixed-width box so the arc end never shifts.

## 5. Numeric behaviour (implemented)

| Control | Range | Step | Display |
|---|---|---|---|
| Speed | −3 … 200 ms | 0.1 | `25.0`, `-2.5` |
| Amount | 0 … 100 % | 1 | `100` |
| Sustain | −100 … 100 % | 1 | `+40`, `0`, `-20` |
| Note Stabilizer | None / Short 40 / Mid 80 / Long 200 ms | — | text |
| Pitch reference | 415 … 466 Hz | 0.1 | `440.0 Hz` |

Speed is the only Meta control with a decimal. Negative values still drive the
hard-lock path and the readout stays truthful.

## 6. Interaction (implemented)

- **Orb:** drag inside the inner half = Speed; drag the rest = Amount. Vertical
  drag, relative to the start value; no hidden axis lock yet.
- **Knobs:** drag, wheel, ⌘+drag fine, ⌥+click reset, double-click edits the
  number only. The speed proxy slider runs `200 − ms` because the DSP value
  decreases as speed gets harder.
- **Note / Major / Minor:** set `scale` to chromatic / major / natural minor and
  fill the active pill violet. The Hold latches keep the chord and make Meta
  keyboard clicks change the key instead of toggling a note.
- **HOLD:** the reference-style Major/Minor Hold latches are implemented in
  META. The separate Auto-Tune display-freeze HOLD remains in ARTIST/PRO.
- **HeatMaps / Detected Notes:** eye buttons hide/show their strips; both have
  working input/output swap controls.
- **Stabilizer:** four-segment control; choosing Short/Mid/Long turns on the
  target gate and the real 280 ms delay. Toggling adds/removes latency, so a
  brief gap is expected and documented.
- **Low Latency:** removes the NS delay and gate.

## 7. Mode transition

- INTERFACE → Meta sets `uiMode = 2`, enables the Meta DSP mapping, forces
  `tuneMode = Meta`, applies the violet accent, and resizes to 1280×1012.
- Leaving META restores the previous Auto/Meta DSP mode and the previous height.
- The Meta mapping is derived from the persisted `uiMode` on state load, so
  closing the editor does not silently change the sound.
- Shared: key, scale, note mask, reference tuning, keyboard, presets, HOLD.
- Per interface: Speed / Amount / Sustain values are saved in the plug-in state.
- No parameter is reset or duplicated by switching.

## 8. Responsive rules (implemented)

- META window: 1024×810 … 1920×1520, fixed aspect 1280/1012 (≈1.265).
- All Meta bounds scale from the 1280×1012 design; label and value type scale
  with knob width, so nothing clips at the minimum size.
- At 1024×810 the Speed / Sustain / Amount boxes stay disjoint; the self-test
  asserts zero overlaps among visible controls in all three interfaces.
- ARTIST keeps its 1280/720 aspect; PRO keeps 1280/1060. The aspect changes on
  interface switch by design.

## 9. Deferred / partial

Group rail and machine-wide Groups (unapproved), Tone Volume / tone generator
(needs a real synth), Detected Notes history overlay (only the exact-note bar
exists), full-width HeatMaps (compact real strips exist), Doubler, preset
browser/folders, live speed/sustain gauge, chromatic toggle-back, Keep My Scale,
tooltip toggle.

## 10. Accessibility and clarity

- Every control keeps a tooltip.
- Colour is never the only signal: active picks are filled pills with text;
  HOLD shows `HOLD: DISPLAY FROZEN`; the status line names the mode.
- Secondary text uses the existing contrast tiers.
