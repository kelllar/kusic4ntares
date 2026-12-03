# MetaTune Mode — Implementation Plan

**First slice executed (10 Nov 2026):** Steps 1–3 (parameter layer, DSP, META
editor) and the Step 6 checks for that scope. Steps 4 (Groups) and 5 (presets /
workflow) remain gated; the rest of Step 3 (HeatMaps, Detected Notes, Doubler,
tone generator, chord latches) is deferred. Updated **10 Nov 2026** against the
current build.

## 0. Audit of the production project (read-only)

| Area | State |
|---|---|
| Language / framework | C++17, JUCE 8.0.10, CMake; AU + VST3 + Standalone |
| Parameters | 45 `AudioParameterFloat/Bool/Choice` in an APVTS, all saved/automated |
| DSP | YIN detector, TD-PSOLA shifter, cepstral formant corrector, Krumhansl-Kessler key detector, harmony, vibrato FX |
| Buses | mono or stereo in/out |
| Modes | `tuneMode` Auto-Tune / Meta; the META editor (`uiMode = 2`) drives the Meta mapping |
| Speed | `retune` 0…100 units (Auto); `metaSpeed` −3…200 ms (META); negative → `extreme` 1…3 |
| Amount | `strength` 0…100 % (Auto); `metaAmount` 0…100 % (META) |
| Sustain | `humanize` positive-only (Auto); `metaSustain` −100…+100 signed (META), `tau *= exp(ln16·sustain·age)` |
| Note age | already computed in the engine (used by `humanize`) |
| Reference tuning | `referenceHz` 415…466, 0.1 Hz |
| Latency | 4 modes (Live/Low/Standard/Studio), reported to the host |
| Telemetry | double-buffered `EngineTelemetry` (lock-free) |
| Key / scale / notes | full mask, per-note bypass, forced note, octave sync |
| Undo / A/B / reset / presets | 64 undo steps, A/B swap, reset, flat preset list + favourites |
| Key transfer | file broadcast between instances (`KeyTransfer.h`) |
| Tests | **381 DSP, 144 self-test, 50 host, auval both** (10 Nov 2026) |

**Missing for MetaTune:** HeatMaps, Detected Notes, Doubler, Groups settings
sync, tone generator, key audition Hold, Keep My Scale, preset folders, A/B
copy, tooltips toggle. The META editor, Orb, signed Sustain and Note Stabilizer
now exist as the first slice.

## 1. Step 1 — parameter layer (no UI)

Append only; never reorder existing parameters.

| Parameter | Type | Range / step | Notes |
|---|---|---|---|
| `metaSpeed` | float | −3…200, 0.1 | META Speed; separate from `retune` |
| `metaAmount` | float | 0…100, 1 | META Amount; mapped to `strength` |
| `metaSustain` | float | −100…100, 1 | signed |
| `noteStabilizer` | choice | None / Short 40 / Mid 80 / Long 200 | |
| `doublerWidth` | float | 0…100, 1 | |
| `doublerMix` | float | 0…100, 1 | 0 = dry only, 50 = equal, 100 = wet only |
| `toneVolume` | float | 0…100, 1 | |
| `lowLatency` | bool | META toggle | forces Live and disables NS |

UI preferences (not automatable, stored as state properties): `keepMyScale`,
`showHeatmaps`, `showDetectedNotes`, `showTooltips`, `showBrowser`.

Mapping in the processor:
- `metaSpeed ≥ 0` → `retuneMs = metaSpeed`, `extreme = 0`.
- `metaSpeed < 0` → `retuneMs = 0`, `extreme = clamp(−speed, 1, 3)`.

**Implemented status:** all five first-slice parameters plus cached pointers and
the Meta override block in `buildSettingsFromParameters` are in the build.

## 2. Step 2 — DSP

### 2.1 Signed Sustain
Reuse the engine's existing note-age factor. Replace the positive-only
multiplier with:

```
tau *= exp(-k * sustain * age)      // sustain −1…+1, age 0…1
k = ln(16)                           // +100 → ×0.0625, −100 → ×16 at full age
```

Positive sustain shortens the time constant on held notes (faster); negative
lengthens it (slower). The curve is original, not MetaTune's (unpublished); the
documented direction and the live gauge are what we match.

### 2.2 Note Stabilizer
- Track the candidate target and how long it has been stable.
- Until it has lasted ≥ 40/80/200 ms, keep the previous target.
- Adds a real **280 ms delay** on the wet path and reports it to the host; the
  delay is only active when NS is on and Low Latency is off.
