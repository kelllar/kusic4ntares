# DSP design and measurements

This is an original implementation. No Antares source code, binaries or assets
are used; the controls and behaviour are matched from the documented reference,
and every quality claim below is measured on this engine.

The engine is plain C++17 with no third-party dependency, so the same code runs
inside the plug-in and inside the offline test harness. Everything is
preallocated in `prepare()`; `process()` performs no allocation, no locking, no
file access and no UI work.

```
            ┌──────────────────────────────────────────────────────────┐
 audio in → │ 1. YIN pitch detector (per hop, FFT accelerated)         │
            │    f0 + aperiodicity + cepstral spectral envelope        │
            ├──────────────────────────────────────────────────────────┤
            │ 2. Musical mapping                                       │
            │    key/scale mask → nearest allowed note                 │
            │    flex-tune dead zone → strength blend                  │
            │    vibrato extraction / preservation                     │
            │    retune-speed smoothing (humanize scales it)           │
            ├──────────────────────────────────────────────────────────┤
            │ 3. TD-PSOLA pitch shifter (per channel, shared marks)    │
            ├──────────────────────────────────────────────────────────┤
            │ 4. Spectral envelope correction (formant preservation)   │
            └──────────────────────────────────────────────────────────┘
 audio out ←
```

## 1. Pitch detection — YIN

`Source/dsp/PitchDetector.cpp`

The difference function is evaluated through an FFT cross-correlation:

```
d(τ) = Σ (x[j] − x[j+τ])²  =  e₀ + e₁(τ) − 2·r(τ)
```

where `r(τ)` is obtained from `IFFT(conj(FFT(a)) · FFT(b))`. Because `a` is
zero-padded to the analysis length and only lags up to `N − W` are read, the
circular correlation is exact for every lag that matters — no wrap-around
contamination.

Then the cumulative-mean-normalised difference, the first dip below the
absolute threshold, a parabolic interpolation of the dip, and a half-period
octave sanity check. The threshold is the **Pitch Tracking** control
(0.08 … 0.43), matching the documented “choosier / more tolerant” behaviour.

Frame length is `2 · fs / minF0` rounded up to a power of two, so the detector
always sees at least two periods of the lowest note in the selected vocal range.

A **cepstrally liftered** log spectral envelope is produced from the same frame
(every 4th analysis, ~1.2 ms quefrency lifter). This is the input to the formant
stage and costs no extra FFT at control rate.

## 2. Musical mapping

`Source/dsp/TuningEngine.cpp`, `Source/dsp/ScaleTable.cpp`

* Pitch is converted to a fractional MIDI note; a 3-tap median and an octave
  guard (a jump of more than 6 semitones is re-octaved only if the candidate
  lands within 2 semitones of the previous note) stabilise the tracker.
* The target is the nearest note allowed by the 12-bit scale mask, with an
  optional per-pitch-class bypass mask from the on-screen keyboard.
* **Flex Tune** is a dead zone: the output is pulled to `target ± deadzone`
  instead of the exact centre, so movement inside the zone survives.
* **Correction strength** blends between the raw and corrected pitch.
* **Preserve Vibrato** subtracts a 2.6 Hz high-pass of the pitch from the
  correction input, so the correction tracks the vibrato *centre*; the removed
  movement is added back at the output, scaled by **Cut / Boost**.
* **Retune Speed** is a one-pole time constant on the correction in cents:
  `α = 1 − exp(−dt/τ)`, with `τ = 0` giving `α = 1` (instant, hard tune).
* **Humanize** multiplies `τ` by up to 4× as the note sustains, so attacks stay
  tight and long notes breathe.
* **Vibrato FX** adds a synthesised LFO with delay/attack envelope and
  sine/square/saw/triangle shapes.

## 3. Pitch shifting — TD-PSOLA

`Source/dsp/Psola.cpp`

Grains are Hann windows of two periods. Analysis marks live on a grid of source
periods; grains are emitted at the *target* period. The ratio between the two
grids is the pitch ratio, and skipping or repeating a whole period keeps the
grids aligned without changing duration.

