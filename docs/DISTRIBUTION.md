# Distribution guide — Kusic Auto-Tune Suite

Updated **28 Nov 2026**. This document is for sharing the plug-in with friends.
It does not publish anything. Read the verdict at the end before sending files.

## 1. What exists now

Confirmed from the actual build tree:

| Platform | Format | Artifact | Status |
|---|---|---|---|
| macOS | AU | `build/Kusic4ntares_artefacts/Release/AU/Kusic Auto-Tune Suite.component` | built, universal (arm64 + x86_64) |
| macOS | VST3 | `build/Kusic4ntares_artefacts/Release/VST3/Kusic Auto-Tune Suite.vst3` | built, universal |
| macOS | Standalone | `build/Kusic4ntares_artefacts/Release/Standalone/Kusic Auto-Tune Suite.app` | built, universal |
| macOS | AU/VST3/Standalone | `build/REATechKeyFinder_artefacts/Release/...` | optional companion, built |
| Windows | VST3 | `build-windows/Kusic4ntares_artefacts/Release/VST3/Kusic Auto-Tune Suite.vst3` | **not built here** — Windows toolchain absent |
| Windows | Standalone | `build-windows/.../Standalone/Kusic Auto-Tune Suite.exe` | **not built here** |
| Windows | AU | — | does not exist on Windows |

- macOS minimum: **11.0** in the source (`CMAKE_OSX_DEPLOYMENT_TARGET` set
  before `project()`). The currently installed/packaged binaries predate that
  fix and report `minos 27.2`; they must be rebuilt before sharing.
- macOS architectures: **arm64 + x86_64** (verified with `lipo`).
- Windows target: **x64 only** in the prepared script. ARM64 is not validated.
- Formats are VST3 and AU on macOS; VST3 on Windows.
- A preview macOS ZIP was produced earlier (see §6). It is the **old REA Tech
  build**, not a Kusic package, and is not a public release; regenerate it with
  `package-macos.sh` after the deployment-target rebuild.

## 2. ELI5 — what a plug-in is

A plug-in is a **folder that looks like one file** (a "bundle"). Your DAW opens
that folder and runs the audio code inside it. You do not double-click a `.vst3`
or `.component` to launch it. You copy it into a folder the DAW scans, restart
or rescan the DAW, and it appears in the plug-in list.

- **VST3** works on both Mac and Windows in compatible DAWs. This is the common
  file to share.
- **AU (Audio Unit)** is Mac-only and used by Logic Pro/GarageBand and some
  other Mac hosts.
- **Standalone** is a normal app for testing without a DAW.

## 3. macOS installation

Send the **ZIP**, not the bare bundle. A ZIP preserves the bundle structure and
signature. After unzipping:

- AU: copy `Pitch Correction/AU/Kusic Auto-Tune Suite.component` to
  `~/Library/Audio/Plug-Ins/Components/` (or `/Library/...` with admin rights).
- VST3: copy `Pitch Correction/VST3/Kusic Auto-Tune Suite.vst3` to
  `~/Library/Audio/Plug-Ins/VST3/` (or `/Library/...`).
- Standalone: drag `Pitch Correction/Standalone/Kusic Auto-Tune Suite.app`
  to Applications.
- KeyFinder is optional; install its AU/VST3 the same way.

Restart the DAW. If it does not appear:

- Ableton: Preferences → Plug-ins → Rescan (Option for full rescan).
- FL Studio: Options → Manage plug-ins → Find more plug-ins.
- Cubase: Studio → VST Plug-in Manager → Update.
- REAPER: Preferences → Plug-ins → VST → Re-scan.
- Logic/GarageBand: restart; macOS updates the AU list.

Test the AU:

```sh
auval -v aufx Pch1 REAt
```

Uninstall: quit the DAW, delete the bundles/app. User presets live in
`~/Library/Application Support/Kusic Audio/kusic 4ntares/Presets` and
`~/Library/Application Support/REA Tech/Pitch Correction` (legacy favourites path).

