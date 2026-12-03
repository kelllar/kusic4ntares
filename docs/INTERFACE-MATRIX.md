# Interface matrix — ARTIST / PRO / META

Updated **10 Nov 2026**. The plugin now has three selectable layouts; META has
completed its first visual-parity pass. Status vocabulary: `implemented`, `partially
implemented`, `blocked`, `not implemented`.

## 1. Experiences

| Experience | Status | What exists |
|---|---|---|
| **ARTIST** | **implemented** | 1280×720 compact layout: header (interface selector, input type, key, scale, Auto-Tune/Meta DSP mode, Classic/Format, Throat, Transpose, Detune, Tracking, Bypass), large central meter, two knobs per side (Retune, Flex, Humanize, Vibrato), HOLD, full-width keyboard, Latch/Momentary, status line |
| **PRO** | **implemented (preserved)** | Existing 1280×1060 console: Create Vibrato, target row, note grid, footer/presets/undo, secondary band |
| **META interface** | **implemented (compact pass)** | Dedicated 1280×1012 MetaTune editor: centred wordmark, animated compact Orb, inside-face Meta knobs, one-octave keyboard, Note / Major+Hold / Minor+Hold, segmented Stabilizer, Low Latency switch, real HeatMaps with eye + swap, input/output Detected Notes with eye + swap, horizontal pitch-reference slider with Hz + cent readouts, bypass. Groups, Tone Volume, Doubler and preset browser remain deferred |
| **META DSP mode** | **implemented** | Meta Speed / Amount / signed Sustain / Note Stabilizer mapping; the META editor drives it and remembers the previous tuning mode |

Selecting META enables its DSP mapping and stores `uiMode = 2` in the state; the
processor derives the Meta mapping from that persisted value, so closing the
editor does not change the sound. Leaving META restores the previous Auto/Meta
DSP mode.

## 2. Feature placement

| Feature | ARTIST | PRO | Evidence |
|---|---|---|---|
| Retune, Flex, Humanize, Natural Vibrato | yes | yes | same components / attachments |
| Key, scale, input type, transpose, detune, tracking | header | header | same positions in both layouts |
| Classic / Format / Throat | header | header | same |
| DSP mode Auto-Tune / Meta | header | header | `tuneMode` unchanged |
| HOLD (display freeze) | meter | meter | `HoldButton`, 12 assertions |
| Keyboard, Latch/Momentary | yes | yes | `NoteKeyboard` |
| Create Vibrato FX | — | yes | hidden in ARTIST |
| Target row, note grid, keyboard edit | — | yes | hidden in ARTIST |
| Presets, undo/redo, A/B, draw curve | — | yes | hidden in ARTIST |
| Secondary band (I/O, harmony, limits, latency) | — | yes | hidden in ARTIST |
| Orb, signed Sustain, Stabilizer, Low Latency, Meta keyboard | — | — | META editor (parity pass 1) |
| Real HeatMaps, Hold latches, Stabilizer segments | — | — | META editor (parity pass 1) |
| Doubler, Groups, tone generator/Tone Volume, preset browser | — | — | deferred |

ARTIST is deliberately compact: features that do not fit remain reachable by
switching to PRO from the interface selector. Nothing was removed.

## 3. State and switching

- One editor instance; the layout branches on `uiMode`. No second editor, no
  second timer, no extra parameter ownership.
- `uiMode` is stored as an `APVTS` state property (`uiMode`), not a parameter;
  it is not automated.
- Switching calls `setUiMode`, which changes resize limits/aspect, shows/hides
  components and repaints. Switching to META also sets the Meta DSP mapping and
  forces `tuneMode = Meta`; leaving META restores the previously selected tuning
  mode. ARTIST ↔ PRO does not touch parameters or the audio engine.
- The Meta mapping is derived from persisted `uiMode` on state load, so an
  editor close (which clears the transient editing flag) does not revert the
  sound to the Pro Meta mapping.
- The processor mirrors `uiMode`; A/B, preset XML and full state loads cannot
  leave the editor and the DSP mapping on different modes.
- The self-test proves: PRO default, ARTIST aspect 1280×720, PRO aspect
  1280×1060, META height ≥810 and 1024×810 minimum, parameters preserved across
  all switches, Meta DSP selected/restored, and no overlapping controls in any
  of the three layouts.
- The editor timer (15 Hz ARTIST/PRO, 30 Hz META) returns immediately when the
  editor is not showing, so a hidden editor does no polling or repainting.

## 4. Performance evidence

| Measure | Result |
|---|---|
| Full offscreen frame, PRO 1280×1060 | ≈140 ms (software full-window redraw) |
| Full offscreen frame, ARTIST 1280×720 | ≈82 ms |
| Full offscreen frame, META 1280×1012 | ≈52 ms |
| Standalone steady state (silence, editor open) | ≈1.5 % CPU, 121 MB |
| Timer when hidden | returns before any work |
| META visible timer | 30 Hz, one timer; Orb and strips repaint only |

The offscreen numbers are worst-case full-window rasterisation, not host
incremental repaint. No DAW host is available here, so the standalone figure is
the closest in-app measurement.
