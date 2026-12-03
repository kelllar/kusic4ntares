# Phase status — @KUSIC 4NTARES / REA Tech

Single tracker for the roadmap. Updated **29 Nov 2026**. Phase gates are listed
explicitly; nothing behind a closed gate has been started.

## Roadmap

| Phase | Scope | Status | Gate |
| --- | --- | --- | --- |
| 0. Foundations | YIN detector, TD-PSOLA shifter, formant correction, key detector, AU/VST3/Standalone, key transfer | Done (pre-dates this tracker) | — |
| 1. Auto-Tune research | Reference research, feature matrix, improvement plan, regression plan | **Done** — `docs/autotune/` | — |
| 2. Auto-Tune corrections | P0 correctness, P1 accuracy, P2 completeness, P3 polish, HOLD | **Complete** (P2-3/4 deferred to phase 5) | — |
| 3. MetaTune research | Reference research, feature matrix, UI spec, implementation plan, regression plan | **Done, updated 10 Nov** — `docs/metatune/` | — |
| 4. MetaTune implementation | Parameters, DSP, META editor, Orb, HeatMaps, Doubler, Groups | **Parity pass 1 implemented** — dedicated editor, animated Orb, Meta knobs/keyboard, Hold latches, segments, HeatMaps and input/output Detected Notes with eye + swap; Doubler, Groups and Tone Volume deferred | Gate opened 10 Nov for the first slice; parity pass 1 authorized |
| 5. Presets / Keep My Scale / tooltip toggle | Preset folders, Keep My Scale, browser/tooltips toggles | **Not started** | Part of MetaTune plan step 5 |

## MetaTune readiness (10 Nov 2026)

**Deliverables** (all in `docs/metatune/`):

| File | State |
| --- | --- |
| `METATUNE_REFERENCE_RESEARCH.md` | Verified against the official guide **and** its GUI screenshots |
| `METATUNE_FEATURE_MATRIX.md` | 40 features with reference + implementation status |
| `METATUNE_UI_SPEC.md` | Layout, palette, type, numeric behaviour, mode transition |
| `METATUNE_IMPLEMENTATION_PLAN.md` | Six ordered steps, DSP approach, risks, gate |
| `METATUNE_REGRESSION_PLAN.md` | Baseline, per-step checks, acceptance tests |
| `METATUNE_REFERENCE_VISUAL_SPEC.md` | Reference-lock: measured layout, palette, component character, animation evidence |

**Reference status:** every row verified from the official guide, except the
implementation method of negative Speed (unknown) and the exact factory defaults
(unverified).

**Implementation status (current):** implemented 25 · partially implemented 7 ·
not implemented 7 · blocked 0 · not applicable 1 (40 features).

**Implementability verdict:**

- Credible with the current engine: Speed in ms, negative-Speed hardness,
  Amount, signed Sustain, Note Stabilizer (with real 280 ms delay + reporting),
  Low Latency mapping, pitch reference cents, Orb, Doubler, per-note editing,
  chromatic toggle, key-audition Hold, tone generator, Keep My Scale, tooltips
  toggle, A/B copy.
- Needs a new subsystem but feasible: HeatMaps + Detected Notes (lock-free
  history), Groups (settings transport), preset folders (storage).
- Out of scope: AAX/VST2, iLok, any claim of MetaTune DSP parity.

**MetaTune visual reference lock (10 Nov 2026):** the supplied MetaTune
screenshot and the official GUI captures were measured into
`docs/metatune/METATUNE_REFERENCE_VISUAL_SPEC.md`. Before this slice, META was a
recoloured Auto-Tune console; the measured reference is what the dedicated
editor was built from.

**Gate decision (recorded 10 Nov 2026):** Phase 4 was opened **only for the
first slice**. Approved scope:

1. MetaTune parameters: `metaSpeed`, `metaAmount`, signed `metaSustain`,
   `noteStabilizer`, `lowLatency`.
2. Signed Sustain DSP, Note Stabilizer target gate, and a real 280 ms delay
   reported to the host; Low Latency removes it.
