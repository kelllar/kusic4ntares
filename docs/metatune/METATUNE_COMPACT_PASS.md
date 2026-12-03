# MetaTune compact-sizing pass

Date: **10 Nov 2026**. Scope: composition only; no DSP, parameter or control
behaviour changes.

## Measurements at 1280×1012

| Element | Before | After | Change |
|---|---|---|---|
| Orb assembly | 219,113 436×436 | 247,141 380×380 (centre 437,331) | −12.8 % |
| Speed | 884,79 240×240 | 887,92 214×214 | −10.8 % |
| Amount | 992,340 230×230 | 1004,352 206×206 | −10.4 % |
| Sustain | 1128,168 140×140 | 1111,180 126×126 | −10.0 % |
| Chord row / Stabilizer / HeatMaps / keyboard | unchanged | unchanged | 0 % |

The orb, violet ring and fluid core remain concentric because they are derived
from the same component centre. The particle halo scales with the orb, and its
alpha was reduced (0.82/0.14 layers, softer band glow) so it reads as atmosphere
instead of a dominant ring.

Speed/Amount keep their segmented tick rings and inside-face readouts. Their
text is derived from the dial size, so it scales with the controls rather than
using fixed pixel offsets. Sustain remains smaller than Speed.

The right panel now has more even padding: Speed centre 994,199; Amount centre
1107,455; Sustain centre 1174,243; roughly 40–70 px to the panel edges.

## Verification

- Native 1280×1012 and 1024×810 renders inspected.
- Orb animation is still timer/phase/level driven at 30 Hz. Representative
  frames were captured at both sizes:
  `docs/ui-meta-orb-compact-frame-a/b-20261110.png` (1280) and
  `docs/ui-meta-orb-small-frame-a/b-20261110.png` (1024).
- Pixel differences between the 1280 frames: mean channel delta 0.72, 1.3 % of
  orb pixels changed. At 1024 (350 ms vs 2500 ms): mean 6.17, 13.3 % changed.
  No static substitute is used.
- Meta keyboard, Hold latches, Stabilizer segments, Low Latency switch, HeatMaps
  and pitch reference remain at their previous sizes and hitboxes.
- `no visible controls overlap` passes in all three interfaces.
- Meta is still the visual focal point; no control was removed or simplified.

Screenshots:

- `docs/ui-meta-20261110.png`
- `docs/ui-meta-small-20261110.png`
- `docs/ui-meta-hold-20261110.png`

## Tests

```
DSP conformance        381 passed, 0 failed
Plug-in self-test      144 passed, 0 failed
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
installed = built       AU 9e970c1d…, VST3 629152ef…
```

The compiled plugin was launched through the snapshot harness at both sizes and
the installed AU/VST3 were loaded by the host harness (exit 0).

## Remaining differences

- The supplied MetaTune capture is a flat 1700×1344 UI; this composition is
  intentionally ~13 % more compact than a literal scale, by product direction.
- Group rail and Tone Volume remain deferred; Detected Notes now has input/output swap.
- Orb motion is still a restrained approximation of the undocumented original.
