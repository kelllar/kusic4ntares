# MetaTune — Reference Research

Read-only research. **No production code was modified.** Updated **10 Nov 2026**
with the official user guide and its own GUI screenshots, which were not opened
during the first pass.

## 1. Sources actually accessed

| Source | URL | What it gave |
|---|---|---|
| Slate Digital user guide (official) | https://docs.slatedigital.com/MetaTune/MetaTune.html | Full control reference, examples, latency notes, presets, groups, shortcuts |
| Official GUI screenshot | https://docs.slatedigital.com/MetaTune/metatune-gui.png | Verified layout, control grouping, accent colours, readouts |
| Official top-bar image | https://docs.slatedigital.com/MetaTune/topbar.png | Preset/lock/A-B/undo/redo/help order |
| Official Hold image | https://docs.slatedigital.com/MetaTune/minor-hold.png | Hold is a latch next to Major and Minor |
| Official HeatMap image | https://docs.slatedigital.com/MetaTune/heatmaps.png | Two thin violet strips, input above output |
| Official Detected Notes image | https://docs.slatedigital.com/MetaTune/detected-notes.png | White note indicators above the keys |
| Official latency image | https://docs.slatedigital.com/MetaTune/note-stabilizer-latency.png | Note Stabilizer / Low Latency pairing |
| Slate Digital product page | https://slatedigital.com/metatune/ | Positioning, formats, OS support |
| Sound On Sound review | https://www.soundonsound.com/reviews/slate-digital-metatune | Independent confirmation of negative Speed |
| Gearspace thread | https://gearspace.com/threads/slate-digital-metatune.1364798/ | Note Stabilizer timings in use |

Not accessed: the plug-in binary, its DSP, or any measured audio. Nothing here
establishes audio parity.

## 2. Product and formats

Automatic tuner by **Slate Digital**, perpetual licence ($149) or Complete
Access subscription. Monophonic sources (voice or single-note instrument).
**AU, VST, VST3, AAX**, 64-bit. macOS 10.15 Catalina–13 Ventura minimum,
macOS 14 Sonoma or later supported; Intel or Apple Silicon, 4 GB RAM (product
page). Activation is through iLok: iLok Cloud, an iLok 2/3 dongle, or the local
machine ID. Real-time or after-the-fact correction.

## 3. Interface — verified from the official GUI screenshot

The 1700×1344 guide image shows a **single dark window with no tabbed pages**:

- **Top bar:** Slate mark · browser toggle · lock icon + preset name ·
  A/B compare icon · preset up/down · save · **`metaTune` wordmark centred** ·
  undo · redo · A/B copy arrow · `A` `>` `B` · help.
- **Left rail:** five group shortcut buttons numbered **0–4** with an instance
  count above each; a round button below them.
- **Centre:** one very large **Orb** with a particle/glow texture. Inner orb =
  Speed, outer sphere = Amount.
- **Right:** large **Speed** knob (`25.0`, label below, red tick ring) with a
  **Sustain** control beside it (small, `0`); below, a large **Amount** knob
  (`100`, pink ring).
- **Selector row:** `Select` · **`Note`** · **`Major` `Hold`** ·
  **`Minor` `Hold`** — two separate Hold latches.
- **Stabilizer row:** `None` `Short` `Mid` `Long` segmented control labelled
  **Note Stabilizer**, and a **Low Latency** toggle at the right.
- **HeatMap block:** `Input` and `Output` rows with an eye and a swap icon
  labelled **In/Out HeatMaps**.
- **Tone block:** `Tone Volume` slider.
- **Keyboard:** note names above the keys (`C C# D …`), white keys tinted with
  the accent, black keys dark.
- **Right column:** **Global Bypass** (power icon), **Pitch Reference** slider
  showing **`0cts 440.0Hz`** together.
- **Bottom left:** `hover to set scale`, and a **Chromatic** button.

Accent in the guide image is **violet/purple** with pink/red value rings. The
Hold image shows the active chord pair in teal, so state colour is not fixed
across builds.

## 4. The four main controls — verified behaviour

### 4.1 Speed (milliseconds)

| Setting | Documented effect |
|---|---|
| 200 → 20 ms | natural correction, not meant to be noticed |
| 20 → 0 ms | the classic robotic tuning effect |
| **0 → −3 ms** | harder than any other tuner; with Note Stabilizer, a very hard effect without flutter |

Set from the main dial **or** by dragging the inner Orb. The dial displays the
**effective** speed while audio plays.

### 4.2 Amount (%)

- 0 % = pitch not corrected at all.
- 100 % = always fully corrected to the target note.
- 80 % is given as the example for a transparent result ("allows some tolerance").

Set from the main dial **or** by dragging the outer sphere of the Orb.

### 4.3 Sustain (signed)

Increases or reduces the retune Speed **based on how long a note is held**.

| Sustain | Held notes retune |
|---|---|
| Positive | **faster** (guide example: 60 ms → 10 ms while held) |
| Negative | **slower** (guide example: 2.0 ms → 25.0 ms while held) |