3. The dedicated META editor (`uiMode = 2`) with the Orb, Speed / Amount /
   Sustain knobs, Note / Major / Minor, Stabilizer and Low Latency.
4. `@KUSIC M3TATUNE` identity (`#7C6BFF` violet, `#D895D5` value arcs) and the
   measured reference proportions.

**Still not approved / deferred:** machine-wide Groups, HeatMaps, Detected
Notes, Doubler, tone generator, chord-row Hold latches, preset folders and the
group rail. Groups will not be started until transport, lifecycle and tests are
specified.

## Interfaces (10 Nov 2026)

Detailed matrix: `docs/INTERFACE-MATRIX.md`.

| Experience | Status |
|---|---|
| ARTIST — compact 1280×720 layout | **implemented** |
| PRO — existing 1280×1060 console | **implemented, preserved** |
| META — authentic MetaTune interface (parity pass 1) | **implemented** — 1280×1012, animated Orb, Meta knobs/keyboard, Hold latches, segments, HeatMaps |
| META DSP mode (hard lock) | implemented; the custom META editor drives it |

Switching to META sets the Meta DSP mapping and remembers the previous tuning
mode; switching back restores it. The `metaEditor` DSP mapping is derived from
the persisted `uiMode`, so closing the editor does not change the sound. The
self-test proves ARTIST/PRO/META round trips preserve values and share the key,
and the timer returns immediately while the editor is hidden.

Performance: standalone steady state ≈1.5 % CPU / 121 MB; full offscreen frames
≈140 ms (PRO), ≈82 ms (ARTIST) and ≈52 ms (META), as worst-case software
redraws (measured on this machine, 10 Nov 2026). META now runs its single editor
timer at 30 Hz while visible and repaints only the Orb and meter strips between
full layout paints.

### Interface screenshots

- `docs/ui-artist-20261110.png` — ARTIST, 1280×720
- `docs/ui-artist-meta-20261110.png` — ARTIST with the Meta DSP mode
- `docs/ui-artist-small-20261110.png` — ARTIST at 1024×576
- `docs/ui-artist-20261111.png`, `docs/ui-meta-20261111.png` — current renders
- `docs/ui-knob-thickness-20261111.png` — knob arc before/after (2× crop)
- `docs/ui-artist-center-before-after-20261111.png` — centre meter before (180) / after (160)
- `docs/ui-pro-20261110.png` — PRO, 1280×1060
- `docs/ui-pro-meta-20261110.png` — PRO with the Meta DSP mode
- `docs/ui-meta-20261110.png` — META editor, 1280×1012
- `docs/ui-meta-small-20261110.png` — META editor at 1024×810
- `docs/ui-meta-hold-20261110.png` — META with the Major Hold latch engaged
- `docs/ui-meta-orb-compact-frame-a-20261110.png` / `…-b-…` — compact Orb frames, 1280
- `docs/ui-meta-orb-small-frame-a-20261110.png` / `…-b-…` — compact Orb frames, 1024

## ARTIST centre-meter correction (11 Nov 2026)

The ARTIST centre circle was reduced from radius 180 to **radius 160** at the
1280×720 reference size (diameter 360 → 320). The note type, tick lengths, live
arc thickness and HOLD position scale with the meter rather than fixed pixels:
note ≈ 0.42 × r, ticks ≈ 0.028 / 0.061 / 0.094 × r, arc ≈ 0.05 / 0.089 × r,
HOLD moved 430 → 424. Verified at 1280×720 and 1024×576; the circle remains
centred at 640,285 and clears the adjacent knobs and HOLD.

Knob arcs were then thinned on request (11 Nov 2026): standard 10.5 % → **9.2 %**
of diameter, compact 12 % → **10.5 %**, MetaTune segmented band 8 % → **7 %** of
radius. Geometry, face, housing, pointer and colours are unchanged, so nothing
reflows. Before/after crop: `docs/ui-knob-thickness-20261111.png`.

## Cross-platform and distribution status (11 Nov 2026)

