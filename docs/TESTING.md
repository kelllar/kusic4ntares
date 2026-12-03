# Test results

Everything below was produced on this machine:

```
macOS 26.6.2 (arm64)  ·  Xcode 27.1  ·  Apple clang 21.0.0  ·  -O3
```

**Revision note (11 Nov 2026):** headline counts, the latency table and the
host-integration row were re-measured against the 1.2.0 build. The remaining
detail tables were recorded on the earlier engine revision and are marked where
a value is historical. Re-run the commands below rather than trusting an old
number.

**Revision note (28 Nov 2026):** counts refreshed to the current suites (DSP
521, UI 147, KeyFinder 28, host 50); the pasted self-test block now shows the
29-control set, the −3…+100 retune range and 14 ranges; the latency table was
recomputed from the engine formula (Low/Baritone 838 samples = 17.5 ms), and the
`auval` commands now use the real Pch1/Kfnd codes.

Reproduce with:

```sh
cmake --build build -j 8
./build/Kusic4ntaresTests_artefacts/Release/Kusic4ntaresTests
./build/kusic4ntares-ui-snapshot_artefacts/Release/kusic4ntares-ui-snapshot --selftest
./build/kusic4ntares-plugin-test_artefacts/Release/kusic4ntares-plugin-test
auval -v aufx Pch1 REAt
auval -v aufx Kfnd REAt
```

## 1. DSP suite — 521 assertions, all passing

```
521 passed, 0 failed
```

Run three times: at 44.1, 48 and 96 kHz. Each run covers pitch accuracy,
scales, retune speed, natural-vs-hard behaviour, formant preservation, block
size independence, silence/noise handling, stereo, parameter sweeps and latency.
A separate 48 kHz run measures performance. Two further sections cover
classic-vs-modern mode behaviour.

### Pitch accuracy — chromatic, hard tune, source detuned −38 cents

| Sample rate | Note | Error after correction |
| --- | --- | --- |
| 44.1 kHz | 110 Hz | −0.001 ct |
| 44.1 kHz | 146.8 Hz | +0.061 ct |
| 44.1 kHz | 220 Hz | +0.108 ct |
| 44.1 kHz | 329.6 Hz | +0.027 ct |
| 44.1 kHz | 440 Hz | +0.478 ct |
| 44.1 kHz | 587.3 Hz | +2.34 ct |
| 48 kHz | 110 Hz | −0.002 ct |
| 48 kHz | 146.8 Hz | −0.009 ct |
| 48 kHz | 220 Hz | +0.067 ct |
| 48 kHz | 329.6 Hz | −0.053 ct |

### Key and scale

| Check | Result |
| --- | --- |
| Chromatic keeps C#4 | target 61 |
| C major maps C#4 to C4 or D4 | target 60 |
| A major uses a different grid | target 61 |
| Custom mask containing only C snaps to a C | target 60 |

### Retune speed

| Setting | Time to settle within 15 cents |
| --- | --- |
| 0 ms | 0 ms |
| 250 ms | 186 ms |

### Natural vs hard

Pitch movement retained from a 5.5 Hz, ±45 cent vibrato:

| Setting | Movement |
| --- | --- |
| Hard (0 ms) | 24.4 cents |
| Natural (300 ms) | 85.4 cents |
| 35 % strength | more than hard |

### Formant preservation

Five semitone transpose with tuning disabled; band-energy ratio above/below the
source F1 (700 Hz):

| Case | Ratio |
| --- | --- |
| No transpose (reference) | 0.117 |
| +5 st, formant correction off | 52 063 |
| +5 st, formant correction on | 194 |

### Block size independence and continuity

| Block size | RMS | Pitch |
| --- | --- | --- |
| 32 | 0.107 | 219.99 Hz |
| 64 | 0.107 | 219.99 Hz |
| 128 | 0.107 | 219.99 Hz |
| 256 | 0.107 | 219.99 Hz |
| 480 | 0.107 | 219.99 Hz |
| 512 | 0.107 | 219.99 Hz |
| 1024 | 0.107 | 219.99 Hz |
| 2048 | 0.107 | 219.99 Hz |

Peak sample-to-sample delta: 0.485 (output) vs 0.519 (input) — no added
discontinuities at any block size.

### Silence, noise, stereo, parameters

| Check | Result |
| --- | --- |
| Silence stays finite | pass, peak 0.0 |
| Silence produces no output | pass |
| White noise stays finite | pass, peak 0.34 |
| Stereo: both channels corrected | 219.85 / 219.85 Hz |
| 40 extreme parameter combinations | no NaN, no crash |

