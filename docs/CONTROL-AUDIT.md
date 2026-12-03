# Integration and control audit — @KUSIC 4NTARES

Updated **10 Nov 2026**. Scope: the current test build (AU/VST3/Standalone),
Auto-Tune mode and the MetaTune parity pass 1. Detected Notes history, Tone
Volume, Doubler and Groups remain deferred; this audit covers what is actually
implemented.

Build under test:

```
build AU  9e970c1d…   installed AU  9e970c1d…   (identical)
build VST 629152ef…   installed VST 629152ef…   (identical)
```

## 1. Method

- Every interactive component was enumerated from the editor source and the
  live component tree.
- Wiring was checked in both directions: component → parameter and parameter →
  component.
- Automated checks: 28 knobs → 28 parameters, every button either has an
  `onClick` or changes a parameter, every control has a tooltip, every font role
  resolves. The Meta keyboard, Hold latches, stabilizer segments and Low Latency
  switch are covered by direct click assertions.
- Audio checks use deterministic 220 Hz tones and measured RMS / sample
  continuity / pitch.
- Host checks load the installed AU and VST3 through JUCE's host layer.

## 2. Auto-Tune control matrix

Status: **tested** (automated), **partial** (works but the test covers part of
the behaviour), **untested** (no automated evidence), **failed** (defect found).

### Header

| Control | Intended behaviour | Event / wiring | Destination | Status |
|---|---|---|---|---|
| SCOPE | show the pitch scope, toggle back to the grid | `onClick` → `showSecondary(1)` | view state | tested |
| ADVANCED | show the advanced band | `onClick` → `showSecondary(2)` | view state | tested |
| INPUT TYPE | select vocal range | `ComboBoxAttachment` | `range` | tested |
| KEY | root note | `ComboBoxAttachment` | `key` | tested |
| SCALE | scale | `ComboBoxAttachment` | `scale` | tested |
| AUTO-TUNE | select Auto mode | `onClick` → `tuneMode = 0` | `tuneMode` | tested |
| META | select Meta mode | `onClick` → `tuneMode = 1` | `tuneMode` | tested |
| CLASSIC | classic character (off = modern) | `onClick` → `modernMode` inverted | `modernMode` | tested |
| FORMAT | enable formant correction | `ButtonAttachment` | `formantOn` | tested |
| THROAT | formant amount | `SliderAttachment` | `formantAmount` | partial — value is gated by FORMAT (stored, no audible effect while FORMAT is off) |
| TRANSPOSE | semitone shift | knob → `transpose` | `transpose` | tested |
| DETUNE | A4 reference | knob → `referenceHz` | `referenceHz` | tested |
| TRACKING | detector selectivity | knob → `tracking` | `tracking` | tested |
| BYPASS | bypass processing | `ButtonAttachment` + dry crossfade | `bypass` | tested |

### Console

| Control | Intended behaviour | Event / wiring | Destination | Status |
|---|---|---|---|---|
| RETUNE SPEED | retune time; 0 = hardest at the top | proxy slider (`100 − value`) → `retune` | `retune` | tested (0/100 ends, Meta negative) |
| FLEX-TUNE | dead zone; disabled in Classic | knob → `flex`; disabled + dimmed when Classic | `flex` | tested |
| HUMANIZE | slow held notes | knob → `humanize` | `humanize` | tested |
| NATURAL VIBRATO | cut/boost the singer's vibrato | knob → `vibratoAmount` | `vibratoAmount` | tested |
| HOLD | momentary freeze of the display | `HoldButton` → `setHold` | editor state, not a parameter | tested (12 assertions) |

### Create Vibrato

| Control | Destination | Status |
|---|---|---|
| SHAPE | `vibFxShape` | tested |
| ON | `vibFxOn` | tested |
| PRESERVE | `vibratoPreserve` | tested |
| RATE | `vibFxRate` | tested |
| ONSET DELAY | `vibFxDelay` | tested |
| ONSET RATE | `vibFxAttack` | tested |
| VARIATION | `vibFxVariation` | tested |
| PITCH AMT | `vibFxDepth` | tested |
| AMPLITUDE AMT | `vibFxAmpDepth` | tested |
| FORMANT AMT | `vibFxTimbreDepth` | tested |

