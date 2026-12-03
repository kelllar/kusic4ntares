# Windows build and portability notes

Updated **28 Nov 2026**. No Windows build has been produced in this
environment. Everything below is either an audited source fact or an explicit
pending item.

## 1. Audit result

| Area | Finding | Action |
|---|---|---|
| CMake formats | `FORMATS AU VST3 Standalone` unconditionally; AU does not exist on Windows | `K4_PLUGIN_FORMATS` now `AU VST3 Standalone` on Apple, `VST3 Standalone` elsewhere |
| Compiler flags | `-O3 -ffast-math` applied to `k4_dsp` on every platform | already guarded by `if(APPLE)`; MSVC Release uses its own `/O2` |
| Code signing hook | `scripts/sign-one.sh` POST_BUILD ran on every platform | already guarded by `if(APPLE)`; no signing on Windows yet |
| Application data path | Three helpers appended `"Application Support"` unconditionally, which is wrong on Windows (`%APPDATA%\Application Support\...`) | macOS keeps the suffix, other platforms use `%APPDATA%` directly |
| Host integration test | Only looked in `~/Library/Audio/Plug-Ins` and always enabled `JUCE_PLUGINHOST_AU` | Windows looks in `%LOCALAPPDATA%\Programs\Common\VST3` and `%ProgramFiles%\Common Files\VST3`; AU host code is Apple-only |
| macOS-only APIs | grep for `__APPLE__`, `JUCE_MAC`, `AudioToolbox`, `CoreFoundation`, `AppKit`, `NS*` across `Source/`, `Tools/`, `Tests/` | none found; DSP and UI are JUCE-portable |
| Fonts | Families are discovered at runtime (`Font::findAllTypefaceNames`) with a default-sans fallback | portable; no bundled font files |
| Icons | `ICON_BIG` / `ICON_SMALL` PNGs | used by JUCE where supported; Windows standalone gets the default icon |
| Version | CMake project and both plug-in targets | now `1.2.0` |

Resulting application-data locations:

- macOS: `~/Library/Application Support/Kusic Audio/kusic 4ntares/Presets`,
  `~/Library/Application Support/REA Tech/Pitch Correction/favourites.txt` (legacy),
  `~/Library/Application Support/REA Tech/keytransfer.txt` (legacy)
- Windows: `%APPDATA%\Kusic Audio\kusic 4ntares\Presets`,
  `%APPDATA%\REA Tech\Pitch Correction\favourites.txt` (legacy),
  `%APPDATA%\REA Tech\keytransfer.txt` (legacy)

## 2. Build on Windows (procedure, unexecuted here)

Requirements: Windows 10/11 x64, Visual Studio 2022 with "Desktop development
with C++", CMake 3.22 or newer, and JUCE at `.tooling\JUCE` (run
`scripts\bootstrap.sh` from Git Bash, or pass `-DJUCE_PATH=...`).

```powershell
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64
cmake --build build-windows --config Release -j 8
```

Artifacts, mirroring the macOS layout:

```
build-windows\Kusic4ntares_artefacts\Release\VST3\Kusic Auto-Tune Suite.vst3
build-windows\Kusic4ntares_artefacts\Release\Standalone\Kusic Auto-Tune Suite.exe
build-windows\REATechKeyFinder_artefacts\Release\VST3\Kusic KeyFinder.vst3
build-windows\REATechKeyFinder_artefacts\Release\Standalone\Kusic KeyFinder.exe
```

There is no AU target on Windows by design.

## 3. Test on Windows

1. Copy the VST3 bundles into `%LOCALAPPDATA%\Programs\Common\VST3\` (or the
   system `C:\Program Files\Common Files\VST3\`).
2. Build and run the offline suite and the host test:

```powershell
build-windows\Kusic4ntaresTests_artefacts\Release\Kusic4ntaresTests.exe
build-windows\kusic4ntares-ui-snapshot_artefacts\Release\kusic4ntares-ui-snapshot.exe --selftest
build-windows\kusic4ntares-plugin-test_artefacts\Release\kusic4ntares-plugin-test.exe
```

Expected baseline (macOS numbers, to be re-established on Windows): DSP 521,
self-test 147, KeyFinder 28, host 50, all zero failures.

3. Open the standalone, select an input device, confirm audio and that the
   editor repaints at 1080×660 (the host-test size) and at the minimum size.
4. Load the VST3 in a real DAW and confirm automation, state save/restore and
   editor resize.

## 4. Packaging

`scripts/package-windows.ps1` builds, stages VST3 + standalone, copies the
notices and writes SHA-256. `-Slim` omits KeyFinder. It has **not** been
executed. Run it only after step 3 passes.

One archive for both platforms: copy the staged Windows folder to the Mac and
run `./scripts/package-macos.sh --with-windows <folder>` (add `--slim` to match
`-Slim`). The script rejects a folder with no real `.vst3`/`.exe` above 1 MB, so
an unbuilt Windows side can never end up inside a "both platforms" ZIP. The
combined ZIP gets a top-level `README.txt` pointing Mac and Windows users at
their own README.

## 5. Known gaps before a Windows release

| Item | State |
|---|---|
| Native Windows build | not performed |
| Windows runtime / DAW load | not performed |
| Authenticode signing | no certificate configured |
| Installer (MSI/Inno/EXE) | none; ZIP only |
| ARM64 Windows | not targeted; build script is x64 only |
| MSVC runtime | default dynamic runtime likely; document or switch to static `/MT` for a self-contained ZIP |
| JUCE licence route | unresolved, same as macOS |

## 6. Rule

Do not state that a Windows build exists, loads, or passes tests until the
commands above have been run on a Windows machine and the output is recorded in
`docs/PHASE-STATUS.md`.
