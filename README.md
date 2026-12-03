# Kusic4ntares - REA Tech Pitch Correction

Real-time autotune VST3/AudioUnit plugin with formant correction, key detection, and PSOLA pitch shifting.

## Features

- Real-time monophonic pitch correction
- Automatic key/scale detection
- Formant-preserving pitch shifting (PSOLA)
- Smooth correction with adjustable speed, strength, and humanize controls
- Customizable note grids for per-note bypass
- Key Finder sub-module for analyzing audio and detecting keys
- Built for macOS (Apple Silicon + Intel universal binary)

## Installation

### Pre-built Plugins

Download the latest release from the [Releases page](https://github.com/kelllar/kusic4ntares/releases).

- **VST3**: Copy `REA Tech Pitch Correction.vst3` to `/Library/Audio/Plug-Ins/VST3/` or `~/Library/Audio/Plug-Ins/VST3/`
- **AudioUnit**: Copy `REA Tech Pitch Correction.component` to `/Library/Audio/Plug-Ins/Components/` or `~/Library/Audio/Plug-Ins/Components/`

### Build from Source

Requirements:
- CMake 3.22+
- C++17 compiler (Xcode Command Line Tools on macOS)
- JUCE framework (run `scripts/bootstrap.sh` to download)

```bash
git clone https://github.com/kelllar/kusic4ntares.git
cd kusic4ntares
scripts/bootstrap.sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Architecture

```
Source/
  dsp/          - Portable DSP core (no JUCE dependency)
    Fft, PitchDetector, Psola, FormantCorrector,
    ScaleTable, TuningEngine, KeyDetector
  keyfinder/    - Key finder standalone sub-plugin
  ui/           - Custom UI components (knobs, scope, keyboard)
  PluginProcessor / PluginEditor - JUCE plugin shell
Tools/          - Offline rendering and test hosts
Tests/          - Unit tests
```

## License

Proprietary. All rights reserved.