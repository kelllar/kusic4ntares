# Auto-Tune knob fidelity pass

Date: **10 Nov 2026**. Scope: the shared Auto-Tune/PRO knob renderer.
MetaTune's own knob language was not changed.

## 1. Defects found in the audit

1. **Wrong housing/face/arc relationship.** The face was too large and the arc
   sat too close to it; the reference has a small recessed face, a thick tube
   arc near the outer ring, and a broad housing.
2. **Flat housing.** The outer ring was a single gradient disc with a thin
   outline; it lacked the reference's layered ring, inner groove and bevel.
3. **Retune arc disagreed with its readout.** The dial used an inverted proxy
   for the interaction (`0` hardest at the top) but the arc used the speed, so
   `RETUNE SPEED 30` drew a ~30 % arc while the pointer sat near 70 %. The dial
   now uses the speed directly: 0 at the bottom, 100 at the top, and the
   pointer, arc, drag and typed entry all agree.
4. **Bulbous / inconsistent endpoints.** Rounded strokes plus a start dot made
   the arc ends look blobby; the endpoint was not distinct from the pointer.
5. **Labels did not scale down.** A fixed 13.5/14.5 px label was used on 50 px
   top-bar knobs, clipping the name/value bands. Type is now clamped to the
   available band height.
6. **Reference Hz readout had no unit** in the top bar.
7. **Bipolar knobs filled from the minimum, not from zero.** Transpose,
   Formant, Input, Output, Natural Vibrato and the A4 reference showed a
   half-filled arc at 0. They now centre at zero: no arc at 0, left arc for
   negative values, right arc for positive values.
8. **No visible disabled treatment from the renderer**; Flex relies on the
   component alpha, which now reads correctly against the new housing.

## 2. Implementation

Files changed:

- `Source/ui/LookAndFeel.cpp` — standard rotary renderer rebuilt.
- `Source/ui/Knob.h` / `Source/ui/Knob.cpp` — arc transform, adaptive label
  type, value-band rotation, pill/gap handling.
- `Source/PluginEditor.cpp` / `.h` — Retune arc transform, top-bar bands,
  reference Hz suffix, test hook.
- `Tools/RenderUI.cpp` — `--set id value`, `--settle`, knob-state regression.

Final measured geometry (fraction of knob radius):

| Element | Value |
|---|---|
| Recessed face | 0.53 R |
| Arc centreline | 0.75 R |
| Arc thickness | **6.0 %** of diameter (7.0 % on compact controls); superseded the 9.2/10.5 % values below |
| Outer bezel | 0.95 R |
| Bezel ticks | 4 cardinal, embossed |
| Pointer | small triangular pointer, on the face, separated from the arc |
| Arc endpoint | square cut with pointer; rounded start cap |

The arc is a solid illuminated tube with only a restrained contact shadow; all
halo/glow passes and the inner specular strip were removed at the product
owner's request. The face has a top inner
shadow, a dark contour and a bottom rim light.

Main knobs use a raised outer housing band with a top sheen, bottom shadow and
four embossed notches; the body is dark, so the illuminated arc reads as a tube
sitting in the housing.

Controls below 110 px use a compact variant: a larger face, a thin outer bezel
instead of the broad raised band, no ticks on the 44 px header knobs and two
subtle ticks on the 84 px Create Vibrato knobs. This keeps the small controls
from looking like shrunken large knobs.

Pass 2 refinement: thickness raised from 9 % to 10.5 % (12 % compact), the
triangular pointer was reduced by ~33 %, and the extra housing groove/strong face
rim were removed to avoid a stack of concentric rings.

Pass 3 (11 Nov 2026): the owner asked for slightly less thick arcs. Thickness is
now 9.2 % of diameter (10.5 % compact), i.e. ~12 % thinner than pass 2, and the
MetaTune segmented band went from 8 % to 7 % of radius (4 % → 3.5 % of
diameter). Radius, face size, housing, pointer and colours are unchanged, so the
knobs keep the same layout and readability while the tube reads lighter.

Pass 4 (superseding pass 3): the final renderer is thinner again — **6.0 %** of
diameter on standard knobs and **7.0 %** on compact controls, with the MetaTune
segmented band at **5.2 %** of radius. The 9.2/10.5 % and 8/7 % figures above are
kept as history; `Source/ui/LookAndFeel.cpp` is the source of truth
(`size * (compact ? 0.070f : 0.060f)`, Meta `R * 0.052f`).

## 3. States verified

- Retune: 0 (empty arc, pointer at start), 30 (30 %), 100 (full arc).
- Flex: 100, and disabled in Classic (component alpha 0.42).
- Natural Vibrato: 0 (no arc, pointer at centre), −100 (left arc),
  +100 (right arc).
- Transpose: 0 (no arc), −12 (left arc), +12 (right arc).
- Reference: 440 Hz (no arc), 415 Hz (left arc), 466 Hz (right arc).
- Input/Output/Formant share the same bipolar zero-centre rule.
- Top-bar labels/values at 50 px, Create Vibrato at 140×120, main at 196 px.
- Meta: unchanged; render checked for regressions.

Before / after:

- Before: `docs/ui-knob-detail-20261110.png` (old renderer).
- After: `docs/ui-knob-reference-vs-current-20261110.png` (reference left,
  current right).
- State sheets: `docs/ui-knob-states-main-20261110.png`,
  `docs/ui-knob-states-top-20261110.png`.
- UI: `docs/ui-artist-20261110.png`, `docs/ui-pro-20261110.png`,
  `docs/ui-meta-20261110.png`.

## 4. Verification

```
DSP conformance        381 passed, 0 failed
Plug-in self-test      144 passed, 0 failed
  including            Retune arc follows the displayed speed [0.00 / 0.30 / 1.00]
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
```

The compiled AU/VST3 were launched through the snapshot and host harnesses, not
only built. The 1024 px Artist render, the 1024×810 Meta render and 2× knob
crops were inspected. The host harness loaded the installed AU and VST3
(50 assertions, exit 0).

## 5. Remaining differences

- The supplied knob reference is a perspective crop from a product image. The
  native flat render cannot reproduce its camera perspective; geometry and
  shading are matched as closely as the evidence supports.
- The reference uses a proprietary typeface; Menlo/Helvetica Neue/Futura remain
  the documented substitutes.
- The reference label capsule in PRO is slightly wider than the knob; ours is
  still knob-width. This is a low-impact difference.
- ARTIST header title/scrollbar and META group rail/Tone Volume remain outside
  this knob pass.

No pixel-perfect claim is made.
