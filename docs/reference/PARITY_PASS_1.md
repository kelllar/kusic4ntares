# Visual parity — pass 1 report

Date: **10 Nov 2026**. Scope: ARTIST and META. PRO was retained and checked for
regressions. This is not a finalization or release instruction.

## References used

- ARTIST: official Auto-Tune Artist hero image (Antares blog, downloaded
  10 Nov 2026) and its 620×440 UI crop.
- PRO: `docs/reference/autotune-pro-2020.jpg` (existing project reference).
- META: `docs/reference/metatune-gui-1700x1344.png` (official GUI capture).
- Inventory: `docs/reference/REFERENCE_INVENTORY.md`.
- Ranked defect list: `docs/reference/VISUAL_PARITY_DEFECT_LEDGER.md`.

## Largest before/after differences

### META

| Before | After |
|---|---|
| Static purple sphere | Animated irregular fluid core, cached particle halo, violet ring, level response |
| Values above/below the dials | Value and name inside a dark Meta dial with tick ring and segmented pink arc |
| Dense 78-key keyboard | One-octave 12-key violet keyboard with top labels and exact-note target bar |
| Left-aligned lockup, crowded header | Compact left mark, centred M3TATUNE, transport at the right |
| Note / Major / Minor + separate HOLD | Note / Major+Hold / Minor+Hold with working key latches |
| Stabilizer combo, Low Latency text button | Four-segment Stabilizer and a labelled Low Latency switch |
| No lower data | Full-width real HeatMap histograms and a fading Detected Notes history strip |
| Bypass only at top, Hz-only reference | Global Bypass and Pitch Reference with Hz + cents in the right column |

### ARTIST

| Before | After |
|---|---|
| Tall console, shallow keyboard | Console 390 px, keyboard 200 px at 1280×720 |
| Small central meter | Meter radius 180 |
| Small primary knobs | 190 px knobs |
| Capsule labels | Plain reference-style labels |
| No throat readout | `THROAT 100` readout |
| Note names on every key | Clean keys; one exact-note target bar |

## Resolved

- META inside-face knobs and segmented arcs (M2, M3).
- META one-octave keyboard (M4).
- HeatMap and Detected Notes eye toggles, HeatMap input/output swap, live sustain gauge on Speed.
- Hold pairs, Stabilizer segments, Low Latency switch (M6–M8).
- ARTIST plain labels, throat readout, keyboard labels, single target bar
  (A4–A6, A9).

## Improved but not exact

- Orb motion (M1): fluid and audio-responsive, but the exact motion is
  undocumented; the halo and core are approximations.
- META header (M5) and type (M14): structure matches, icon-level details and
  the preset browser do not.
- HeatMaps / Detected Notes (M9, M10): real data and eye toggles, but the
  reference swap control and Tone Volume are absent.
- ARTIST proportions (A1–A3) and top bar (A7): closer, still not
  pixel-identical. The knob renderer (A8) was rebuilt from the high-resolution
  reference crop and is now proportionally matched.
- ARTIST scrollbar (A10) is still absent.

## Blocked / deferred

- Group rail and machine-wide Groups remain blocked until the transport,
  lifecycle and tests are specified.
- Tone Volume / tone generator needs a real synth and transport-aware test.
- Doubler, tone generator, preset browser/folders, Keep My Scale, tooltip toggle.

## Evidence

```
DSP conformance        381 passed, 0 failed
Plug-in self-test      144 passed, 0 failed
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
installed = built       AU 9e970c1d…, VST3 629152ef…
```

Screenshots:

- `docs/ui-meta-20261110.png` — META 1280×1012, 1.2 s after open
- `docs/ui-meta-small-20261110.png` — 1024×810
- `docs/ui-meta-hold-20261110.png` — Major Hold latched
- `docs/ui-meta-orb-frame-a-20261110.png` / `…-b-…` — 1.1 s apart
- `docs/ui-artist-20261110.png` — ARTIST 1280×720
- `docs/ui-artist-small-20261110.png` — 1024×576
- `docs/ui-pro-20261110.png` — PRO regression check

## Next highest-priority work

1. Finish Orb halo/core fidelity and capture a longer motion sequence.
2. Finish HeatMaps/Detected Notes eye/swap and implement a real Tone Volume
   generator.
3. Add the live speed/sustain gauge on the Speed dial.
4. ARTIST header alignment, knob dot/glow, keyboard scrollbar.
5. Preset browser and remaining workflow features.