- Forced off in Low Latency.

This is the highest-risk item: reporting latency without delaying the audio
would desynchronise host compensation.

### 2.3 Doubler
Two extra voices from the corrected signal: short delay taps (e.g. 11 ms and
17 ms) panned left/right. Width maps the pan (0 = mono, 100 = hard L/R); Mix is
a three-voice balance (0 = dry, 50 = equal, 100 = wet only). No extra pitch
shifter, so the cost stays low.

### 2.4 HeatMaps and Detected Notes
- Separate double-buffered snapshot (not the telemetry struct) with two 120-bin
  pitch histograms (input, output) and a 12-bit output-note history, decayed.
- Updated once per block; no allocation in `processBlock`.

### 2.5 Tone generator
Small sine synth in the processor, triggered from the editor through a lock-free
queue; mixed into the output at Tone Volume and **not** fed through the tuner.
Note: in Logic/GarageBand the transport must be playing for it to be heard,
as in the reference.

## 3. Step 3 — META editor

**Implemented (first slice):** a third branch inside the one editor
(`uiMode = 2`, `paintMeta` / `resizedMeta`), sharing the keyboard, presets and
HOLD components. Orb (inner Speed / outer Amount, static texture), Speed /
Amount / Sustain knobs, Note / Major / Minor pills, Stabilizer combo, Low
Latency, M3TATUNE lockup and the measured layout.

**Deferred:** Doubler dot, HeatMap strips, Detected Notes overlay + eye toggles,
tone row, key-audition Hold latches, group rail, preset browser. See
`METATUNE_UI_SPEC.md` §9.

## 4. Step 4 — Groups (deferred; gate closed)

- Extend `KeyTransfer` with a `settings` message carrying a serialized parameter
  snapshot and a group id.
- 4 groups + ungrouped; shortcut buttons with counts; join rules (empty group
  publishes, non-empty group applies, ungroup detaches).
- Same plug-in format required; transport stays machine-wide (documented
  limitation, same as key transfer).

## 5. Step 5 — presets and workflow (deferred; gate closed)

- Folder-aware preset store: factory (read-only) + user, folders, drag, delete.
- `Keep My Scale`: re-apply the current key/scale after loading a preset.
- A/B copy-to-other arrow.
- Tooltips toggle, show/hide preset browser.
- Preserve the existing flat list and favourites as a migration path.

## 6. Step 6 — verification

**Done for the first slice (10 Nov 2026):**

- DSP 381/381, self-test 144/144, host 50/50, `auval` Pch1 and Kfnd succeed.
- Speed range −3…200 at 0.1; signed sustain settles at −100/0/+100 with the
  expected ordering; NS gate keeps the previous note and the 280 ms delay is
  reported (base 560 + 13 440 samples at 48 kHz); Low Latency removes it.
- Orb writes Speed/Amount; mode switch preserves state and the key; saved META
  state reopens at Meta height with Meta DSP on; zero overlaps in all layouts.
- Screenshots: `docs/ui-meta-20261110.png`, `ui-meta-small-20261110.png`,
  `ui-meta-hold-20261110.png`; install = build hashes verified.

**Not yet possible:** doubler width/mix, heatmap bins, Hold latches, eyes,
Keep My Scale (features deferred).

## 7. Risks

| Risk | Mitigation |
|---|---|
| Note Stabilizer latency desync | implement a real 280 ms delay, report it, test with the host; disable in Live |
| Two editors diverge | share keyboard/grid/footer; one theme and one type scale |
| Parameter growth breaks saved state | append only; version-tolerant restore |
| Groups transport is machine-wide | already documented; keep the ack mechanism |
| Tone generator leaks into the processed signal | mix after the tuner, before the output gain |
| Orb feels gimmicky | it edits the same parameters as the knobs; both stay visible |

## 8. Non-goals

- No MetaTune audio parity; its DSP is unpublished.
- No Slate artwork, logo or `metaTune` wordmark.
- No new plug-in binary: META lives in the existing AU/VST3.
- No AAX/VST2 builds, no iLok.

## 9. Phase gate

**Opened 10 Nov 2026 for the first slice only** (Steps 1–3 core + Step 6 checks).
Steps 4–5 and the deferred Step 3 features are **not approved**; Groups will not
start until transport, lifecycle and tests are specified. See
`docs/PHASE-STATUS.md` for the recorded decision.