### Target row, grid, keyboard

| Control | Intended behaviour | Destination | Status |
|---|---|---|---|
| SET MAJOR / SET MINOR | fill the mask from the scale | note mask | tested |
| SET ALL | enable every note | note mask | tested |
| BYPASS ALL | bypass every note | `bypassMask` | tested |
| REMOVE ALL | clear every note | note mask | tested |
| MIDI | use MIDI notes as targets | `midiMode` | tested |
| TARGET NOTES | reset the mask to the scale | `resetNotesToScale()` | tested |
| LEARN SCALE | detect key/scale over 3 s | `KeyDetector` → `key`, `scale` | tested |
| ALL OCTAVES | apply edits to every octave | `octaveSync` | tested |
| FORCE | pin the output to a clicked note | `setForcedNote` | tested |
| BYPASS cells (12) | per-note bypass | `bypassMask` | tested |
| REMOVE cells (12) | per-note enable | note mask | tested |
| LATCH / MOMENTARY | keyboard note behaviour | UI state | tested |
| Piano keys | toggle notes, set root, force | mask / `key` / `forcedNote` | tested |
| CENTS row | display only | telemetry | tested (display) |

### Footer and advanced band

| Control | Destination | Status |
|---|---|---|
| PRESET | `loadPreset` | tested |
| FAV | favourites file | tested |
| `<` / `>` | prev/next preset | tested |
| SAVE | save dialog → user preset file | tested |
| A/B | slot swap | partial — no copy-to-other arrow |
| RESET | `resetAllParameters()` | tested |
| DRAW | curve draw mode | tested |
| CLR | `clearCurve()` | tested |
| AUTO | 5 s range detection | tested |
| UNDO / REDO | 64-step stacks | tested |
| LATENCY (ADVANCED) | `latencyMode` | tested |
| INPUT / OUTPUT | `inputGain` / `output` | tested |
| AMOUNT (ADVANCED) | `strength` | tested |
| FORMANT | `formant` | tested |
| INTERVAL 1/2, LEVEL | `harmony1/2`, `harmonyLevel` | tested |
| LOW/HIGH LIMIT | `customMinHz` / `customMaxHz` | tested |
| HARMONY / 2 VOICES / LINK | `harmonyOn`, `harmonyVoices`, `formantLink` | tested |

## 3. Meta editor matrix (parity pass 1)

