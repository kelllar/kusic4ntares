# Visual parity defect ledger

Ordered by visual impact. `measured` means taken from the reference image or the
rendered build; `estimated` means inferred from a mockup/perspective crop.
Status: **open**, **improved**, **resolved**, **blocked**.

Last pass: **11 Nov 2026, ARTIST centre-meter correction + distribution audit**.

## META (controlling reference: 1700×1344, scale 0.7529)

| # | Defect | Reference | Current 1280×1012 | Severity | Status |
|---|---|---|---|---|---|
| M1 | Orb was a static textured sphere | Irregular fluid core, violet ring, bright white particle halo, organic motion | Animated irregular blob, cached particle halo, violet ring, audio-level response; motion is a restrained approximation | critical | improved |
| M2 | Speed/Amount/Sustain readouts sat outside the dials | Value and name inside the dark face | Value and name inside the face (`MetaKnob` style) | critical | resolved |
| M3 | No segmented tick-ring / pink band | Many small ticks; active arc is a segmented pink band | 48–72 ticks, segmented pink arc, end marker | critical | resolved |
| M4 | Dense 78-key keyboard | One octave, 12 large keys, labels at the top, violet gradient | One-octave `MetaKeyboard`, labels at top, clickable pitch classes | critical | resolved |
| M5 | Header left-aligned and crowded | Preset/transport left, centred wordmark, undo/redo/A-B/help right | Compact mark + interface/preset/key left, centred M3TATUNE, transport right | high | improved |
| M6 | No Hold pairs | Note · Major+Hold · Minor+Hold | Note/Major+Hold/Minor+Hold; latches change the key and keep the chord | high | resolved |
| M7 | Stabilizer was a combo box | Four-segment pill row | Four-segment `ChoiceSegments` | high | resolved |
| M8 | Low Latency was a text button | Small violet switch | Labelled `BoolSwitch` | medium | resolved |
| M9 | HeatMaps / Tone Volume absent | Input/Output strips, eye/swap, Tone Volume | Full-width real histograms with eye + swap; Tone Volume still deferred | high | improved |
| M10 | Right utilities absent | Eye/swap, Global Bypass, Pitch Reference with ct + Hz | Bypass, horizontal Hz pitch reference with live ct readout; input/output Detected Notes history with eye + swap | high | resolved |
| M11 | Group rail absent | 0–4 rail | absent | medium | blocked (Groups unapproved) |
| M12 | Speed live/sustain gauge absent | Thin gauge at the top of Speed | Thin parameter-driven gauge arc inside the Speed dial | medium | improved |
| M13 | Preset browser absent | Top-bar browser with folder rows | flat combo | medium | open |
| M14 | Type scale and wordmark differed | Centred `metaTune`, compact labels | Centred M3TATUNE wordmark | medium | improved |

> **Deliberate compact refinement:** the META orb and Speed/Amount controls are
> now 10–13 % smaller than the literal reference scale, per the approved
> direction to open negative space. This is a composition decision, not a
> reference mismatch.

## ARTIST (controlling reference: official 620×440 UI crop)

| # | Defect | Reference | Current 1280×720 | Severity | Status |
|---|---|---|---|---|---|
| A1 | Console too tall, keyboard too short | Console ≈51 %, keyboard ≈30 % of height (225 / 130 px in the 440 crop) | Console 390 px (54 %), keyboard 200 px (28 %) | high | improved |
| A2 | Central display too large | ≈30 % of UI width in the crop, ≤82 % of console height | 320 px diameter (r 160), 82 % of console height; note/ticks/arc scale with r; verified 1280×720 and 1024×576 | high | resolved |
| A3 | Primary knobs too small | ≈16 % of UI width | 190 px (15 %) | high | improved |
| A4 | Knob labels in capsules | Plain uppercase label + value | Plain labels in ARTIST; capsules retained in PRO | medium | resolved |
| A5 | Throat readout absent | `THROAT 100` | Throat value painted next to the slider | medium | resolved |
| A6 | Keyboard note names | Plain keys, cyan highlight | Labels hidden in ARTIST; one exact-note target bar | medium | resolved |
| A7 | Top-bar grouping differs | VIEW / INPUT / KEY / SCALE / title / CLASSIC / FORMAT / THROAT / TRANSPOSE / DETUNE / TRACKING / help | INTERFACE / INPUT / KEY / SCALE / mode buttons / CLASSIC / FORMAT / THROAT / TRANSPOSE / REF / TRACKING / BYPASS | medium | improved |
| A8 | Knob arc weight | Thick cyan arc, no halo required | Solid illuminated band, wide ring, contact shadow only; triangular pointer; no glow or specular strip (owner decision) | medium | resolved |
| A9 | Selected-key highlight | Wide cyan bar on one white key | Single exact-note bar; octave-wide duplicates fixed | medium | resolved |
| A10 | Keyboard scrollbar/arrows | Present | Absent | low | open |

## Next priorities

1. META M1 finish: sharpen the halo silhouette and verify motion frames.
2. META M9: Tone Volume (needs a real synth) — currently deferred, not faked.
3. META M13: preset browser (deferred; the flat combo remains).
4. ARTIST A10: keyboard scrollbar/arrows (only if it stays functional).
5. ARTIST A3: primary knob size is 190 px vs ≈205 px reference — a deliberate
   readability trade; do not enlarge without re-checking label fit.

> **Do not reintroduce:** knob outer glow/halo and the inner specular strip were
> removed on purpose. Arcs stay solid with a restrained contact shadow.
