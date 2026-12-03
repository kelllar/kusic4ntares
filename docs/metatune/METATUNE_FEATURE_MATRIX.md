# MetaTune — Feature Matrix

Updated **10 Nov 2026** against the official guide and its GUI screenshots.
The first MetaTune slice (Speed, Amount, signed Sustain, Note Stabilizer, Low
Latency, Orb, META editor) is implemented; deferred rows are marked explicitly.

Two status columns are used, because "verified" and "implemented" answer
different questions:

- **Reference** — `verified` (documented, quoted), `partially verified`
  (implied by a screenshot or a secondary source), `unverified`.
- **Implementation** — `implemented`, `partially implemented`, `not implemented`,
  `blocked` (cannot be done credibly with the current architecture or without
  third-party content).

**Engineering** classifies the work needed in this codebase:
`reuse` (parameter/UI only), `extend engine` (new DSP state in the existing
engine), `new subsystem` (new module), `out of scope` (deliberately not built).

---

## 1. Tuning controls

| Feature | Reference evidence | Reference | Current implementation | Implementation | Engineering | Verification |
|---|---|---|---|---|---|---|
| **Speed, ms** | Guide table: 200→20 natural, 20→0 robotic, 0→−3 harder; set from dial or inner Orb; effective speed shown | verified | `metaSpeed` −3…200 ms (0.1 step) in the META editor; inner Orb and knob both write it | **implemented** | reuse + parameter mapping | Range test; −3 / 0 / 20 / 200 render; Auto Speed survives a Meta round trip (10 Nov) |
| **Negative Speed** | Guide: "even harder … beyond any other plugin"; pair with Note Stabilizer | verified (behaviour), unknown (method) | Negative `metaSpeed` maps to `extreme` hard-lock 1…3 | **implemented** | extend engine (hardness path) | Vibrato 58 ct → ≤ 20 ct; negative value restored after a mode round trip (10 Nov) |
| **Amount** | 0 % none, 80 % tolerance, 100 % full; outer Orb | verified | `metaAmount` 0…100 % drives correction strength; outer Orb and knob both write it | **implemented** | reuse | 0 → output pitch = input; 100 → target; range test |
| **Sustain, signed** | Positive = held notes faster (60→10 ms example); negative = slower (2.0→25.0 ms); gauge around Speed; live effective speed | verified | `metaSustain` −100…+100 multiplies tau by `exp(k·sustain·noteAge)`, k = ln16 (+100 ≈ ×0.0625, −100 ≈ ×16 at full age) | **implemented** | extend engine (signed tau multiplier keyed to note age) | Held-note settle at −100 / 0 / +100: ≈1.45 s / 0.65 s / 0.60 s (one run) |
| **Note Stabilizer** | Off/Short 40/Mid 80/Long 200 ms; ignores shorter notes; +280 ms; disabled in Low Latency | verified | Target gate (candidate must persist) plus a real 280 ms delay buffer; `noteStabilizer` None/40/80/200 | **implemented** | extend engine (note-age gate + latency reporting) | 30 ms note at Speed 5 ms: previous note kept; without NS the short note is targeted; host latency base+13 440 samples |
| **Low Latency** | Toggle; disables Note Stabilizer; no other feature adds latency | verified | `lowLatency` toggle removes the NS delay and NS gate; the separate Pro latency mode still sets the base buffer | **implemented** | reuse (map a META toggle to Live) | Toggle returns host latency to base 560 and bypasses NS |
| **Pitch reference** | A440, cents or Hz, max ±1 semitone; GUI shows both | verified | `referenceHz` 415…466, 0.1 Hz; META shows both the Hz value and its offset in cents | **implemented** | reuse (display) | 432 Hz shows −31.8 ct alongside 432.0 Hz |
| **Latency reporting** | Documented latency behaviour | verified | reported to host per mode | **implemented** | reuse | Host sees the reported value |

## 2. Key, scale and notes

| Feature | Reference evidence | Reference | Current implementation | Implementation | Engineering | Verification |
|---|---|---|---|---|---|---|
| **Scale display menu** | Hover menu: root + scale; can transpose the scale | verified | key/scale combo boxes | **partially implemented** | reuse | Select key and scale; readout matches |
| **Chord selector** | `Note` / `Major` / `Minor`; returns to Note after choosing a key | verified | META Note / Major / Minor pills set `scale` 0/1/2; Major+Hold and Minor+Hold keep the chord while key clicks change the root | **implemented** | reuse (add a mode selector) | Pills switch scale; Hold latch verified by a click assertion |
| **Hold (key audition)** | Two latches beside Major/Minor; click, audition keys, click again to deactivate | verified | Major Hold / Minor Hold latches; while latched, Meta keyboard clicks set the key and keep the scale. Auto-Tune's display HOLD remains separate | **implemented** | reuse (UI latch) | `Major Hold changes the key, not the note mask` |
| **Per-note enable** | Click keys in Note mode | verified | full 12-bit mask + per-octave | **implemented** | reuse | Disable E, sing E → nearest allowed |
| **Chromatic toggle** | Compares the scale with all notes; toggles back | verified | Chromatic is one entry in the scale list (no toggle-back) | **partially implemented** | reuse (remember previous scale) | Toggle and restore |
| **Tone generator** | Click note name = tone; Major/Minor = chord; Tone Volume; needs transport playing in Logic/GarageBand | verified | none | **not implemented** | new subsystem (small synth) | C4 click → 261.6 Hz; chord = 3 tones |
| **Detected Notes** | White lines above keys; shows the **processed output** notes; eye toggle | verified | Input/output note history strip with eye and swap, plus the exact target-note bar on the keyboard | **implemented** | new subsystem (note history + overlay) | Target bar follows the processed note; swap selects input history |
| **HeatMaps** | Input = original average pitch; Output = corrected; precise pitch; eye toggle | verified | Real 64-bin input/output pitch histograms from telemetry, full-width strips, eye and swap controls | **implemented** | new subsystem (histograms in telemetry) | Strips populate from `detectedHz`/`outputHz` vs `targetHz`; swap exchanges them |

