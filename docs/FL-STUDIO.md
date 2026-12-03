# FL Studio compatibility

Kusic Auto-Tune Suite and Kusic KeyFinder ship as standard **VST3** plug-ins.
FL Studio 21 uses the VST3 3.7 interface and FL Studio 2026 uses the same
interface with a newer scanner; both load the same bundle.

## What is verified on this machine

- macOS VST3 bundles build universal (`arm64` + `x86_64`) and are ad-hoc signed.
- The installed bundles load through `juce::AudioPluginFormatManager` — the same
  code path a host uses — including instantiation, stereo bus negotiation,
  latency reporting, audio processing, state save/restore, 10 prepare/release
  cycles, block sizes 1…512, and NaN/Inf recovery.
- The editors open and render offscreen: Pitch Correction 1080×660, KeyFinder
  560×620.
- The VST3 class ID does **not** depend on the product name: it is derived from
  the manufacturer code (`REAt`) and plug-in code (`Pch1` / `Kfnd`). Renaming
  the bundles from “REA Tech” to “Kusic” therefore keeps existing FL projects
  pointing at the same plug-in identity. Keep `PLUGIN_MANUFACTURER_CODE` and
  `PLUGIN_CODE` in `CMakeLists.txt` unchanged for that reason.
- Windows builds are configured for x64 VST3 + Standalone but have not been
  run on Windows in this checkout. See `docs/WINDOWS-BUILD.md`.

## What is not automated here

FL Studio 21 and FL Studio 2026 are installed on this Mac, but they are GUI
applications and were not driven automatically. A final manual check is still
required:

1. `./scripts/install.sh` (macOS) or copy the `.vst3` into
   `C:\Program Files\Common Files\VST3` (Windows).
2. In FL Studio: **Options → Manage plug-ins → Find more plug-ins**, then
   rescan. The names are **Kusic Auto-Tune Suite** and **Kusic KeyFinder**,
   category *Fx*.
3. Insert the tuner on a vocal track, open the editor, and confirm the window
   opens at the design size and resizes with the fixed aspect ratio.
4. Open KeyFinder, click **LOAD FILE**, choose a WAV/MP3/M4A, and confirm the
   key and BPM fill in. Then click **LIVE** and confirm it returns to the
   plug-in input.
5. Switch the tuner's **ENGINE** selector between *Auto-Tune* and *MetaTune* and
   confirm it opens the matching screen and the sound changes character.

## Host notes

- The plug-ins are effects (`Fx`), not generators. KeyFinder passes audio
  through unchanged.
- KeyFinder's **SEND TO AUTO-TUNE** uses a shared transfer file in
  `~/Library/Application Support/REA Tech` (macOS) or
  `%APPDATA%\REA Tech` (Windows). If a host sandbox blocks that folder, use
  **COPY** and paste the key into the tuner.
- Loading an audio file in KeyFinder is offline analysis and does not require
  the transport to run.
- The editors use a fixed aspect ratio; hosts that force a different window
  shape will letterbox rather than stretch.
