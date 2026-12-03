# Auto-Tune Mode — Prioritized Improvement Plan

Phase 1 deliverable. Nothing here is implemented. Each item lists benefit, dependencies,
regression risk and the acceptance test.

## P0 — Correctness and stability

| # | Change | Benefit | Depends on | Risk | Acceptance test |
|---|---|---|---|---|---|
| P0-1 | **Classic mode must disable Flex-Tune** (documented Antares behaviour) | Removes a real behavioural divergence; Classic currently still honours Flex | none | Low — gate one term in the engine | Set Classic, Flex 100, detuned note → output snaps as if Flex 0 |
| P0-2 | **Tracking default 45 → 50** (documented default) | Matches the reference out of the box | none | Very low | Parameter default reads 50 |
| P0-3 | **⌥-click reset** on knobs (reference gesture) | Completes the reset behaviour; double-click already works | none | Low | ⌥-click restores the default |
| P0-4 | **⌘-drag fine adjustment** | Reference interaction; currently a single sensitivity | none | Low | ⌘-drag moves ~10× slower |
| P0-5 | Guard the numeric editor against shortcuts | Already done for ⌘Z; extend to all editor keys | none | Very low | Typing "1" in a value does not trigger a shortcut |

## P1 — Reference accuracy

| # | Change | Benefit | Depends on | Risk | Acceptance test |
|---|---|---|---|---|---|
| P1-1 | **Console edges as angled panels** | The last structural difference from the reference | none | Medium — path drawing only | Screenshot compare at 1× |
| P1-2 | **Natural Vibrato shows one decimal** (−3.0) | Matches the reference readout | P1-6 (step) | Low | Readout shows −3.0 |
| P1-3 | **Label size 9.5 → 10 px**, keep values 11 px | Less cramped, closer to the reference | none | Low | No overlap (audit) |
| P1-4 | **Logo spacing**: more air between the mark and `ntares`, `@kusic` aligned to the word | Professional lockup | none | Low | 2× screenshot, no clipping |
| P1-5 | **Keyboard labels only on C keys** | Matches the reference's calmer keyboard | none | Low | Screenshot |
| P1-6 | **Vibrato step 1 → 0.5** (to allow −3.0) | Truthful decimal display | none | Low | Param accepts −3.5 |

## P2 — Functional completeness

| # | Change | Benefit | Depends on | Risk | Acceptance test |
|---|---|---|---|---|---|
| P2-1 | **Detune cents/Hz toggle** | Reference exposes cents; ours only Hz | none | Low | 432 Hz shows −31.8 ct |
| P2-2 | **Single ADVANCED toggle** instead of EDIT/SCOPE/ADVANCED tabs | Closer to the reference's VIEW control | none | Low | Toggle reveals the panel |
| P2-3 | **Preset folders** | Reference organises presets in folders | state layer | Medium | Folder save/load |
| P2-4 | **Keep My Scale** on preset load | Reference feature | P2-3 | Low | Scale survives a preset load |

## P3 — Professional refinement

| # | Change | Benefit | Depends on | Risk | Acceptance test |
|---|---|---|---|---|---|
| P3-1 | Sub-pixel alignment pass on all header controls | Crisper at Retina | P1-3 | Low | 2× screenshot |
| P3-2 | Hover states on buttons | Feels finished | none | Low | Visual |
| P3-3 | Tooltip coverage audit | Discoverability | none | Low | Every control has one |
| P3-4 | Status line wording pass | Clearer feedback | none | Low | Visual |

## Out of scope (documented, not faked)

Graph mode, time correction, ARA2, 4-part Harmony Player. These need engine work that this
phase does not cover; no buttons will be added for them.

## Sequencing

1. P0-1 … P0-5 (one build, one test run)
2. P1-6 → P1-2 (vibrato precision)
3. P1-3, P1-4, P1-5 (typography, logo, keyboard)
4. P1-1 (console geometry — most visual risk, done alone)
5. P2 items as approved

## Acceptance gate for Phase 2

- Every P0 and P1 item implemented and tested.
- No regression in the 357 DSP / 80 self / 50 host assertions or `auval`.
- Fresh 1× and 2× screenshots of the compiled plugin.
- `docs/PARITY.md` updated with what is verified, what is approximate, what is absent.