## 3. Performance and workflow

| Feature | Reference evidence | Reference | Current implementation | Implementation | Engineering | Verification |
|---|---|---|---|---|---|---|
| **Orb** | Inner = Speed, outer = Amount; drag either | verified | `Orb`: inner Speed, outer Amount; animated fluid core, cached particle halo, violet ring, level response | **implemented** | reuse (UI component) | Drag zones tested; two frames 1.1 s apart |
| **Doubler** | 2 extra voices; Width 0–100; Wet/Dry 0/50/100 = original / equal / new only; Dot control | verified | none (2-voice harmony is a different feature) | **not implemented** | extend engine (stereo voices) | Width 0 mono, 100 hard L/R; mix 0 dry, 100 wet |
| **Groups (4)** | 4 groups + ungrouped; shortcut buttons with count; browser; inheritance rules; automation on any member; same format | verified | key transfer only (file broadcast) | **partially implemented** | new subsystem (settings snapshot transport) | Two instances in group 1 follow one change |
| **Global Bypass** | Power icon | verified | `bypass` parameter | **implemented** | reuse | Bypass → output = input |
| **Automation** | All controls automatable; group members follow any member's automation | verified | APVTS parameters | **implemented** | reuse | Host automation writes and reads |
| **Preset browser** | Hidden by default; folders; factory locked; drag; delete; resize | verified | flat list + favourites, always visible | **partially implemented** | new subsystem (folder-aware store) | Folder save/load, factory lock |
| **Keep My Scale** | Keeps the selected scale when switching presets | verified | none | **not implemented** | reuse (state layer) | Scale survives a preset load |
| **Undo / Redo** | Last 20 actions | verified | 64 steps + ⌘Z | **implemented** (exceeds) | reuse | Undo/redo restores values |
| **A/B snapshots** | Two slots + copy arrow | verified | A/B swap exists; no copy-to-other | **partially implemented** | reuse | Copy A → B |
| **Reset All** | Resets every parameter | verified | implemented | **implemented** | reuse | All defaults restored |
| **Tooltips toggle** | Show/hide tooltips | verified | tooltips always on | **not implemented** | reuse (UI preference) | Toggle hides tooltips |
| **Show/hide browser** | Top-bar toggle | verified | preset combo always visible; no groups browser | **partially implemented** | reuse (UI) | Toggle hides the browser |

## 4. Interaction conventions

| Feature | Reference | Current | Implementation | Engineering |
|---|---|---|---|---|
| Wheel to modify | mouse wheel | `Slider` default | **implemented** | reuse |
| Fine adjust | ⌘ + drag / right-drag | ⌘ + drag on knobs | **implemented** | reuse |
| Reset to default | ⌥ + click / double-click | both on knobs | **implemented** | reuse |
| Edit value | double-click + Enter | number-only editor | **implemented** | reuse |
| Axis lock | ⌥ + drag on the Doubler dot | no dot yet | **not implemented** | reuse (with the Dot) |
| Automation dialog | Ctrl+⌥+⌘+click (AAX/VST3) | host-dependent | **not implemented** | out of scope |

## 5. Formats and compatibility

| Feature | Reference | Current | Implementation | Engineering |
|---|---|---|---|---|
| AU / VST3 | yes | AU, VST3, Standalone | **implemented** | reuse |
| VST2 / AAX | yes | no | **not implemented** | out of scope (no SDK here) |
| macOS 10.15+ | yes | deployment target 11.0 | **implemented** | reuse |
| Intel + Apple Silicon | yes | universal build | **implemented** | reuse |
| iLok activation | Cloud / dongle / machine ID | not used | **not applicable** (deliberate difference) | — |
| Mono and stereo | monophonic source | mono/stereo buses | **implemented** | reuse |

## 6. Summary

| Implementation status | Count |
|---|---|
| Implemented | 26 |
| Partially implemented | 6 |
| Not implemented | 7 |
| Blocked | 0 |
| Not applicable | 1 |
| **Total rows** | **40** |

Reference status: every row is **verified** from the official guide, except the
implementation method of negative Speed (unknown) and the exact factory default
values (unverified — the GUI shows 25.0 / 100 / 0 with no preset loaded, but the
guide does not state them as defaults).

## 7. What must not be faked

Orb, HeatMaps, Detected Notes, Note Stabilizer, Doubler, Groups, tone generator
and the key-audition Hold all change behaviour or display real data. None may
ship as a decorative control. If a feature cannot be completed credibly, it stays
out of the interface and is reported as not implemented.

## 8. Implementability verdict

**Credible with the existing architecture (reuse or extend the engine):**
Speed in ms, negative Speed hardness, Amount, signed Sustain, Note Stabilizer
(with latency reporting), Low Latency mapping, pitch reference cents, Orb,
Doubler, per-note editing, chromatic toggle, key audition Hold, tone generator,
Keep My Scale, tooltips toggle, A/B copy.

**Needs a new subsystem but is feasible:**
HeatMaps and Detected Notes (lock-free history), Groups (settings transport),
preset folders (storage).

**Not credible / out of scope here:**
AAX and VST2 builds (no SDK), iLok, and any claim of MetaTune DSP parity.