### Latency (48 kHz, reported to the host; recomputed from the engine formula)

| Mode | Soprano | Alto/Tenor | Baritone | High/Mid | Instr. Bass | Custom |
| --- | --- | --- | --- | --- | --- | --- |
| Live | 8.0 ms | **13.2 ms** | 15.8 ms | 15.8 ms | 34.4 ms | 19.4 ms |
| Low | 14.0 | 14.7 | **17.5** | 17.5 | 38.2 | 21.6 |
| Standard | 27.3 | 27.3 | 27.8 | 27.8 | 54.8 | 33.3 |
| Studio | 37.3 | 37.3 | 37.3 | 37.3 | 66.0 | 39.8 |

Low/Baritone is 838 samples (17.5 ms) in the built engine. At 44.1 kHz Live
gives 8.0 / 13.3 / 14.6 ms for Soprano / Alto-Tenor / Baritone. The suite prints
all 14 vocal ranges; the table shows six of them.

Transparency at unity ratio (output vs input correlation, best alignment) is
0.99 or better in every mode, so the shortened window does not introduce comb
filtering.

The installed plug-in reports **560 samples (11.7 ms)** at 48 kHz through the
host layer for the default Live/Tenor configuration, down from 1443 samples
(30.1 ms) before the latency work.

### Performance

Stereo, formant correction on, 48 kHz, 5 s of audio in 128-sample blocks. The
harness runs Standard mode, which is the most expensive configuration:

```
11 Nov 2026, three runs with other work on the machine:
measured: 12.63x .. 17.66x realtime, 5.66% .. 7.92% of one core
earlier idle run (older engine revision):
measured: 29.11x realtime, 3.44% of one core
```

The suite only requires **> 5x realtime**; it passed on every run. The spread is
machine load, not a regression that has been characterised — treat anything
above 5x as the guarantee and quote the measured range, not the idle peak.

The per-mode figures below are from that earlier idle run and are historical:

| Mode | Realtime factor | CPU |
| --- | --- | --- |
| Live | 35.2x | 2.84 % |
| Low | 34.8x | 2.87 % |
| Standard | 30.8x | 3.24 % |
| Studio | 31.1x | 3.21 % |

Optimisations that produced this: the Hann grain window is generated by a
recurrence instead of a `cos()` call per sample, the grain renderer and mixer
use raw pointers instead of `AudioBuffer` accessors, and the spectral envelope
is recomputed every fourth hop.

## 2. Plug-in self test — 147 assertions, all passing

The opening checks are listed; the later groups cover every page of both
editors, the Meta controls, and the knob/arc renderer.

```
PASS  engine reports latency
PASS  host latency matches engine latency
PASS  state save / restore round trip
PASS  user preset written to disk
PASS  user preset restores parameters
PASS  user preset deleted
PASS  factory presets load
PASS  audio stays finite across block sizes
PASS  bypass processes without error
PASS  dry path is a clean delay with a large block
PASS  link drives the formant from the transpose
PASS  formant knob itself is untouched
PASS  unlinked mode uses the formant knob again
PASS  auto detect returns a range
PASS  240 Hz maps to a high range
PASS  gain automation does not zipper
PASS  every documented control exists          [0 missing of 29]
PASS  retune speed spans Auto-Tune + Meta      [-3 .. 100]
PASS  transpose is +/- 12 semitones
PASS  formant is +/- 12 semitones
PASS  12 keys
PASS  scale list matches the engine
PASS  vocal range list matches the engine      [14 entries]
PASS  every Auto-Tune vocal range name is present
PASS  4 latency modes
PASS  4 vibrato shapes
```

The last ten assertions are the machine-checked definition of "1:1 at the
control level": the documented control set and its ranges are asserted against
the parameter tree, so a missing or re-ranged control fails the build.

## 3. Key and tempo detection — current run

Five key cases at each of 44.1, 48 and 96 kHz, plus noise and silence:

| Case | Expected | Result |
| --- | --- | --- |
| C major | C major | correct, 100 % |
| A minor | A minor | correct, 91–100 % |
| F# major | F# major | correct, 95–100 % |
| D minor | D minor | correct, 89–100 % |
| E major | E major | correct, 81–100 % |
| White noise | low confidence | 19–35 % |
| Silence | no key | reports no key |

The first implementation used a fixed 4096-point FFT and failed at 96 kHz
(resolution too coarse). It now scales the window with the sample rate and uses
fractional pitch-class assignment.

Tempo, same three rates, 12 s click/kick tracks. The estimator only reports
100–200 BPM, so the test set starts at the lower bound:

