# Auto-Tune Mode — Regression Plan

Phase 1 deliverable. How Phase 2 changes will be proven not to break what works.

## 1. Baseline (measured today, current build)

```
DSP conformance        357 passed, 0 failed
Plug-in self-test       80 passed, 0 failed
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
installed vs build      byte-identical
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
| Pitch accuracy | "corrects to the nearest semitone" ≤ 12 ct at 44.1/48/96 kHz |
| Retune behaviour | settle time at 0 vs 200 ms |
| Per-note bypass | bypassed note left as sung |
| Global bypass | output pitch = input pitch (215 Hz measured) |
| Meta hard lock | vibrato 58 ct → 17 ct |
| Key detection | 24/24 keys at three sample rates |
| Knob wiring | 28 controls → parameters, drag moves the parameter (24 before the MetaTune slice) |
| Dropdowns | selection → parameter and parameter → selection, five menus |
| Layout | no visible control overlaps |
| Numeric editing | editor opens over the number only |
| State | serialise → restore round trip |
| Host | AU + VST3 load, process, editor, state |

## 3. Per-change verification

| Change class | Extra check before merge |
|---|---|
| Parameter default / range | assertion on the new default and step |
| Engine behaviour | new DSP assertion at 44.1, 48, 96 kHz |
| Editor layout | self-test overlap audit + 1× and 2× screenshots |
| Interaction (⌘/⌥ gestures) | self-test simulating the modifier |
| Preset/state | save → load → compare parameter snapshot |
| Packaging | extract ZIP, `codesign --verify`, `strings` check for the new symbol |

## 4. Snapshot and rollback

- Before Phase 2: `backup/autotune-phase2-YYYYMMDD-HHMMSS/` containing `Source/`,
  `Tools/`, `Tests/`, `CMakeLists.txt` and the current AU/VST3.
- Every step builds and tests green before the next begins; a failing step is reverted
  from the snapshot rather than patched forward.

## 5. Packaging regression

After the final step:

1. `./scripts/install.sh`
2. `auval` both plug-ins
3. Rebuild the release ZIP, extract to a clean directory, verify `codesign` on AU, VST3
   and the app
4. Confirm the extracted binary contains the new symbols (e.g. `tuneMode`, any new
   parameter id)
5. Regenerate the three screenshots at 1280×1000
6. Update `RELEASE-CHECKLIST.txt` and `VERSION.txt`

## 6. Honest reporting rules

- A feature counts as done only when a test exercises it in the compiled build.
- Anything not tested is listed as untested, not as working.
- No claim of pixel parity; screenshots are compared visually and described as such.
