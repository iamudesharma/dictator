#!/bin/bash
# Seed project-local native dependencies. Only selected native frameworks and
# the icon are copied. The Flutter framework and Dart snapshot are excluded.
set -euo pipefail
cd "$(dirname "$0")/.."
source_dir="${1:-../build/macos/Build/Products/Release/AuraScribe.app/Contents}"
dest=../.aurascribe/blood/runtime
mkdir -p "$dest/Frameworks"
for lib in libonnxruntime.1.24.4.dylib libsherpa-onnx-c-api.dylib libGemmaModelConstraintProvider.dylib LiteRtLm.framework LiteRtMetalAccelerator.framework; do
  ditto "$source_dir/Frameworks/$lib" "$dest/Frameworks/$lib"
done
cp "$source_dir/Resources/AppIcon.icns" "$dest/Aura.icns"