- macOS AU/VST3/Standalone: built, installed and validated (universal arm64 +
  x86_64, minimum macOS 11.0).
- Windows: CMake formats are now conditional (VST3 + Standalone only; AU is
  macOS-only), application-data paths use the native platform root, and the
  host test has Windows VST3 paths. **No native Windows build or runtime test
  has been performed in this environment.** `scripts/package-windows.ps1` is
  prepared but unexecuted.
- macOS packaging: `scripts/package-macos.sh` stages, re-signs, verifies and
  zips ad-hoc bundles; `--slim` drops KeyFinder (22 MB vs 42 MB) and
  `--with-windows <folder>` folds a validated Windows build into one archive.
  The full and slim previews are produced; neither is notarized or
  release-ready. Friend-facing READMEs were rewritten in plain language.
- Distribution, signing and licensing details: `docs/DISTRIBUTION.md`.
- Windows portability audit and build/test procedure: `docs/WINDOWS-BUILD.md`.
  No macOS-only APIs remain in `Source/`, `Tools/` or `Tests/`; fonts are
  resolved at runtime with a system-sans fallback.
- The preview ZIP was extracted and every one of the six bundles passes
  `codesign --verify --deep --strict`; both architectures are present
  (`lipo -archs` → `x86_64 arm64`); the archive contains no source or build cache.

## Final once-over (11 Nov 2026)

Rendered and inspected ARTIST at 1024×576, 1280×720 and 1920×1080; PRO at
1024×848 and 1280×1060; META at 1024×810 and 1280×1012; KeyFinder at 520×470
and 760×620.

| Check | Result |
| --- | --- |
| Overlapping controls at any tested size | none |
| Clipped or truncated labels | none; micro-labels shrink uniformly with the window by design |
| Centre circle clears knobs and HOLD at 1024 and 1920 | pass |
| Thinned arcs remain visible at 50 px header knobs | pass |
| Meta keyboard, heat strips, note history intact at minimum size | pass |
| KeyFinder chromagram and readouts intact | pass |
| KeyFinder wordmark gap | fixed — measured from the font instead of a fixed 64 px box, so "REA TECH" is one word at every size |
| Disabled/dimmed states still distinct | pass |

No code changes were needed after this pass. The 1024 px minimum makes the
smallest uppercase micro-labels small (≈5–6 px); that is the design's existing
fixed type, not a regression, and enlarging the minimum or re-adding a UI scale
was previously rejected by the owner.

### Packaging output

Two ZIPs sit in `dist/`, nothing else: full (42 MB) and slim (22 MB). A landing
page was built and verified, then removed at the owner's request — the packages
are meant to be dropped straight into MediaFire/Drive, not presented on a site.

Repo hygiene: six stale `.bmp` intermediates left over from earlier screenshot
composites were deleted (`docs/ui-*.bmp`); no references pointed at them.

## MetaTune implementation summary (current)

The first slice plus parity pass 1. This is **not** full MetaTune parity; see the
deferred list.

| Item | Behaviour | Evidence |
|---|---|---|
| Meta Speed | −3 … 200 ms, 0.1 step; negative values drive the existing hard-lock `extreme` path | parameter range test; screenshot |
| Meta Amount | 0 … 100 % correction | parameter range test |
| Signed Sustain | tau ×exp(k·sustain·noteAge), k=ln16: +100 ≈ ×0.0625, −100 ≈ ×16 at full note age | `signed sustain settles in all directions`, `positive/negative sustain retunes held notes faster/slower` |
| Note Stabilizer | None / Short 40 / Mid 80 / Long 200 ms; a candidate target must persist before it is adopted | `Note Stabilizer holds the previous note`, `without stabilizer the short note is targeted` |
| 280 ms delay | With NS on and Low Latency off, the host sees base + 13 440 samples at 48 kHz | `Note Stabilizer reports 280 ms of host latency` [14000 vs base 560] |
| Low Latency | Removes the delay and disables the NS target gate | `Low Latency removes the 280 ms delay`, `Low Latency disables the stabilizer gate` |
| Orb | Inner drag = Speed, outer = Amount; animated fluid core, particle halo, violet ring | `drag centre/rim` manual check; two frames 1.1 s apart |
| META editor | 1280×1012, angled panel, centred wordmark, inside-face knobs, one-octave keyboard, Hold pairs, Stabilizer segments, HeatMaps, right column | screenshots above |
| Mode memory | META remembers the previous Auto/Meta DSP and restores it on exit; state reload keeps Meta DSP | `META interface selects the Meta DSP`, `leaving META restores…`, `Meta DSP survives a state reload` |
| HOLD | Major/Minor Hold latches in META; the display-freeze HOLD remains in ARTIST/PRO | `Major Hold changes the key, not the note mask` |