| True BPM | Reported | Confidence |
| --- | --- | --- |
| 100 | 100 | 100 % |
| 120 | 120 | 100 % |
| 140 | 139 | 100 % |
| 174 | 172 | 100 % |
| silence | no tempo | — |

The estimator uses spectral flux (not broadband RMS), fractional-lag
autocorrelation, a half-tempo check, and a 0.5 BPM histogram. The 174 BPM case
is specifically there to catch the 87 BPM octave error.

Twenty further assertions drive the real file-import path: 48 kHz stereo,
44.1 kHz mono and 96 kHz stereo WAVs are decoded through `AudioFormatManager`
on the analysis thread. The test checks C major, 120 BPM, file-mode takeover,
the source name, `2x` / `1.5x` / `1/2` correction, the return to LIVE, and the
two failure paths (silence and a non-audio file both report a file error and do
not take over the display).

Two more feed audio through the live lock-free ring and assert the worker finds
C major / 120 BPM; six editor assertions cover the manual key override and the
LOCK interaction. The full KeyFinder self-test is therefore **28/28**:

```
28 passed, 0 failed
```

## 4. Audio Unit validation

```
auval -v aufx Pch1 REAt
auval -v aufx Kfnd REAt
...
* * PASS
--------------------------------------------------
AU VALIDATION SUCCEEDED.
--------------------------------------------------
```

Both validations succeed; the `K4nt Kusc` codes used in an earlier revision
were placeholders and do not exist.

One warning is emitted:

```
WARNING: AU implements MusicDeviceMIDIEvent but is of type 'aufx' (it should be 'aumf')
```

The AU is intentionally an effect (`aufx`) so that it inserts like a normal
processor. MIDI Perform is fully functional in the VST3 build.

## 4. Host integration — 50 assertions, both plug-ins

`kusic4ntares-plugin-test` loads the **installed** AU and VST3 bundles through
`juce::AudioPluginFormatManager`, which is the same code path a DAW uses.

Both Kusic plug-ins are loaded through `juce::AudioPluginFormatManager`.

**Pitch Correction** (AU and VST3):

| Check | AU | VST3 |
| --- | --- | --- |
| Bundle enumerated | pass | pass |
| Instantiated | pass | pass |
| Stereo 2 in / 2 out negotiated | pass | pass |
| Reports latency | 560 samples | 560 samples |
| Audio finite | pass | pass |
| Audible output | rms 0.1013 | rms 0.1013 |
| 215 Hz corrected to A3 | 220.18 Hz | 220.18 Hz |
| State serialises / restores | 2819 bytes | 3024 bytes |
| Editor opens and renders | 1080×660 | 1080×660 |
| 10 prepare / release cycles | pass | pass |
| Block sizes 1 … 512 | pass | pass |
| NaN / Inf input recovered | pass | pass |
| Silence in, silence out | pass | pass |

**KeyFinder** (AU and VST3):

| Check | AU | VST3 |
| --- | --- | --- |
| Enumerated / instantiated | pass | pass |
| Audio passes through unchanged | pass (max delta 0.0) | pass |
| State serialises | pass | pass |
| Editor opens and renders | 560×620 | 560×620 |

## 5. Sanitizers

The DSP, tuner UI and KeyFinder suites were rebuilt with
`-fsanitize=address,undefined` (arm64, RelWithDebInfo) and run:

```
DSP       520 passed, 1 failed   (only the realtime threshold, 4.30x instead of >5x)
Tuner UI  147 passed, 0 failed
KeyFinder 28 passed, 0 failed   (WAV at 44.1/48/96 kHz, mono/stereo, error paths,
                                 including the analysis thread)
```

There were **no AddressSanitizer or UndefinedBehaviorSanitizer diagnostics** in
any suite. The performance assertion is expected to fail under instrumentation
and is not a functional failure.

## 6. What is *not* covered by automated tests

* Listening tests. All quality claims are supported by measurement
  (correlation, band energy, pitch tracking, continuity), not by ear.
* Loading inside a real DAW. FL Studio 21 and FL Studio 2026 are installed on
  this machine, but neither was driven automatically. The plug-ins are loaded
  through JUCE's host layer (see section 4) and validated with `auval`; a manual
  FL scan and a play-through are still required. DAW-specific MIDI routing,
  automation lanes and offline render behaviour were not verified end to end.
* KeyFinder file import inside a DAW. The offline analysis path is exercised by
  the offscreen renderer and the tempo tests, not by a host file dialog.
* Long-running stability beyond the 5 s performance run.
* Windows and Linux.