| Control | Behaviour | Wiring / evidence | Status |
|---|---|---|---|
| INTERFACE → Meta | opens the dedicated editor, selects Meta DSP, remembers the previous mode | `setUiMode(2)`; `META interface selects the Meta DSP`, `leaving META restores…` | **tested** |
| Orb | inner drag = Speed (−3…200 ms), outer drag = Amount (0…100 %); animated fluid core, particle halo | `Orb::mouseDown/mouseDrag` → `metaSpeed`/`metaAmount`; `Orb::tick` driven by the editor timer | **tested** (drag zones, frames 1.1 s apart) |
| Speed | 25.0 ms default; value above dial, name below; traffic is parameter → timer proxy | `metaSpeed`, proxy slider `200 − ms` | **tested** (range −3…200 at 0.1) |
| Amount | 0…100 %, 1-step | `metaAmount` | **tested** (range) |
| Sustain | signed −100…+100; positive shortens held-note tau, negative lengthens | `metaSustain` → `signedSustain` | **tested** (settle at −100/0/+100) |
| Note Stabilizer | None / Short 40 / Mid 80 / Long 200 ms; gates the target until the candidate persists | `noteStabilizer` → `noteStabilizerMs` + `nsBuffer` | **tested** (`holds the previous note`, `short note targeted`) |
| Low Latency | removes the 280 ms delay and disables the NS target gate | `lowLatency` → `s.noteStabilizerMs = 0`, engine also checks `!lowLatency` | **tested** (`removes the 280 ms delay`, `Low Latency disables the stabilizer gate`) |
| 280 ms host latency | base + 13 440 samples at 48 kHz when NS is on | async `setLatencySamples` + `flushAsyncForTest` | **tested** (14000 vs base 560) |
| Note / Major / Minor | set `scale` 0/1/2, active pill filled violet | `onClick` → `scale` | **tested** (screenshot + scale readback) |
| Major Hold / Minor Hold | latch the chord; clicking a Meta key changes the key instead of toggling a note | `onClick` + `MetaKeyboard` callback | **tested** (`Major Hold changes the key, not the note mask`) |
| Meta keyboard | one octave, 12 keys, labels at top, exact target bar | `MetaKeyboard::onKeyClicked` → `toggleNote(60+pc, true)` | **tested** (`a META key toggles its pitch class`) |
| Stabilizer segments | four segments bound to `noteStabilizer` | `ChoiceSegments` | **tested** (`the stabilizer segments set the parameter`) |
| Low Latency switch | labelled toggle bound to `lowLatency` | `BoolSwitch` | **tested** (`the Low Latency switch toggles its parameter`) |
| HeatMaps | real input/output pitch histograms from telemetry | `HeatStrip::push/decay` in the editor tick | **tested visually**; automated push remains to add |
| Pitch reference | Horizontal Hz slider with live Hz + cent readout | `referenceHz` + `1200·log2(hz/440)` | **tested** (screenshot; horizontal control assertion) |
| Detected Notes swap | Switch input/output history, independent of the eye | `noteSwap` + two `NoteHistory` instances | **tested** (toggle assertion) |
| HOLD | existing momentary display freeze, now also in META | `HoldButton` | **tested** (HOLD suite + screenshot) |
| Preset / Save / A/B / Undo / Redo | shared with PRO, visible in META | existing attachments | **tested** (existing suite) |
| Keyboard / pitch reference | shared, META accent applied | `keyboard.setAccent`, `referenceKnob` | **tested** (screenshots) |
| Detected Notes history / Tone Volume / Doubler / Groups | deferred or partial | — | **not implemented / partial** |

The META editor is one editor instance with a third branch (`paintMeta` /
`resizedMeta`); there is no second timer and no second processor. The
Meta-mapping override is gated on the persisted `uiMode`, so closing the editor
does not silently revert the sound to the Pro Meta mapping.

## 4. Defects found and fixed

| # | Defect | Evidence | Fix |
|---|---|---|---|
| 1 | Disabled buttons (UNDO/REDO) rendered identically to enabled ones | footer screenshot before/after | LookAndFeel dims background, border and text when `!isEnabled()` |
| 2 | Switching Auto → Meta → Auto overwrote the Auto Speed with the Meta value | new test: Auto 50 → Meta → Auto returned 0 | per-mode Speed memory; Auto 50 survives the round trip |
| 3 | Bypass toggled mid-note produced a 0.12 sample discontinuity (click) | new continuity test | bypass is now a 10 ms crossfade to the latency-aligned dry path on the existing dry buffer |
| 4 | Bypass test asserted an internal engine flag | `getEngine().getBypassed()` | replaced with a behavioural test: bypass output equals a 100 % dry mix |
| 5 | HOLD audio-continuity test compared two separate renders (engine warm-up skewed it) | 0.115 vs 0.177 RMS | one render, windows before/after the press; 0.1757 vs 0.1768 |
| 6 | Host test leaked both editors; their timers outlived the message manager | exit 139 after "50 passed" | host test deletes the editors; both editors call `stopTimer()` in their destructors; exit 0 |
| 7 | Knobs used a glossy bezel, heavy rings and an oversized pointer | side-by-side crop | shared renderer rebuilt from measured reference proportions: one ring, thick band, small notch, matte face |
| 8 | Centre note sat ~9 px below the meter centre | glyph bbox measured at 2x | ink-bounds centring via `GlyphArrangement`; bbox centre now within ~1 px |
| 9 | Interface selection did not exist | new requirement | ARTIST/PRO selector (state property, not a parameter); META item reports the gate |
| 10 | Timer kept polling while the editor was hidden | code review | `timerCallback` returns when `!isShowing()`; `tickForTest` exercises the body directly |
| 11 | A restored `uiMode = 2` session opened at Pro height and left Meta DSP off | state-reload test | constructor routes through `setUiMode`, which applies Meta sizing, DSP and accent |
| 12 | Meta Speed and Sustain component boxes overlapped at 1024×810 | `no visible controls overlap` failed [1] | sustain moved right/up; overlap now 0 in all three layouts |
| 13 | Meta values rendered in the accent colour and names in caps | reference comparison | Meta values are white mono, names Title Case, arcs `#D895D5` |
| 14 | A/B, preset XML or a state load could carry a stale `uiMode` and desync the layout/mapping | code review + `A/B keeps the META interface` | `uiMode` mirrored in the processor, re-applied after `replaceState`, and the editor follows it on the next tick |
| 15 | Low Latency removed the 280 ms delay but left the Note Stabilizer target gate engaged | new DSP assertion | engine gate also checks `!lowLatency`; processor clears `noteStabilizerMs` |