Deferred and explicit: Doubler, Tone Volume/test tone, group rail and
machine-wide Groups, preset browser/folders. Groups
remain blocked until transport/lifecycle/tests are specified.

## Visual parity campaign — pass 1 (10 Nov 2026)

Controlling references are now inventoried in
`docs/reference/REFERENCE_INVENTORY.md`; the ranked defect list is
`docs/reference/VISUAL_PARITY_DEFECT_LEDGER.md`.

### META

- Dedicated Meta knob language: value and name inside the dark face, 48–72
  ticks, segmented pink value arc, end marker; Sustain uses a small no-arc dial.
- Orb rebuilt as an animated fluid blob with a cached particle halo, violet
  ring, rotating swirl, and response to output level. Two frames 1.1 s apart
  are kept as evidence. Motion remains a restrained approximation.
- One-octave 12-key `MetaKeyboard` with labels at the top, violet keys, exact
  note target bar, and click-to-toggle pitch classes.
- Header restructured: compact mark + interface/preset/key left, centred
  M3TATUNE wordmark, save/A-B/undo/redo right, bypass and pitch reference in the
  right column.
- Note / Major+Hold / Minor+Hold pairs; the Hold latches change the key and keep
  the chord. Stabilizer is now a four-segment control; Low Latency is a switch.
- Real full-width input/output HeatMap histograms and a fading Detected Notes
  history strip from telemetry.
- Pitch reference is a horizontal Hz slider with live Hz + cent readouts.
- Detected Notes now supports input/output history swap.
- Compact sizing pass: Orb 380×380 (−13 %), Speed 214 (−11 %), Amount 206
  (−10 %), Sustain 126 (−10 %); halo alpha reduced. The chord row, Stabilizer,
  HeatMaps, keyboard and right utilities keep their sizes.

Still open: group rail (Groups unapproved), Tone Volume/test tone, preset browser.

### ARTIST

- Console shortened and keyboard enlarged to match the reference proportions.
- Central meter increased to r 180; primary knobs increased to 190 px.
- Knob label capsules removed in ARTIST (kept in PRO).
- Throat numeric readout added.
- Keyboard note names hidden; target highlight reduced to the single exact note.

Still open: top-bar grouping/title, knob dot/glow detail, scrollbar.

## Auto-Tune phase detail

### P0 — correctness (5 / 5 done)

| # | Item | Evidence |
| --- | --- | --- |
| P0-1 | Classic mode disables Flex-Tune | `classic mode snaps despite Flex Tune` |
| P0-2 | Tracking default 50 | `tracking default is 50` |
| P0-3 | ⌥-click resets a knob | `Knob::mouseDown` |
| P0-4 | ⌘-drag fine adjustment | 10× slower drag |
| P0-5 | Numeric editor swallows shortcuts | editor focus handling |

### P1 — reference accuracy (6 / 6 done)

| # | Item | Evidence |
| --- | --- | --- |
| P1-1 | Console keystone seams and folded edges | screenshot compare |
| P1-2 | Natural Vibrato one decimal | `vibrato keeps a half-step` |
| P1-3 | Label size raised, type resolved | 11.5 px Medium names |
| P1-4 | Logo lockup rebuilt | `@kusic 4ntares` Futura lockup |
| P1-5 | Keyboard labels only on C keys | `NoteKeyboard` |
| P1-6 | Vibrato step 0.5 | parameter interval check |

