#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
command -v cmake >/dev/null || { echo 'Install CMake first (https://cmake.org/download/).'; exit 1; }
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3 --target StudioToolzBassline_VST3
bundle=$(find build -type d -name 'Studio Toolz Bassline Sequencer.vst3' -print -quit)
test -n "$bundle"
codesign --force --deep --sign - "$bundle"
mkdir -p dist
ditto -c -k --sequesterRsrc --keepParent "$bundle" dist/StudioToolzBassline-macOS.zip
echo "Built $bundle; archive at dist/StudioToolzBassline-macOS.zip"
