# MetaTune — Regression Plan

How Phase 4 will be proven not to break the shipping Auto-Tune mode, and how
each MetaTune feature will be accepted. The first-slice checks (Steps 1–3 core,
Step 6 for that scope) have been run; the remaining steps are pending.

## 1. Baseline (measured 10 Nov 2026, current test build)

```
DSP conformance        381 passed, 0 failed
Plug-in self-test      144 passed, 0 failed
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
installed bundles       4
```

Commands:

```sh
cd kusic4ntares
./build/Kusic4ntaresTests_artefacts/Release/Kusic4ntaresTests
./build/kusic4ntares-ui-snapshot_artefacts/Release/kusic4ntares-ui-snapshot --selftest
./build/kusic4ntares-plugin-test_artefacts/Release/kusic4ntares-plugin-test
./scripts/install.sh && auval -v aufx Pch1 REAt && auval -v aufx Kfnd REAt
```

## 2. What must not regress

| Area | Guard |
|---|---|
| Auto-Tune pitch accuracy | worst error ≤ 15 ct at 44.1/48/96 kHz |
| Auto-Tune retune | settle 0 ms vs 200 ms |
| Classic mode | Flex-Tune ignored in Classic |
| Auto-Tune HOLD | momentary display freeze; 10 assertions |
| Mode switch | per-mode Speed preserved; shared key unchanged |
| Bypass | click-free crossfade to the dry path |
| Per-note bypass | bypassed note left as sung |
| Global bypass | output pitch = input pitch |
| Key detection | 24/24 keys at three rates |
| Knob wiring | 28 controls → parameters (27 rotary + Meta pitch slider; 24 before the Meta slice) |
| Buttons | every button wired to an action or parameter |
| Tooltips | every control has one |
| Fonts | every role resolves to an installed style |
| Layout | 0 overlapping controls |
| Numeric editing | editor covers the number only |
| State | save → load round trip |
| Host | AU + VST3 load, process, editor, state |
| Presets | existing flat presets and favourites still load |

## 3. Per-step checks

| Step | Extra check before moving on |
|---|---|
| 1. Parameters | **done** — append-only; old projects restore; new defaults read correctly |
| 2. Sustain | **done** — held-note settle at −100 / 0 / +100 |
| 2. Note Stabilizer | **done** — 30 ms vs 100 ms notes; reported latency = previous + 280 ms; gate and delay off in Low Latency |
| 2. Doubler | width 0 = mono, 100 = hard L/R; mix 0 = dry, 50 = equal, 100 = wet only |
| 2. HeatMaps | input bin off-centre on a detuned note, output bin centred |
| 2. Tone generator | C4 click → 261.6 Hz; chord = 3 partials; not tuned by the engine |
| 3. META editor | **done for the slice** — mode switch preserves values and the key; META opens at its own height; deferred controls absent |
| 4. Groups | two instances in group 1 follow one change; ungroup detaches |
| 5. Presets | folder save/load; factory lock; Keep My Scale keeps the scale |
| 6. Packaging | extract ZIP, codesign, binary hash matches the build |

## 4. MetaTune acceptance tests (one assertion per feature)

- **Speed** sweep: settle time decreases monotonically from 200 → 0; at −1 the
  hard-lock path is active and vibrato is flattened (≤ 20 ct from 58 ct).
- **Sustain +**: a held note reaches the target faster than at 0.
- **Sustain −**: a held note reaches the target slower than at 0.
- **Note Stabilizer**: a 30 ms note is not retuned at Short; a 100 ms note is.
- **Latency**: host-reported latency increases by 280 ms when NS is on.
- **Low Latency**: toggling it disables the NS gate and removes the 280 ms delay; the base latency mode is unchanged.
- **Doubler**: L/R energy at width 100 vs width 0; mix 0 is bit-identical dry.
- **HeatMaps**: histogram bins track a known detune.
- **Detected Notes**: three sung notes produce three indicators.
- **Orb**: inner drag moves Speed, outer drag moves Amount (⌥ axis lock is deferred).
- **Hold**: latches, key clicks change the key live, second click releases.
- **Tone generator**: output contains the requested frequency at Tone Volume.
- **Groups**: settings snapshot applies to a second instance.
- **Keep My Scale**: scale survives a preset load.
- **Mode switch**: Auto-Tune settings unchanged after a META round trip.

## 5. Latency and state risks

- Note Stabilizer must delay the audio by 280 ms, not just report it. Test with
  a host that compensates latency and with one that does not.
- Loading a preset must not change latency (reference behaviour). If the preset
  contains NS, the host may need a re-prepare; document and test.
- New parameters must be appended; old sessions must restore without resetting
  existing values.

## 6. Packaging regression

After the final step:

1. `./scripts/install.sh`, then `auval` both plug-ins.
2. Rebuild the test ZIP, extract to a clean directory, verify `codesign` on AU,
   VST3 and the app.
3. Confirm the extracted binary contains a new MetaTune symbol.
4. Regenerate screenshots at 1280×1060 and 2×.
5. Update `docs/PARITY.md` and `docs/PHASE-STATUS.md`.

## 7. Honest reporting

- A feature counts as done only when a compiled-build test exercises it.
- Anything not tested is reported as untested, not as working.
- No claim of MetaTune audio parity; the DSP is unpublished.