Two details matter for quality:

1. **Fractional grain placement.** Grains are written at a fractional output
   position and distributed over two neighbouring samples. Rounding the centre
   while keeping the source position fractional gives every grain a different
   sub-sample shift and the overlap-add comb-filters the high end. With
   fractional placement a ratio of exactly 1 measures **0.993 correlation**
   against the delayed input on a wideband vowel.
2. **Window reservation.** A grain scheduled later may use a longer window (the
   window follows the smoothed period). The emitter reserves for the largest
   window the scheduler can produce from the current *and target* control
   values, otherwise a growing window reaches back into output that has already
   been emitted — which is audible as a click.

Latency is a design parameter, not an accident: an output sample can only be
final once no future grain can touch it, which costs one window. That is why
PSOLA latency scales with the lowest note of the vocal range.

## 4. Formant preservation

`Source/dsp/FormantCorrector.cpp`

TD-PSOLA shifts the whole spectrum by the pitch ratio, formants included. This
stage measures the source envelope `E(f)` (from the detector) and applies the
inverse of the scaling the shift introduced:

```
G(f) = E(f / fshift) / E(f / r)
```

`r` is the pitch ratio and `fshift = 2^(formantSemitones/12)`. With
`fshift = 1` the original envelope is restored; with `fshift ≠ 1` the envelope
is shifted deliberately, which is the Formant Designer behaviour.

Implementation: 256-point STFT, sqrt-Hann analysis and synthesis windows, 50 %
overlap, a real gain per bin, smoothed across frequency and across frames. The
stage adds one hop of latency (256 samples).

## 5. Classic mode

`TuningSettings::modernMode` selects between two characters of the same engine:

* **Modern** — full-length grains and the formant designer.
* **Classic** — grains scaled to 0.62 of the modern window, no formant
  correction, and the retune time constant divided by 1.6.

The shorter window is what makes the classic transition harder and the timbre
more forward; the missing formant stage lets the envelope travel with the pitch.
Both effects are measured in `docs/TESTING.md`.

## 6. Real-time behaviour

| Concern | Approach |
| --- | --- |
| Allocation | all buffers sized in `prepare()`; a host block larger than the scratch buffer is processed in sub-chunks instead of reallocating |
| Locks | none on the audio thread; parameters are `std::atomic<float>` |
| Block size | the engine processes in hop-sized chunks, so the control rate is independent of the host block size |
| Parameter changes | smoothed inside the engine (ratio, period, retune) |
| Bypass | unity ratio + zero formant correction is an exact pass-through with the algorithm latency, so bypass never clicks |
| Non-finite input | NaN and Inf are scrubbed at the engine input, so one bad upstream plug-in cannot poison the detector state |
| Reconfiguration | changing Vocal Range sets a guard flag; the audio thread goes silent while the message thread re-prepares, so no buffer is touched mid-reallocation |
| Display data | each history slot is written and read through `std::atomic` fields — no torn reads between audio and UI |
| Denormals | `ScopedNoDenormals` |
| Latency reporting | `setLatencySamples()` from the engine, including the formant stage |

### Optimisation notes

* The Hann grain window is generated by a recurrence (two multiplies per
  sample) instead of a `cos()` call. Every output sample is covered by two
  grains, so this was measurable.
* The grain renderer and the dry/wet mixer use raw pointers rather than
  `AudioBuffer::getSample`/`setSample`.
* The spectral envelope is recomputed every fourth analysis hop, which is
  inaudible but removes two FFTs per hop from the steady state.

Together these cut roughly 8 % off the engine's CPU cost.

## 7. Measurements

Measured with `build/Kusic4ntaresTests_artefacts/Release/Kusic4ntaresTests`
on this machine (Apple silicon, macOS 26.6, Xcode 27.1, `-O3`).

### Pitch accuracy (chromatic, hard tune, −38 cent detune)

