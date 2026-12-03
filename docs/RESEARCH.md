# Research record — @kusic 4ntares

This document records the reverse-engineering workflow, the evidence it produced,
and the design decisions that follow from it. It is deliberately explicit about
what was **observed**, what was **inferred**, and what remains **unknown**, so the
implementation is not confused with the reference product.

## 1. Tooling

The investigation used **REA — Reverse Engineer Anything**
([morluto/rea](https://github.com/morluto/rea)), verified as the canonical
repository: its `README.md` states that the official distribution channels are
`morluto/rea`, `rea.tools` and the `rea-agents` npm package, and that similarly
named repositories do not establish official status.

| Item | Value |
| --- | --- |
| Repository | `https://github.com/morluto/rea` |
| Commit cloned | `a93eb39698e6aa2cec86e26e7e9a4b74d3d7a6c2` (2026‑11‑06) |
| CLI version | `rea@6.8.0` |
| Runtime | Node.js v24.22.2 (project-local install, see `scripts/env.sh`) |
| Provider used | `rea-cdp-browser` v2 (Chrome DevTools Protocol observation) |

`rea doctor` reports the CLI, MCP tool catalog and provider readiness. MCP
registration was **not** performed: it modifies the user's global agent
configuration and requires an agent restart. The CLI exposes the same workflows
and Evidence contracts as the MCP server (`docs/cli.md` in the REA repository),
so the CLI was used directly.

## 2. Target selection

The reference product is a **native audio plug-in**, not a web application, so
REA's native-binary providers (Hopper, Ghidra, IDA, Kuna) would be the natural
fit. None of those engines is installed on this machine, and no licensed copy of
Auto-Tune is present, so a binary-level inspection of the reference could not be
performed. That limitation is recorded here rather than worked around.

The newest publicly documented version was used as the behavioural reference:

* **AutoTune Advanced**, released 24 September 2026 — the current flagship for
  automatic pitch correction (`antarestech.com/products/pitch-correction/advanced`).
* **Auto-Tune Pro 11** — the manual/Graph Mode flagship, referenced for the
  auto-mode control set.
* **AutoTune 2026** and **AutoTune Go** — referenced for the reduced control set
  and the preset/latency vocabulary.

## 3. Evidence collected

### 3.1 REA page observation

```
rea inspect-web-page http://127.0.0.1:9222 <target> --include-accessibility-text
```

| Field | Value |
| --- | --- |
| Evidence ID | `ev_0c5d8953239c6ae8cce3a550ccae72e05fdc7bef43d4f4b87b63d86a8c808193` |
| Predicate | `rea.web-page-inspection` |
| Target | `https://www.antarestech.com/products/pitch-correction/advanced` |
| Completeness | `policy_filtered` |
| DOM nodes | 4 289 |
| Accessibility nodes | 654 (text capture capped at 663 bytes) |
| Scripts | 86 |

Stored at `research/evidence/antares-advanced-page.json`.

**What the evidence supports (SEEN):** the page exists, its title is
“AutoTune® Advanced | Antares' Most Advanced Pitch Correction”, and the
navigation exposes Features / Artist Testimonials / Related Products. That is
the limit of the page capture — REA's CDP provider deliberately retains DOM
structure and accessibility *shape* rather than full text, and the
accessibility text budget is small.

**What it does not support:** control names, parameter ranges or DSP behaviour.
Those were therefore taken from Antares' own published documentation, not
inferred from the page.

A second capture of the AutoTune Advanced FAQ
(`research/evidence/antares-advanced-faq.json`) was blocked by Cloudflare's
bot check ("Performing security verification"). The same article was retrieved
through a plain HTTPS fetch, which is recorded as a normal public-document
source rather than REA Evidence.

### 3.2 Documented behaviour (SEEN — vendor documentation)

From the AutoTune Advanced FAQ, the AutoTune 2026 FAQ, the Best Practices guide
and the launch announcement:

| Control | Documented behaviour |
| --- | --- |
| Retune Speed | Correction rate in **milliseconds**; `0 ms` gives instant pitch changes (“the Auto-Tune Effect”); 50–100+ ms is natural; longer values let vibrato and gestures through. |
| Humanize | Applies a **slower retune speed only to the sustained portion** of longer notes. 0 while setting Retune Speed, then 10–30. |
| Flex Tune | “Higher values create a **smaller correction area** around each scale note, so more natural pitch variation passes through.” Shown as brackets on the pitch meter. Modern mode only. |
| Preserve Vibrato | Correction follows the **centre** of the singer's vibrato instead of flattening it. |
| Cut / Boost | Scales the amplitude of the detected vibrato up or down. |
| Vibrato Threshold | Wide = more movement counted as vibrato; Narrow = slides and scoops keep their shape. |
| Vibrato FX | Synthesised vibrato: rate, shape (sine/square/saw/triangle), delay, attack, variation, and depth for pitch/amplitude/timbre. |
| Formant Designer | Transpose ±12 st, Formant ±12 st, link; “Transpose moves the pitch while Formant adjusts the apparent size… of the vocal”. |
| Key & Scale | Chromatic, Major, Minor at the top; additional scales: harmonic minor, melodic minor, blues, pentatonic, Dorian, Phrygian, Lydian, Mixolydian, Locrian. Custom scales via the on-screen keyboard. |
| Vocal Range | Soprano, Alto/Tenor, Baritone/Bass; High/Mid and Bass for instruments; auto-detect listens for 5 s. |
| Pitch Tracking | Detection “choosiness”: 20–30 for a close studio vocal, 50–70 for a noisy stage vocal. Lower values fix clicks and pops. |
| Latency modes | Live (<1 ms), Low Latency (112 samples @48 kHz Modern), High Quality (better formant correction). |
| MIDI Perform | Incoming MIDI notes replace the keyboard notes as pitch targets; with no MIDI input no tuning occurs. |
| Presets | Factory + artist presets, favourites, save preset as. |

### 3.3 Inferred requirements (INFERRED)

These follow from the documented behaviour but are not directly observable
without the product:

* Retune Speed behaves as a time constant on the pitch correction, not on the
  audio, because the documentation describes both “instant” and “slower” note
  approaches while the signal stays continuous.
* Humanize needs a **note-duration estimate** to distinguish the attack of a
  note from its sustained portion.
* Flex Tune is a **dead zone** around each scale note: the output stops at the
  edge of the zone rather than at the exact note centre.
* Preserve Vibrato requires separating vibrato from note transitions, which is
  why the Threshold control exists.

### 3.4 Unknown (UNKNOWN)

* The exact DSP algorithm, window sizes, detector and smoothing constants.
* The true latency of each mode at every sample rate.
* Whether the pitch detector is YIN, SWIPE, a harmonic comb, or a learned model.
* How formant correction is implemented (envelope filtering, PSOLA variant, or
  spectral warping).
* The precise shape of the Flex Tune dead zone.

No claim in this project depends on these unknowns. The implementation is an
independent design that reproduces the *documented, observable behaviour*.

## 4. Legal and ethical scope

Only public documentation, public product pages and public demonstration
material were used. No proprietary binary was decompiled, no licence check was
bypassed, and no copyrighted asset, preset, impulse response or UI artwork was
copied. The interface, the code, the DSP and the presets in this repository are
original work.

## 5. How the evidence shaped the build

| Documented behaviour | Implementation |
| --- | --- |
| Retune Speed in ms, 0 = instant | `retuneMs` 0–400, mapped to a one-pole time constant; 0 disables smoothing |
| Humanize only on sustained notes | sustain timer (0 → 1 over 250 ms of stable target) multiplies the retune time constant |
| Flex Tune = smaller correction area | dead zone of up to ±50 cents around the target note |
| Preserve Vibrato | correction is computed from a 2.6 Hz low-passed pitch; the removed vibrato is re-added at the output |
| Cut / Boost | scales the re-added vibrato by −100…+100 % |
| Vibrato Threshold | dead zone on the extracted vibrato amplitude |
| Formant Designer | spectral envelope correction with a separate formant shift in semitones |
| Key & Scale | 12-bit scale masks, 13 named scales + custom |
| Vocal Range | five detector/period ranges, each with its own latency |
| Pitch Tracking | maps to the YIN absolute threshold (0.08 … 0.43) |
| MIDI Perform | MIDI note stack selects the target note, snapped to the nearest octave |
| Presets | 12 factory presets + user XML presets on disk |