### P2 — completeness (1 / 4 done)

| # | Item | Status |
| --- | --- | --- |
| P2-1 | Detune cents/Hz toggle | **Re-evaluated, not a defect.** The reference shows `440.0 Hz`; the guide's ±100 cents figure describes the correction range. Recorded in `PARITY.md` §6. |
| P2-2 | Single ADVANCED toggle | Done — `SCOPE / ADVANCED`, grid is the default |
| P2-3 | Preset folders | Deferred to phase 5 |
| P2-4 | Keep My Scale | Deferred to phase 5 |

### HOLD (reference feature)

`HOLD` is a momentary display freeze, implemented as a real control:

| Check | Result |
| --- | --- |
| Engages on mouse down | pass |
| Freezes displayed pitch and note | pass |
| Engine keeps tracking while held | pass |
| Releases on mouse up outside the control | pass |
| Cannot stick when hidden / mouse-up lost | pass |
| Not a parameter (no automation or saved state) | by design |

> MetaTune's `Hold` is a **different** control: a latching key audition next to
> Major/Minor. META must not reuse this behaviour.

### P3 — refinement (4 / 4 done)

| # | Item | Status |
| --- | --- | --- |
| P3-1 | Header alignment pass | Done |
| P3-2 | Hover states | Done |
| P3-3 | Tooltip coverage | Done — 22 tooltips + audit |
| P3-4 | Status line wording | Done |

## Latest verification (11 Nov 2026)

```
DSP conformance        396 passed, 0 failed
Plug-in self-test      147 passed, 0 failed
Host integration        50 passed, 0 failed
auval aufx Pch1 REAt    SUCCEEDED
auval aufx Kfnd REAt    SUCCEEDED
installed bundles       4
installed = built       Pitch AU 9e970c1d…, VST3 629152ef…
installed = built       KeyFinder AU e9c8688d…, VST3 18c3e9c8… (after wordmark fix)
upload package          dist/UPLOAD/REA-Tech-Pitch-Correction-1.2.0-macOS.zip
                        (old REA Tech build; superseded — regenerate with
                         package-macos.sh after the deployment-target fix)
upload SHA-256          53df888df308a2ac1ab3341c428173e05ecbe5bba722a7f0885848c6403a3a8f
showcase PDF            dist/UPLOAD/REA-Tech-Pitch-Correction-1.2.0-Showcase.pdf
                        (old REA Tech showcase)
project version         1.2.0
package verification    4/4 upload bundles codesign --deep --strict OK
package architectures   x86_64 arm64
```

Counts above are the 11 Nov run. Current runs: **DSP 521, self-test 147,
KeyFinder 28, host 50**, with no functional failures (the DSP sanitizer run has
one expected performance-threshold failure); see `docs/TESTING.md`.

### Integration audit (10 Nov 2026)

Full report: `docs/CONTROL-AUDIT.md`.

| Finding | Status |
|---|---|
| Disabled buttons rendered like enabled ones | fixed — LookAndFeel dims disabled controls |
| Auto Speed was overwritten by a Meta round trip | fixed — per-mode Speed memory |
| Bypass toggle clicked on a note | fixed — 10 ms crossfade to the latency-aligned dry path |
| Bypass test asserted an internal flag | replaced with a behavioural dry-path test |
| HOLD audio test skewed by engine warm-up | fixed — single render, before/after windows |

New integration assertions: mode Speed memory, shared key across mode changes,
state round trip with mode and negative Speed, HOLD audio continuity, bypass and
mode-switch continuity, latency match, UNDO disabled/enabled, preset load,
per-mode console accent.

### Cross-mode polish (10 Nov 2026)