## 4. Windows installation

Windows uses **VST3 only**; AU is Mac-only.

- Copy `Pitch Correction/Kusic Auto-Tune Suite.vst3` to
  `C:\Program Files\Common Files\VST3\` (or
  `%LOCALAPPDATA%\Programs\Common\VST3\` without admin rights).
- The standalone `.exe` can go anywhere.
- Restart/rescan the DAW (Ableton, FL Studio, Cubase, REAPER paths are listed in
  `distribution/README-Windows.txt`).
- If Windows reports missing `VCRUNTIME140.dll` / `MSVCP140.dll`, install the
  official Microsoft Visual C++ 2015–2022 Redistributable (x64).
- Uninstall by deleting the `.vst3` and `.exe`; presets live under
  `%APPDATA%\Kusic Audio\kusic 4ntares\Presets` and
  `%APPDATA%\REA Tech\Pitch Correction` (legacy favourites path).

## 5. Signing and macOS security

Current macOS build: **ad-hoc signed**, no Developer ID, no notarization.
Confirmed with `codesign -dv` (`Signature=adhoc`, no TeamIdentifier).
Current Windows build: unsigned; no Authenticode certificate configured.

Practical difference:

- **On your own Mac** the locally built/installed copies work. `auval` passes.
- **Sending to a friend** means the file is quarantined when downloaded. The
  standalone app may show "unidentified developer"; the friend can use
  right-click → Open or System Settings → Privacy & Security → Open Anyway.
  Some DAWs may refuse an un-notarized AU/VST3. Do not tell friends to disable
  Gatekeeper system-wide.
- **Proper distribution** requires an Apple Developer ID Application
  certificate, hardened runtime, notarization and stapling. A Developer ID is
  not present in this repo. The exact next step is to enroll in the Apple
  Developer Program, create a Developer ID certificate, sign with
  `CODESIGN_IDENTITY`, then notarize with `notarytool` and staple.

The packaged ZIP is local and ad-hoc signed so it can be tested on this Mac;
it is not notarized.

## 6. Packaging

Both packagers take a slim switch so a friend can get the tuner alone:

- `scripts/package-macos.sh` — stages the AU/VST3/Standalone, re-strips Finder
  metadata, ad-hoc re-signs, verifies with `codesign --verify --deep --strict`,
  zips and prints SHA-256.
  - `--slim` leaves KeyFinder out (22 MB instead of 42 MB).
  - `--with-windows <staged folder>` adds a real Windows build to the same ZIP
    and names it `-macOS+Windows-`. It refuses to run if the folder contains no
    built `.vst3`/`.exe` above 1 MB, so it cannot silently ship an empty shell.
- `scripts/package-windows.ps1` — builds with Visual Studio 2022 x64, stages
  VST3/standalone, zips and prints SHA-256. `-Slim` skips KeyFinder.
  **Not executed here**; run on Windows and validate before sharing.

Produced locally on 11 Nov 2026 (ad-hoc signed, no notarization) and collected
in `dist/UPLOAD/`:

```
REA-Tech-Pitch-Correction-1.2.0-macOS.zip   27 MB  (old REA Tech build)
REA-Tech-Pitch-Correction-1.2.0-Showcase.pdf      (old REA Tech showcase)
FRIEND-MESSAGE.txt                                (paste-ready message)
```

**These are the previous REA Tech build, not a Kusic package.** No
`Kusic-Auto-Tune-Suite-1.2.0-macOS.zip` exists yet: the old ZIP was built before
the deployment-target fix, so its binaries still report `minos 27.2` and must
not be sent. After the rebuild and install step, make the current package with:

```sh
./scripts/package-macos.sh            # or: --slim / --no-standalone
```

That writes `dist/Kusic-Auto-Tune-Suite-1.2.0-macOS.zip` (plus a `.sha256`) and
is the only ZIP that should be uploaded. The old `REA-Tech-*` files stay in
`dist/UPLOAD/` until someone deliberately replaces them; regeneration is not
done by this documentation pass.

The ZIP layout is `Pitch Correction/` plus optional `KeyFinder/`, each with
AU/VST3 (and Standalone unless `--no-standalone`), the macOS README,
third-party notices, the JUCE licence text, the licensing-pending note and
VERSION. No source, build caches or screenshots. Each staged bundle is re-signed
and checked with `codesign --verify --deep --strict`; `lipo -archs` reports
`x86_64 arm64`. The combined-platform ZIP additionally carries a top-level
`README.txt` and `Windows/`.

Older variants (with standalone, and the tuner-only slim build) are reproducible
with `./scripts/package-macos.sh`, `--slim` and `--no-standalone`; they are kept
in `dist/legacy/` for reference only.

Making one archive for both platforms, once a Windows build is validated:

1. On Windows: `powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1`
   (add `-Slim` to match) and check the dist folder it prints.
2. Copy that staged folder to the Mac.
3. On the Mac: `./scripts/package-macos.sh --with-windows /path/to/folder`
   (add `--slim` to match). The result is a single
   `Kusic-Auto-Tune-Suite-1.2.0-macOS+Windows.zip` (same naming scheme) with a top-level `README.txt`
   that tells each friend which half to open.

The READMEs inside the packages are written for non-technical friends: what a
plug-in is, which file their app needs, where to copy it, what to do when macOS
warns, and how to remove it. Technical and licence details stay in
`THIRD-PARTY-NOTICES.txt`, `LICENSING-PENDING.txt` and this document.

Windows package name when built:
`Kusic-Auto-Tune-Suite-Windows-x64-1.2.0-PREVIEW.zip` (`-Slim` appended for the
tuner-only build). Nothing has been uploaded or published; both scripts only
write into `dist/` on this machine.

## 7. Licensing and redistribution

**No project LICENSE file exists.** The binary cannot be treated as freely
redistributable until one of these is chosen:

1. A valid **commercial JUCE licence** for the product, or
2. **AGPLv3 compliance**: include the JUCE AGPL licence and offer the complete
   corresponding source to every recipient.

The current `THIRD-PARTY-NOTICES.txt` explains this but is not a licence grant.
`LICENSING-PENDING.txt` flags the decision. The product name and interface are
independent and contain no Antares assets or logos, but visual trade-dress
similarity should get a short legal review before public commercial release.

## 8. Verdict

| Category | Verdict | Why |
|---|---|---|
| Personal use on this Mac | **Ready after rebuild** | Builds, installs, passes DSP/UI/host tests, AU validates; the last packaged build predates the deployment-target fix (`minos 27.2`), so rebuild/repackage before relying on it |
| Sharing with a small group | **Not yet** | Ad-hoc/unsigned, not notarized; JUCE/project licence unresolved; Windows build not tested; current `dist/UPLOAD` ZIP is the old REA Tech build |
| Public distribution | **Not ready** | No Developer ID/notarization, no Windows-signed build, no project licence, no installer |
| macOS release build | **Needs re-verification** | Deployment target moved to 11.0 before `project()`; rebuild and re-check `vtool -show-build` (expect `minos 11.0`) before calling it verified |
| Windows release build | **Pending** | CMake/scripts prepared; no Windows compiler or runtime validation in this environment |
| Cross-platform state | **Designed to be compatible** | Same APVTS parameter IDs/XML; not yet exercised on Windows |

## 9. Smallest safe next steps

1. Decide the JUCE/project licence route and add the matching LICENSE/NOTICE.
2. Get an Apple Developer ID certificate; sign and notarize the macOS ZIP.
3. Build on a real Windows x64 machine with VS 2022, run the host test, then
   sign the Windows VST3 with Authenticode if desired.
4. Send friends the platform ZIP and the one-paragraph install path for their
   DAW. Until then, use the macOS preview only for local testing.
