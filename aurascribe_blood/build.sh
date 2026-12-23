#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
BLOOD=${BLOOD:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
"$BLOOD" --version | grep 'blood 0.0.19 '
app='build/AuraScribe Blood.app'
bin="$app/Contents/MacOS"
res="$app/Contents/Resources"
lib="$app/Contents/Frameworks"
mkdir -p "$bin" "$res" "$lib"
python3 tools/bind.py --check
python3 tools/adapt.py
cp weights.json "$res/"
runtime=../.aurascribe/blood/runtime
if ! test -f "$runtime/Aura.icns"; then ./tools/stage-runtime.sh; fi
cp "$runtime/Aura.icns" "$res/Aura.icns"
(cd core && "$BLOOD" test && "$BLOOD" build aura --emit staticlib --emit-header ../build/Core.h -o ../build/libAura.a)
frameworks="${SHERPA_LIBS:-$runtime/Frameworks}"
if ! test -f build/sherpa.h; then
  curl -fLsS https://raw.githubusercontent.com/k2-fsa/sherpa-onnx/v1.13.2/sherpa-onnx/c-api/c-api.h -o build/sherpa.h
fi
echo '437b1279047877167d8fadc74a60d47f3df514d703fdac1c1b6851da9bc2fdb4  build/sherpa.h' | shasum -a 256 -c -
cp "$frameworks"/{libonnxruntime.1.24.4,libsherpa-onnx-c-api}.dylib "$lib"
cp ../.aurascribe/tools/aurascribe-transcribe "$bin/transcribe"
cp ../assets/sounds/*.wav "$res"
if test -f ../.aurascribe/tools/AuraScribeMicrophone.pkg; then cp ../.aurascribe/tools/AuraScribeMicrophone.pkg "$res"; fi
export MACOSX_DEPLOYMENT_TARGET=13.0
clang++ -std=c++17 -O2 -Ibuild native/recognize.cpp -L"$lib" -lsherpa-onnx-c-api -Wl,-rpath,@executable_path/../Frameworks -o "$bin/recognize"
source tools/gemma.sh
swiftc -O -whole-module-optimization -module-cache-path /private/tmp/aura-blood-module-cache -import-objc-header build/Core.h native/*.swift build/*Plugin.swift ../macos/Runner/{TextInsertionPolicy,DictationIndicatorPanel}.swift build/libAura.a -o "$bin/AuraBlood"
for item in "$lib"/*.dylib "$bin"/{recognize,transcribe}; do codesign --force --sign - "$item"; done
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