| Change | Evidence |
|---|---|
| Auto console is teal, Meta console is violet (`#7C6BFF`); the META button is violet when active | `each mode has its own console accent` [4/4]; screenshots |
| Negative Meta Speed announces `META: HARD LOCK` in the status line | screenshot `meta-hard` |
| HOLD inherits the mode accent (teal / violet) | screenshots |
| Disabled buttons dim correctly | footer screenshot |
| Create Vibrato unchanged and readable at 1280×1060 and 1024×848 | screenshots |

This accent work predates the dedicated META editor. The first slice (Orb,
signed Sustain, Stabilizer, Low Latency) now replaces that recoloured console;
Doubler, HeatMaps and Groups remain deferred.

### Knob design pass (10 Nov 2026)

> The band proportions below were superseded by the 28 Nov 2026 pass: the
> illuminated band is now 6.0 % of the diameter (7.0 % compact, 5.2 % for the
> segmented Meta arc), with a 1.82–1.96 R housing. The rest of the design
> language is unchanged.

The shared rotary renderer was rebuilt from the high-resolution reference crop:
face 0.53 R, arc centre 0.75 R, band 10.5 % of the diameter, a wide layered outer ring; compact controls use a larger face, no ticks and a 12 % band,
a thin bezel at 0.95 R, and a triangular pointer on the face.

- layered housing: raised outer ring band with top sheen, bottom shadow and
  four embossed notches; compact controls use a thin bezel and a larger face
- thick solid illuminated band (10.5 % of diameter; 12 % compact) with a contact shadow; no glow/halo
  specular and a rounded start cap
- triangular cyan pointer on the face at the value end, with its own shadow
- the Retune arc is driven by the displayed speed (not the inverted proxy):
  0 → empty, 30 → 30 %, 100 → full
- bipolar knobs (Transpose, Formant, Input, Output, Natural Vibrato, A4
  reference) centre at zero: no arc at 0, left arc negative, right arc positive
- adaptive name/value type: full size on the main knobs, clamped to the band on
  the Create Vibrato and top-bar knobs
- plain Artist labels; fixed-width capsules in Pro
- matte recessed face, soft top light, no gloss, no dimple and no centre line

All 28 knobs (27 rotary + the Meta pitch-reference slider) share the design system; size only changes the proportions, not
the language. The Auto/Meta accent (`teal`/`violet`) still flows through the
same code. The parameter mapping, steps, formatters and gestures are unchanged.

The centre note is now centred by its glyph ink bounds (`GlyphArrangement`)
rather than its text box, which had pushed it 9 px low at the design size.

Also fixed: the host test leaked both editors, so their timers outlived the
message manager and the test process crashed **after** reporting 50/50. Editors
are now deleted by the host test, and both editors stop their timers in the
destructor. `kusic4ntares-plugin-test` now exits 0.

Screenshots from the compiled build (10 Nov 2026):

- `docs/ui-auto-20261110.png` — Auto-Tune mode, 1280×1060
- `docs/ui-meta-20261110.png` — Meta mode, 1280×1060
- `docs/ui-meta-hardlock-20261110.png` — Meta at −2 with the hard-lock status
- `docs/ui-hold-20261110.png` — HOLD active (teal, Auto)
- `docs/ui-modes-20261110.png` — Auto and Meta stacked for comparison
- `docs/ui-knob-detail-20261110.png` — reference knob vs the new REA Tech knob

The release ZIP in `release/` was **not** refreshed in this pass; it predates the
integration audit and the mode accents. The tested binaries are the installed
build hashes above.

Self-test coverage: 28 knobs → parameters, 9 switches → parameters, 7 font
roles resolve, every control has a tooltip, every button wired, HOLD state
machine (10 assertions), 0 overlapping controls in ARTIST, PRO and META.

## Completed in the 9–10 Nov sessions

- Runtime font resolver (Helvetica Neue / Menlo / Futura) with real weights.
- Wordmark rebuilt: accent bar, Futura Bold `4ntares`, two-tier `@kusic` /
  `REA TECH`.
- Console keystone seams with folded edge lighting.
- Create Vibrato: 158 px strip, 140×120 cells, ≈80 px dials, tighter text bands.
- Contrast tiers applied to header, section, cents and scale labels.
- 22 tooltips + automated audit; every button proven wired.
- HOLD: real momentary control with display freeze and edge-case handling.
- `docs/PARITY.md` §6 rewritten; this tracker created.

