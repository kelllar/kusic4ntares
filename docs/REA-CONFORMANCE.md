# REA conformance record

## What "REA certified" means

**There is no REA certification program.** REA (Reverse Engineer Anything) is an
MIT-licensed tool, not a certification body, and it does not issue marks, badges
or approvals. Anyone claiming an "REA certified" product is inventing the term.

What REA *does* define is a workflow and an **Evidence contract**: every finding
carries an ID, a provider, a confidence level, an authority, its limitations and
links to its parent records, and bundles can be validated against that contract.

So this document records **conformance to REA's documented workflow and Evidence
contract**, with the artifacts to prove it. It is not a certification and does
not claim to be one.

---

## 1. Tool identity

| Item | Value |
| --- | --- |
| Canonical repository | `https://github.com/morluto/rea` |
| Release | `rea-agents-6.8.0` (latest tag on the releases page) |
| Source clone | `99db80a1` (main, 2026-11-07) |
| CLI version | `rea@6.8.0` |
| Licence | MIT (verified in the clone's `LICENSE`) |
| Runtime | Node.js **v24.22.2** (project-local, `.tooling/node`) |
| MCP tool catalog | 229 tools, digest `a98940ba…` |

The README's own warning was followed: only `morluto/rea`, `rea.tools` and the
`rea-agents` npm package are treated as official, and the clone's `README.md`
was checked against that statement before use.

## 2. Setup status

`rea setup --yes --client opencode` was applied on 2026-11-06:

| Action | Result |
| --- | --- |
| MCP registration for OpenCode | `aligned` in `~/.config/opencode/opencode.jsonc` |
| Bundled REA skill | installed to `~/.agents/skills/reverse-engineer-anything` (`aligned`) |
| Backup | `opencode.jsonc.rea.backup` plus a timestamped copy |

The MCP **tools are not live in the session that performed the setup** — REA's
own guidance is explicit that an aligned registration with no tools in the active
session needs a client restart, and that `doctor` cannot prove the current agent
has connected. Restart OpenCode to expose them. Until then the CLI is used, which
REA documents as the same workflows and Evidence contracts.

## 3. Runtime conformance

`rea doctor` initially reported the runtime as **unsupported**:

```
node  ok=false  22.20.0
      "Install Node.js 22.x (>=22.23.4), 24.x (>=24.22.1), or 26.12.1+."
```

The project-local Node was upgraded to **24.22.2**, after which:

```
node  ok=true   24.22.2
host  ok=true   26.6.2
```

Full output: `research/canonical/doctor.json`.

Remaining `ok=false` entries and why they are expected:

| Check | Status | Reason |
| --- | --- | --- |
| hopper / ghidra / ida / jadx / kuna | missing | No native analysis engine is installed, and none was installed without approval. |
| skill identity, agent registrations | config drift | `rea setup` rewrites the user's global agent config and requires an agent restart; the CLI was used instead, which REA documents as the equivalent path. |
| `live_server` | unknown | No MCP session is attached in this environment. |

## 4. Workflow performed

| Step | Command | Result |
| --- | --- | --- |
| Verify the repo | `git log -1`, `README.md` cross-check | canonical source confirmed |
| Environment audit | `rea doctor --json` | runtime defect found and fixed |
| Target observation | `rea inspect-web-page <cdp> <target> --include-accessibility-text` | Evidence `ev_0c5d8953…` |
| Artifact inspection | `rea inspect-artifact <app> --detail summary --evidence_output` | bundle `ev_54966641…` + view |
| Artifact inspection | `rea inspect-artifact <vst3 mach-o> --detail summary --evidence_output` | bundle `ev_4cb646b3…` + view |
| Canonical export | `rea evidence-export <bundle> <out> --overwrite` | validated, 2 records each |
| Bundle import | `rea evidence-import <canonical>` | `imported: 2, unknowns_added: 0` |

### Evidence artifacts

| File | Evidence ID | Records | Import result |
| --- | --- | --- | --- |
| `research/canonical/app-bundle-canonical.json` | `ev_fcf9f590…` | 2 | 2 imported, 0 unknowns |
| `research/canonical/vst3-binary-canonical.json` | `ev_c520c021…` | 2 | 2 imported, 0 unknowns |
| `research/evidence/antares-advanced-page.json` | `ev_0c5d8953…` | 1 (record, not bundle) | n/a |

The web-page capture is a single Evidence *record*. REA requires a session
bundle (`export_evidence_bundle` over MCP) to canonicalise it, and that needs an
attached MCP client. It is retained as-is rather than padded into a fake bundle.

## 5. What REA independently confirmed about the build

REA's artifact inspector — not this project's own tooling — reported:

| Fact | Value |
| --- | --- |
| Root format | `mach-o-universal` |
| Root SHA-256 | `d0fb93c4697b9e7d9c6911b687777dc770401dd978bdc69bb7219b1f543c2c65` |
| App bundle SHA-256 | `71ec4f0e43cd5e2d635107181f7c7e6af73646794b5ad2a5fa82a05483e19816` |
| Coverage status | `complete-within-substeps` |
| Authority | `shipped-artifact` |
| Confidence | `derived` |

The `mach-o-universal` verdict is third-party confirmation of the arm64 + x86_64
build, independent of `lipo`.

## 6. Evidence contract conformance

Every record in the canonical bundles carries the fields REA requires:

| Field | Present |
| --- | --- |
| `evidence_id` | yes, SHA-256 derived |
| `provider` | yes (`rea-analysis-view` v1, `rea-artifact-inventory`) |
| `predicate_type` | yes (`rea.analysis-view`, `rea.artifact-inventory`) |
| `operation` | yes |
| `parameters` | yes, including `parent_evidence_id` |
| `confidence` | yes (`derived`) |
| `authority` | yes (`shipped-artifact`) |
| `limitations` | yes, explicit |
| `locations` | yes, absolute artifact paths |
| `evidence_links` | yes, parent IDs |

No record asserts more than its provider observed. The `inspect_artifact`
limitation is carried verbatim: *"Inspection derives bounded static hypotheses
and next probes; it does not execute the artifact or claim format-specific
semantics."*

## 7. Where REA does and does not apply here

The installed skill states the routing rule directly:

> *"Use REA when a claim depends on a shipped binary or package, decompilation,
> requested runtime evidence, or comparison with behavior not established by
> available source. **For ordinary analysis of a complete source repository, use
> normal repository tools and do not run REA readiness or provider commands.**"*

Applied honestly to this project:

| Target | REA applies? | Why |
| --- | --- | --- |
| `kusic4ntares` source tree | **No** | Complete source. The skill says not to use REA for this. |
| Our built AU / VST3 / app | **Yes** | Shipped artifacts. Used: `inspect-artifact`, canonical Evidence bundles, validated. |
| Auto-Tune Advanced binary | **Yes in principle** | It is a shipped binary — but no licensed copy exists here, so it could not be analysed. |

So REA was used correctly on the one target where it legitimately applies (our
own shipped artifacts), and deliberately **not** used on the source repository,
because its own instructions say not to.

## 8. What this does **not** certify

* **Not a certification.** REA issues none.
* **No binary analysis of the reference product.** No licensed Auto-Tune copy
  exists here and no Hopper/Ghidra/IDA/Kuna is installed, so the reference was
  studied only through its public documentation. `docs/RESEARCH.md` tags every
  finding SEEN / INFERRED / UNKNOWN accordingly.
* **No MCP session.** The CLI exposes the same workflows and Evidence contracts,
  but MCP-only operations (`export_evidence_bundle`, retained-evidence sessions)
  were unavailable.
* **No audio-identical claim.** See `docs/PARITY.md`.

## 9. Reproduce

```sh
cd kusic4ntares
. ./scripts/env.sh                 # project-local Node 24 + CMake
rea --version                      # 6.8.0

# one-time agent integration (writes a backup, needs a client restart)
rea setup --client opencode --dry-run --json
rea setup --yes --client opencode

rea doctor --json

# inspect the built artifacts and emit canonical Evidence bundles
rea inspect-artifact "build/Kusic4ntares_artefacts/Release/Standalone/@kusic 4ntares.app" \
    --detail summary --evidence_output /tmp/app.json --json

rea evidence-export /tmp/app.json /tmp/app-canonical.json --overwrite
rea evidence-import /tmp/app-canonical.json
```
