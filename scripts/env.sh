#!/bin/sh
# Adds the project-local toolchain (Node for the REA research workflow, CMake
# for the build) to PATH without touching the system installation.
#
#   . ./scripts/env.sh
#
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PATH="$ROOT/.tooling/node/bin:$ROOT/.tooling/npm-global/bin:$ROOT/.tooling/py/bin:$PATH"
export PYTHONPATH="$ROOT/.tooling/py"
export CMAKE="$ROOT/.tooling/py/bin/cmake"