## UI correction pass (28 Nov 2026)

- **Retune Speed now turns the way it counts.** The old proxy mapped the dial
  backwards (top = 0), so an upward drag rotated the pointer anticlockwise and
  lowered the number. The dial now uses speed directly: 0 at the bottom, 100 at
  the top, −3…100 in Meta. The pointer, arc, drag and typed entry all agree.
- **Meta Speed** had the same inverted proxy and is fixed the same way
  (−3…200 ms).
- **Meta wordmark centred.** It was positioned from a hard-coded 1280 px centre,
  so it drifted right whenever the window was narrower; it now uses the live
  width.
- **Artist no longer shows a "KEYBOARD EDIT" caption** without the cents /
  bypass / remove grid it labels.
- **Font scale is set in all three layouts** on every paint; Artist and Meta
  previously inherited whatever scale the last Pro paint left behind.
- **Engine selector replaces the AUTO-TUNE / META buttons.** A labelled
  `ENGINE` menu now offers *Auto-Tune* and *MetaTune*. Choosing MetaTune opens
  the MetaTune screen (and its DSP); leaving it returns to the previous
  Artist/Pro layout. The layout menu is Artist/Pro only, so the two concepts no
  longer collide. MetaTune's wordmark is now `metaTune`.
- **KeyFinder gained tempo.** A spectral-flux onset detector, fractional-lag
  autocorrelation and a 0.5 BPM histogram drive a large BPM readout with 1/2,
  1.5x and 2x correction. See `docs/TESTING.md` §3.
- **KeyFinder can analyse audio files.** `LOAD FILE` (or drag-and-drop) scans
  WAV/AIFF/FLAC/MP3/M4A/OGG offline on a worker thread; `LIVE` returns to the
  plug-in input. The editor was rebuilt around a key card, tempo card,
  chromagram and source strip.
- **Knobs are slimmer.** The illuminated band is 6.0 % of the diameter (7.0 %
  compact, 5.2 % for the segmented Meta arc) instead of 9.2–10.5 %, the housing
  ring is 1.82–1.96 R, and the face is slightly larger. Same pointer, gestures
  and parameter mapping.
- **FL Studio 21–2026**: VST3 IDs are unchanged by the rename (derived from
  `REAt` + `Pch1`/`Kfnd`), the installed bundles pass the host-layer test, and
  the manual FL checklist is in `docs/FL-STUDIO.md`.
- Product renamed to **Kusic Auto-Tune Suite** (companion: **Kusic KeyFinder**):
  window/DAW name, CMake product and bundle metadata, in-app wordmark, install
  and packaging scripts. AU/VST3 IDs (`REAt` / `Pch1` / `Kfnd`) are unchanged,
  and the legacy preset, favourites and key-transfer folders are kept so
  existing data survives.
- Self-test: 147 assertions, 0 failed. DSP suite: 396, 0 failed. KeyFinder
  file-analysis suite: 20, 0 failed. Host test: 50, 0 failed (installed AU +
  VST3). *(Counts superseded: current DSP 521, KeyFinder 28.)*

## Nine-agent audit and five fix passes (29 Nov 2026)

Nine read-only audits covered pitch DSP, latency/host integration, the KeyFinder
backend, the Artist/Pro UI, MetaTune, the KeyFinder UI, build/FL/packaging,
docs/test truth, and RT/thread safety. Five sequential fix passes then closed
the findings:

- **Scale masks (high).** Blues, Harmonic Minor, Melodic Minor, Lydian and
  Locrian targeted the wrong pitch classes; all 14 masks are now verified by
  `testScaleMasks()`.
- **Deployment target (critical).** `CMAKE_OSX_DEPLOYMENT_TARGET` was set after
  `project()` and never applied, so the binaries required `minos 27.2`. It is
  now forced to 11.0 before `project()`; built and installed binaries report
  `minos 11.0`.