| Note | Error after correction |
| --- | --- |
| 110 Hz | −0.001 ct |
| 146.8 Hz | +0.061 ct |
| 220 Hz | +0.108 ct |
| 329.6 Hz | +0.027 ct |
| 440 Hz | +0.478 ct |
| 587.3 Hz | +2.34 ct |

### Retune speed

| Setting | Time to within 15 cents of a new target |
| --- | --- |
| 0 ms | 0 ms (immediate) |
| 250 ms | 186 ms |

### Natural vs hard

Peak-to-peak pitch movement of a 5.5 Hz, ±45 cent vibrato after correction:

| Setting | Movement |
| --- | --- |
| Hard (0 ms) | 24.4 cents |
| Natural (300 ms) | 85.4 cents |
| 35 % strength | larger than hard |

### Formant preservation (5 semitone transpose, F1 at 700 Hz)

Band-energy ratio above/below the source F1:

| Case | Ratio |
| --- | --- |
| No transpose (reference) | 0.117 |
| +5 st, formant correction off | 52 063 |
| +5 st, formant correction on | 194 |

### Latency (48 kHz)

The latency budget is one grain window plus one processing hop. The grain window
must contain at least one period of the lowest note the selected range can
produce, which is the hard floor for pitch-synchronous overlap-add.

| Mode | Window (periods) | Formant stage | Soprano | Alto/Tenor | Baritone |
| --- | --- | --- | --- | --- | --- |
| Live | 1.15 | off | 8.0 ms | 13.2 ms | 15.8 ms |
| Low | 1.30 | off | 14.0 | 14.7 | 17.5 |
| Standard | 1.75 | on (256) | 27.3 | 27.3 | 27.8 |
| Studio | 2.20 | on (256) | 37.3 | 37.3 | 37.3 |

`latency = max(modeBudget, windowPeriods / minF0 + hop + 16) + formantStage`

so a low vocal range can raise the real latency above the mode's target, and the
reported value always reflects what the engine actually does.

The grain window is a Hann of `windowPeriods` periods placed at a hop of one
target period. At 1.15 periods the overlap is 15 %, which is the smallest ratio
that keeps the window sum flat enough (the residual ripple is under ~10 % and is
removed by the gain normalisation). Going below that starts to amplify the noise
floor at the grain edges.

### CPU

Stereo, formant correction on, 48 kHz, measured with the engine driven directly:

| Mode | Realtime factor | CPU (one core) |
| --- | --- | --- |
| Live | 35.2× | 2.84 % |
| Low | 34.8× | 2.87 % |
| Standard | 30.8× | 3.24 % |
| Studio | 31.1× | 3.21 % |

### Continuity

| Block size | Level | Pitch |
| --- | --- | --- |
| 32 / 64 / 128 / 256 / 480 / 512 / 1024 / 2048 | identical RMS | 219.99–220.00 Hz |

Peak sample-to-sample delta of the output (0.485) is below that of the test
signal itself (0.519), so there is no added discontinuity.

## 8. Known limitations

* **Latency is 13.2 ms at 48 kHz** in Live mode for the Alto/Tenor range,
  8.0 ms for Soprano and 22.2 ms for Baritone/Bass (the default Tenor range is
  11.7 ms). The floor is about
  one period of the lowest note in the range; there is no sub-2 ms mode, which
  would require a different algorithm with audible artefacts.
* **Large transposes** (±5 semitones and beyond) are usable but show more
  smearing than small corrections, which is inherent to time-domain PSOLA.
* **Monophonic material only.** Polyphonic input produces unstable pitch.
* **Formant correction is a smooth envelope correction**, not a full spectral
  envelope model; it reduces but does not eliminate timbre change on extreme
  shifts.
* **Vocal Range changes re-prepare the engine** (a few milliseconds of silence)
  because the latency depends on the range.
* The AU is declared as `aufx`. `auval` warns that it implements
  `MusicDeviceMIDIEvent`; MIDI Perform is fully functional in the VST3 build and
  in hosts that route MIDI to effect plug-ins.
