# Reference inventory — ARTIST / PRO / META

Updated **10 Nov 2026** for the continuous visual-parity campaign.
Original reference files are preserved unchanged in `docs/reference/`.

## 1. Controlling references

| File | Resolution | Product / mode | Source | Establishes |
|---|---|---|---|---|
| `docs/reference/autotune-artist-official-2000x750.webp` | 2000×750 (original WebP) | Auto-Tune Artist, official | Antares blog “Introduction to AutoTune Artist”, hero image, downloaded 10 Nov 2026 | Original bytes of the Artist reference |
| `docs/reference/autotune-artist-official-2000x750.png` | 2000×750 (UI within a laptop mockup) | Auto-Tune Artist, official | PNG copy of the WebP for tooling | Full Artist window composition, header ordering, console proportions, knob/label character, keyboard proportions |
| `docs/reference/autotune-artist-ui-620x440.png` | 620×440 | Auto-Tune Artist, cropped UI | Crop of the above at x≈1175, y≈175 | Measurable Artist layout and typography |
| `docs/reference/autotune-pro-2020.jpg` | 900×572 | Auto-Tune Pro (2018–2020), VIEW: ADVANCED | Supplied reference / ProducerSpot, already in the project | PRO console, CREATE VIBRATO, target row, note grid, keyboard |
| `docs/reference/metatune-gui-1700x1344.png` | 1700×1344 | MetaTune, official | Official GUI capture (`docs.slatedigital.com/MetaTune`), preserved from the research set | Full MetaTune composition, Orb, knob style, chord/stabilizer row, HeatMaps, keyboard, right column |
| `docs/metatune/METATUNE_REFERENCE_VISUAL_SPEC.md` | text | MetaTune | Measured from the 1700×1344 capture | Pixel bounds, palette, component character, animation evidence |

## 2. Supporting references

| File | Purpose |
|---|---|
| `docs/autotune/AUTOTUNE_REFERENCE_RESEARCH.md` | Verified Auto-Tune control facts and ranges |
| `docs/metatune/METATUNE_REFERENCE_RESEARCH.md` | Verified MetaTune feature semantics |
| `docs/metatune/METATUNE_REFERENCE_VISUAL_SPEC.md` | Measured MetaTune layout/palette |
| `docs/reference/compare.html` | Existing side-by-side helper |

## 3. Current-output screenshots (not references)

These are renders of the compiled plugin. They must never be used as their own
reference or compared across modes.

| File | Mode | Size |
|---|---|---|
| `docs/ui-artist-20261110.png` | ARTIST | 1280×720 |
| `docs/ui-artist-small-20261110.png` | ARTIST | 1024×720 (needs re-render at the real minimum) |
| `docs/ui-pro-20261110.png` | PRO | 1280×1060 |
| `docs/ui-meta-20261110.png` | META | 1280×1012 |
| `docs/ui-meta-small-20261110.png` | META | 1024×810 |
| `docs/ui-meta-hold-20261110.png` | META, Major Hold latched | 1280×1012 |
| `docs/ui-meta-orb-frame-a-20261110.png` | META Orb frame A | 460×460 crop |
| `docs/ui-meta-orb-frame-b-20261110.png` | META Orb frame B (1.1 s later) | 460×460 crop |

## 4. Comparison setup

- **ARTIST**: reference UI crop 620×440, aspect 1.409. Current design 1280×720,
  aspect 1.778. The crop is a laptop-screen perspective, so absolute
  proportions are approximate; compare regions and relative sizes, not raw
  pixels. Capture current ARTIST at 1280×720 and 1024×720.
- **PRO**: reference 900×572, aspect 1.573. Current design 1280×1060, aspect
  1.208. The reference is a different product generation/aspect; use it for
  component character and ordering, not absolute window geometry. PRO keeps its
  established identity.
- **META**: reference 1700×1344, aspect 1.265. Current design 1280×1012, aspect
  1.265 — exact aspect match, scale factor 0.7529. This is the only interface
  where pixel proportions can be compared directly.

## 5. Unresolved / ambiguous

- The Artist reference is a laptop mockup at ~620×440 UI pixels. Exact pixel
  geometry cannot be recovered; component proportions are estimated from the
  crop and cross-checked against the Auto-Tune Pro reference.
- MetaTune’s Orb animation is not documented frame-by-frame. The reference
  still shows a fluid, irregular core and a bright particle halo; motion
  character is inferred and will be reported as an approximation, not exact.
- The exact MetaTune typeface is not licensed/identifiable from the capture.
  Menlo/Futura/Helvetica Neue remain the documented substitutes.