- **Latency/PSOLA (high).** Reported and actual wet latency now agree across all
  14 ranges (Tenor Live 560/560, Bass Instrument 1652/1652 samples). A stale
  PSOLA ring slot caused a 0.064 discontinuity at one ring wrap; fixed, with
  `testRingWrapContinuity()`.
- **Note Stabilizer (high).** The 280 ms delay is included in published latency
  after every prepare/re-prepare, applied to dry as well as wet, sub-chunked for
  large host blocks, and the buffer no longer replays stale audio on off→on.
- **Tempo (high).** Silent gaps no longer compress the onset timeline (kick-only
  100/120/150/174 BPM now read correctly), and 196–200 BPM no longer collapse to
  100.
- **KeyFinder safety (high).** The analysis job now shares a ref-counted state,
  so a timed-out decoder cannot touch a destroyed processor; `KeyDetector`
  publishes through a seqlock (TSan-clean); the file path uses the A4 reference.
  The file job is a detached `std::thread` owning only that state, so a slow
  read cannot leak a `Thread` object or keep the processor alive.
  Live key/tempo detection now runs on a worker fed by a lock-free mono ring;
  the audio callback only copies samples, so the 96 kHz FFT spike is off the
  audio thread. Two live-worker assertions cover it.
- **UI.** Manual key override sticks, SEND feedback repaints, long file names
  ellipsize, child controls scale at 2×, COPY refuses an empty result, FILE ERROR
  clears when LIVE returns, chroma bars normalise to the tallest bin. The tuner
  got the ON-toggle track fix, REMOVE colour, vibrato capsule inset, centre-meter
  0 position, no stock resize grip, correct keyboard release, engine screen
  follow, Meta panel/strip/bypass/pitch-reference fixes, and the NS-inclusive
  latency readout.
- **Build/docs.** Invalid `AU_CATEGORIES` removed, version is a single `1.2.0`
  constant, signing failures abort install, packaging defaults unified, and the
  test/latency/feature docs were corrected to the real values.

Final counts: **UI 147, DSP 521, KeyFinder 28, host 50, all zero failures**;
ASan/UBSan **147 / 520 (one expected perf-only failure) / 28**, no diagnostics;
both AUs pass `auval`; installed bundles verify strictly and target macOS 11.0.

## Remaining work

1. **Phase 4 (rest)** MetaTune: HeatMaps / Detected Notes, Doubler, tone
   generator, chord-row Hold latches, preset browser, group rail, then Groups
   once transport/lifecycle/tests are specified.
2. **Phase 5** preset folders / Keep My Scale / browser and tooltip toggles —
   part of the MetaTune plan.

## Known limitations

- `SF Pro Text/Display/Mono` are not installed here; the resolver prefers them
  when present and otherwise uses Helvetica Neue / Menlo / Futura.
- The KeyFinder editor has its own offscreen target and screenshots; it is
  rendered at 560×620 and the 448×496 minimum.
- KeyFinder's live key/tempo detection runs on a worker; the audio callback only
  copies mono samples into a lock-free ring. This removes the measured 568 µs
  spike from the audio thread. If the worker falls behind, the oldest samples
  are dropped rather than blocking audio.
- If a file decoder ever hangs, `stopFileAnalysis()` waits up to 5 s, then
  detaches the UI from that job. The detached OS thread owns only its
  ref-counted state and exits when the read returns; no `Thread` object or
  processor reference is leaked, and a late result cannot reappear after
  LIVE/RESET.
- A4 reference changes apply to the next file analysis, not one already running.
- FL Studio 21/2026 and Windows still need a native manual play-through; the
  host-layer and `auval` checks pass.
- No claim of pixel or audio parity with Antares or Slate Digital.
- Release ZIPs are test artefacts until the final acceptance pass is authorised.

## Next task

Review the first MetaTune slice against the reference screenshots and the
remaining-differences list, then decide whether to continue with HeatMaps /
Detected Notes or with the chord-row latches. Groups stay deferred until their
transport is specified.