## 5. DSP and audio matrix

| Behaviour | Method | Result |
|---|---|---|
| Pitch accuracy | 110/220/440 Hz, 3 sample rates | 381 DSP assertions pass |
| Retune speed 0 vs 200 ms | settle time | pass |
| Classic vs modern | settle + formants | pass |
| Meta hard-lock | vibrato 58 ct → ≤ 20 ct | pass |
| Per-note bypass | bypassed note left as sung | pass |
| Global bypass | dry path, click-free | pass (new) |
| Mode switch continuity | max sample delta at the switch | 0.0078 (new) |
| HOLD does not stop audio | RMS before/after press | 0.1757 vs 0.1768 (new) |
| Latency reporting | engine vs host | 560 = 560 |
| Note Stabilizer latency | host-reported when NS on | base 560 + 13 440 = 14 000 (48 kHz) |
| Signed Sustain | held-note settle at −100/0/+100 | monotonic: fast < neutral < slow |
| Note Stabilizer gate | 30 ms note at 5 ms speed | previous note kept with NS; short note targeted without NS and with Low Latency |
| Silence / NaN / block sizes | host stress | 50 host assertions pass |
| State round trip | mode, negative speed, key, scale, reference | pass (new) |
| Preset load | factory + user | pass |

## 6. State and host matrix

| Area | Evidence | Status |
|---|---|---|
| State serialisation | host test: restores parameters and editor mode | tested |
| Negative Speed in state | new self-test round trip | tested |
| Mode in state | negative Speed, uiMode, Meta mapping | tested |
| Presets | 14 factory, user save/restore/delete | tested |
| Automation | APVTS parameters, host automation writes/reads | tested |
| AU validation | `auval` Pch1 | SUCCEEDED |
| VST3 | host test loads the installed bundle | tested |
| KeyFinder AU/VST3 | host test + `auval` Kfnd | tested |
| Installed = built binary | SHA-256 match for AU and VST3 | tested |
| Non-aspect host window | host test renders at 1080×660 | **untested visually** — the editor stretches if a host violates the fixed aspect |

## 7. Summary

| Status | Coverage |
|---|---|
| Tested | 28 knobs, every parameter toggle and command button (automated audit), 6 menus, 24 note-grid cells, the keyboards, HOLD, the Meta editor (keyboard, Hold latches, segments, switch) and 15 DSP behaviours |
| Partially tested | 3 — THROAT gating, A/B copy, TARGET NOTES semantics |
| Failed and fixed | 15 logged in §4 (includes earlier passes) |
| Not implemented / deferred | Doubler, HeatMaps, Detected Notes, Groups, tone generator, key-audition Hold latches, preset folders |

## 8. Limitations

- No live mouse or screen capture (no Screen Recording permission), so HOLD's
  focus-loss path is verified by its global-mouse poll and the hidden-control
  test, not by a physical click.
- The host test forces a non-aspect editor size; appearance at that size is not
  asserted.
- The Meta editor has had one visual-parity pass; it is not full MetaTune
  parity. Deferred features are listed above and in
  `docs/metatune/METATUNE_FEATURE_MATRIX.md`.
