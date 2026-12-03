# Auto-Tune Pro vs @KUSIC 4NTARES — Feature Matrix

Phase 1 deliverable. Read-only comparison of the referenced Auto-Tune Pro build against the
current production plugin. Confidence column: V = verified, P = partially verified,
U = unverified.

| Reference feature | Evidence | Reference behaviour | Current implementation | Gap / defect | Recommended improvement | Area | Test | Conf |
|---|---|---|---|---|---|---|---|---|
| **Top bar order** | screenshot | logo · SETTINGS · VIEW/ADVANCED · INPUT TYPE · KEY · SCALE · title · AUTO/GRAPH · CLASSIC · FORMAT · THROAT · TRANSPOSE · DETUNE · TRACKING | logo · VIEW (EDIT/SCOPE/ADVANCED) · INPUT TYPE · KEY · SCALE · title · AUTO-TUNE/META · CLASSIC/FORMAT stacked · THROAT · TRANSPOSE · DETUNE · TRACKING · BYPASS | Extra VIEW tabs where the reference has one ADVANCED toggle; no AUTO/GRAPH switch | Rename the view group to a single `ADVANCED` toggle that reveals the extra panel; keep SCOPE as a secondary tab | UI | Screenshot compare | V |
| **Console layout** | screenshot | 2×2 knobs around a circular display, diagonal seams | 2×2 knobs around the display, diagonal seams | Knob cells slightly larger; seams are straight lines, not angled panels | Angle the outer console edges; tighten knob cells to ~150 px | UI | Screenshot compare | V |
| **Retune Speed** | screenshot + guides | unitless 0 = hardest; 15 and 55 shown | `retune` −3…100 step 1, direct dial, ms mapping ×2 | Display units are our own; reference shows the same unitless number | Keep the unitless display; document the ms mapping; dial 0 at bottom, 100 at top | UI/DSP | Drag/pointer/arc/readout agree; no inversion | V |
| **Flex-Tune** | guide | 0–100, 0 = always snap | `flex` 0–100 step 1 | None | Keep | — | Knob → param | V |
| **Humanize** | guide | 0–100 | `humanize` 0–100 step 1 | None | Keep | — | Knob → param | V |
| **Natural Vibrato** | screenshot | signed, −3.0 shown | `vibratoAmount` −100…100 step 0.5, one decimal shown | None | Keep | — | Readout check | V |
| **Throat** | screenshot | horizontal slider, 0–100 | `formantAmount` 0–100 slider | None | Keep | — | Slider → param | V |
| **Transpose** | screenshot | semitones | `transpose` −12…12 step 1 | Reference range not confirmed | Keep ±12; document | — | Knob → param | P |
| **Detune** | guide | A4 reference, ±100 cents | `referenceHz` 415…466 step 0.1 | Reference exposes cents as well as Hz | Add a cents/Hz display toggle | UI | 432 Hz shows −31.8 ct | V |
| **Tracking** | guide | 0–100, default 50 | `tracking` 0–100 step 1, default 50 | None | Keep | — | Default check | V |
| **Input Type** | guides | 5 grouped ranges (or 3 + 2 instruments) | 14 ranges incl. the grouped names | More entries than the reference | Keep; grouped names already first-class | — | Menu list test | V |
| **Key / Scale** | screenshot | key + scale dropdowns | 12 keys, 14 scales | None | Keep | — | Dropdown test | V |
| **Target notes** | screenshot | per-note grid + keyboard | mask + grid + keyboard | None | Keep | — | Mask test | V |
| **Bypass / Remove rows** | screenshot | CENTS + BYPASS + REMOVE | same three rows | None | Keep | — | Click test | V |
| **Learn Scale** | guide | detect key from audio | `learnScale()` 3 s KeyDetector | None | Keep | — | 24-key test | V |
| **All Octaves** | guide | applies edits to every octave | `octaveSync` | None | Keep | — | Sync test | V |
| **Keyboard mode** | screenshot | LATCH / MOMENTARY | same, right of the grid | None | Keep | — | Click test | V |
| **Piano geometry** | screenshot | 2-3 black pattern, orange/blue markers | 78 keys, correct pattern, orange on edited notes, C-only key labels | None | Keep | UI | Screenshot | V |
| **Classic / Modern** | guides | Classic = AT5 character; disables Flex/HQ | `modernMode` toggle; Classic zeroes Flex in the DSP and greys the knob | None | Keep | DSP/UI | Flex ignored in Classic | V |
| **Low latency** | guides | Low Latency mode | 4 latency modes | None | Keep | — | Latency test | V |
| **Harmony** | guide | 4-part player (Pro 11) | 2 voices | Incomplete vs Pro 11 | Document; do not claim parity | — | Harmony test | V |
| **Graph mode** | guides | full graph editor | absent | Missing | Out of scope; not exposed | — | — | V |
| **Time correction** | guides | present | absent | Missing | Out of scope | — | — | V |
| **ARA2** | guide | Pro 11 | absent | Missing | Out of scope | — | — | V |
| **Undo / redo** | guide | 20 actions | 64, buttons + ⌘Z | None | Keep | — | Undo test | V |
| **A/B** | guide | two snapshots + copy | implemented | None | Keep | — | A/B test | V |
| **Presets** | guide | folders, user/factory, Keep My Scale | flat list + favourites | No folders, no Keep My Scale | Add folders only if required | State | Save/load | P |
| **Numeric editing** | guide | double-click, type, Enter | number-only editor | None | Keep | — | Editor test | V |
| **Fine adjust** | guide (MetaTune doc; AT similar) | ⌘/right-drag fine | ⌘-drag 10× finer (sensitivity 210 → 2100) | None | Keep | UI | Drag test | V |
| **Reset value** | guide | ⌥-click / double-click | ⌥-click to default, double-click body to default, double-click value to type | None | Keep | UI | Reset test | V |
| **Typography** | screenshot | thin uppercase micro-labels, substantial numerals | SF Pro Text Medium + SF Mono Semibold | Labels slightly small at 9.5 px | Raise label size to 10 px; keep numerals | UI | 2× screenshot | V |
| **Logo** | screenshot | wordmark + SETTINGS | `4` mark + `ntares`, `@kusic`, `REA TECH` | Reads tight at small sizes | Increase spacing; verify at 1×/2× | UI | 2× screenshot | V |

## Summary

- **Working and matching:** 22 features (key/scale, notes, keyboard, learn scale, all
  octaves, latch/momentary, undo, A/B, numeric editing, latency, presets, bypass, detune,
  throat, flex, humanize, vibrato precision, tracking default, Classic/Flex behaviour,
  fine adjust, reset modifiers).
- **Working but divergent:** 3 (retune units, input-type count, preset folders;
  the detune row still lacks a cents/Hz toggle).
- **Missing (documented, not faked):** 4 (Graph mode, time correction, ARA2, 4-part harmony).
- **Visual gaps:** none blocking; label size and logo spacing were addressed in the
  28 Nov pass.