The amount is shown on the Sustain control **and** as a smaller gauge around the
Speed knob. The gauge moves during playback and the Speed dial shows the exact
effective speed in real time.

Documented uses: positive = smooth transitions with stable pitch on long notes;
negative = hard tuning while preserving vibrato, and preventing retuning on
long-held notes.

### 4.4 Note Stabilizer

Ignores notes shorter than the selected threshold, so fast retune does not
"flutter" on passing notes.

| Setting | Ignores notes shorter than |
|---|---|
| Short | 40 ms |
| Mid | 80 ms |
| Long | 200 ms |

- Adds **280 ms of latency**.
- **Disabled when Low Latency is on.**
- Latency is **not changed when loading presets**; the guide recommends None if
  the feature is not needed in a preset.

### 4.5 Low Latency

A toggle, not a list of modes. "No other feature in MetaTune adds latency", so
the guide recommends Low Latency On unless Note Stabilizer is in use.

## 5. Negative retune speed — documented behaviour and unknowns

**Documented:** Speed accepts values below zero, down to **−3 ms**. The result is
described as "an even harder tuning effect beyond what's available in any other
tuning plugin", and the guide pairs it with Note Stabilizer to avoid flutter on
note changes. The Sound On Sound review independently confirms that Speed "can
be set lower than 0 ms for extreme effects".

**Unknown:** how the negative range is implemented. The guide does not say
whether it is a negative time constant, a hard-lock, an overshoot, or a separate
algorithm. It is **not** documented as "instant" or as a freeze.

**Implementation consequence:** the intended behaviour is "harder than 0 ms",
not a literal negative filter time. A hard-lock path (target held exactly, no
vibrato) is a credible approximation of the documented result, but it is not
proven equivalent. This must be labelled as approximate in any release notes.

## 6. Nonstandard parameter mappings

These are the places where MetaTune does not behave like a plain "retune time"
tuner and where a naive implementation would be wrong:

| Control | Mapping |
|---|---|
| **Sustain** | Not a time value. A signed modifier of Speed keyed to **note age**; positive shortens the effective retune time on held notes, negative lengthens it. The gauge shows the live effective speed. |
| **Amount** | A tolerance blend, not a dry/wet: at 80 % the correction allows some remaining detune rather than mixing 20 % of the original signal. |
| **Note Stabilizer** | A note-duration gate: short notes are not retuned at all (previous target held). It is not a smoothing filter. |
| **Doubler Wet/Dry** | A three-voice balance: 0 % = original only, 50 % = all three equal, 100 % = the two new voices only. It is not a two-source crossfade. |
| **Speed < 0** | Extends hardness beyond 0 ms; see §5. |
| **Pitch Reference** | Shown as cents **and** Hz simultaneously (`0cts 440.0Hz`), maximum ±1 semitone. |

## 7. Key, scale and note handling — verified

- **Scale display** at the left of the keyboard: hover opens a menu with Root
  Note and Scale; the display shows the selected scale; it can also transpose
  the scale to another key.
- **Chord selector** above the keyboard: `Note`, `Major`, `Minor`. After a key
  is chosen the selector returns to `Note`, which enables per-note toggling.
- **Hold** (two latches, one beside Major and one beside Minor): click Hold, play
  the source, click different piano keys to audition keys; click Hold again to
  deactivate. **It is a latching key-audition mode, not a momentary control and
  not a display freeze.**
- **Chromatic** button: compares the selected scale against all notes; clicking
  again returns to the previous scale.
- **Detected Notes:** white lines above the piano keys. The guide states these
  show **the final output** of the processed audio (not the raw input).
- **Tone generator:** click a note name for a single tone; with Major or Minor
  selected, a chord; volume via Tone Volume. In Logic/GarageBand the transport
  must be playing.

> **Naming collision to avoid:** Auto-Tune's `HOLD` (implemented in this project)
> is a **momentary display freeze**. MetaTune's `Hold` is a **latching key
> audition**. They are different controls that happen to share a word; META must
> not reuse the Auto-Tune HOLD behaviour.

## 8. Visualisation — verified

- **HeatMaps:** two thin strips directly above the Tone Generator.
  - **Input HeatMap** = average pitch of the original, uncorrected notes.
  - **Output HeatMap** = average pitch of the corrected notes.
  - They show precise pitch within a note, not just the final note name.
  - Disabled with the eye icon; re-enabled with the same icon.
- **Detected Notes:** the final output notes, white lines above the keys,
  separate eye icon.
- The guide image shows both eyes and a swap icon for each block.

## 9. Pitch reference

A440 default. Adjustable as **cents** or **Hz**, maximum **±1 semitone** either
way. The GUI shows both at once (`0cts 440.0Hz`).

## 10. Doubler

- Replicates the corrected audio into **two new voices** for width/thickness.
- **Width** 0–100: 100 % puts the added voices hard left and right.
- **Wet/Dry**: 0 % = original only, 50 % = all three equal, 100 % = the two new
  voices only.
- Set with the **Doubler Dot**: horizontal = width, vertical = amount.
- ⌥ + drag locks one axis.

## 11. Groups

