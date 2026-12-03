#!/bin/sh
# Fetches the only external dependency (JUCE) into .tooling/JUCE.
set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
JUCE_DIR="$ROOT/.tooling/JUCE"
JUCE_TAG="8.0.10"

if [ -f "$JUCE_DIR/CMakeLists.txt" ]; then
    echo "JUCE already present at $JUCE_DIR"
    exit 0
fi

command -v git >/dev/null 2>&1 || { echo "git is required"; exit 1; }

mkdir -p "$ROOT/.tooling"
echo "Cloning JUCE $JUCE_TAG (about 100 MB)..."
git clone --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git "$JUCE_DIR"

echo "Done. Next:"
echo "  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release"
echo "  cmake --build build -j 8"