- Maximum **4 groups**, plus an ungrouped state (buttons 0–4 in the GUI).
- Assignment by shortcut button or the **Group Browser** tab; the button shows
  an instance count.
- Joining an **empty** group: the instance keeps its settings and applies them to
  the group. Joining a **non-empty** group: the instance inherits the group's
  settings.
- Ungrouping keeps the last group settings but detaches.
- Group members follow automation written on **any** member track; conflicting
  automation on two tracks overrides each other.
- Instances must share the **same plug-in format**.

## 12. Presets, Keep My Scale, top bar

- Preset browser hidden by default; opened from the top-bar toggle.
- Presets live in folders; sorted alphabetically; draggable between folders;
  deletable with a trash icon; the browser can be widened by dragging.
- **Factory presets are locked** and cannot be overwritten; they can be saved as
  new user presets.
- **Keep My Scale:** when active, the selected scale is kept when switching
  presets; when inactive the preset's scale loads.
- **Undo/Redo:** limited to the last **20** actions.
- **A/B snapshots:** two slots with a copy arrow between them.
- **Reset All**, **Show/Hide Tooltips**, **About**.

## 13. Keyboard shortcuts (macOS)

| Action | Shortcut |
|---|---|
| Modify value | mouse wheel |
| Fine adjustment | ⌘ + drag, or right-click + drag |
| Reset to default | ⌥ + click, or double-click |
| Edit value | double-click, then Enter |
| Lock one axis (Doubler dot) | ⌥ + drag |
| Automation dialog | Ctrl + ⌥ + ⌘ + click (AAX and VST3 only) |

The guide lists Undo/Redo shortcuts as N/A on macOS; the top bar buttons are the
documented path.

## 14. Confidence

| Claim | Confidence | Evidence |
|---|---|---|
| Speed 200→20 / 20→0 / 0→−3 behaviour | **Verified** | guide table + SOS |
| Negative speed is a real, harder setting | **Verified** (documented) | guide, SOS |
| How negative speed is implemented | **Unknown** | not published |
| Amount 0 / 80 / 100 semantics | **Verified** | guide |
| Sustain signed, note-age keyed, gauge + live speed | **Verified** | guide + examples |
| Note Stabilizer 40/80/200, 280 ms, disabled in Low Latency | **Verified** | guide |
| Hold is a latching key audition next to Major/Minor | **Verified** | guide + official image |
| Detected Notes show the processed output | **Verified** | guide |
| HeatMaps input/output, precise pitch | **Verified** | guide + official image |
| Doubler width and 3-voice wet/dry | **Verified** | guide |
| Groups 4, inheritance, automation, same format | **Verified** | guide |
| Preset folders, factory lock, Keep My Scale | **Verified** | guide |
| Undo limited to 20 | **Verified** | guide |
| Layout and control grouping | **Verified** | official GUI image |
| Exact default Speed/Amount/Sustain | **Unverified** | GUI shows 25.0 / 100 / 0 with "No preset selected"; not stated as factory defaults |
| Numeric precision per readout | **Partially verified** | `25.0`, `100`, `0`, `0cts 440.0Hz` |
| Internal DSP algorithm | **Unknown** | proprietary |
| Exact fonts / pixel geometry | **Unverified** | image inspected, not measured |

## 15. What is deliberately not claimed

- No audio parity, no claim that any implementation sounds like MetaTune.
- No copying of Slate artwork, logo, `metaTune` wordmark or GUI assets.
- No pixel-for-pixel match; the layout is an independent reconstruction.

## 16. Differences from the REA Tech build at research time

> Historical snapshot (before the first MetaTune slice). The implemented slice
> is recorded in `METATUNE_FEATURE_MATRIX.md` and `METATUNE_UI_SPEC.md`; this
> table is kept to show what the research was responding to.

| Area | MetaTune | REA Tech today | Consequence |
|---|---|---|---|
| Modes | one interface | `tuneMode` Auto-Tune / Meta, Meta reuses the Auto-Tune console | META needs its own editor |
| Speed | ms, −3…200, 0.1 | `retune` 0…100 units (×2 ms), Meta −3…100 via `extreme` | add a ms parameter for META |
| Sustain | signed, note-age keyed | `humanize` positive-only, slows held notes | new signed parameter + DSP |
| Note Stabilizer | 4 states, +280 ms | none | new DSP + latency reporting |
| Low Latency | toggle | 4 latency modes | map a META toggle onto Live |
| Orb | hero control | none | new component |
| Doubler | 2 voices + width | none (2-voice harmony is different) | new DSP |
| HeatMaps / Detected Notes | input+output strips, output note lines | target mask only | new telemetry + UI |
| Hold | latching key audition | Auto-Tune HOLD = momentary display freeze | different control; do not reuse |
| Tone generator | note / chord + volume | none | new UI-side synth |
| Groups | 4, settings sync | key transfer only | extend transport |
| Presets | folders, factory lock | flat list + favourites | new preset store |
| Keep My Scale | toggle | none | state-layer feature |
| Pitch reference | cents + Hz | Hz only | add a cents readout |
| Undo | 20 | 64 | ours exceeds; no change needed |
