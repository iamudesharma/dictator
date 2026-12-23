#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
B=${B:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
"$B" --version |grep '0.0.19 '
app="build/AuraScribe Native.app"
bin="$app/Contents/MacOS"
res="$app/Contents/Resources"
lib="$app/Contents/Frameworks"
# Keep any old full-runtime bundle out of the local dictation build.
if [[ -e "$bin/gemma" || -d "$lib/LiteRtLm.framework" ]]; then
  if [[ ${1:-} == fast ]]; then echo 'Run a full build to update the runtime.' >&2; exit 1; fi
  archive=$(mktemp -d build/previous.XXXXXXXX)
  mv "$app" "$archive/previous.bundle"
fi
mkdir -p "$bin" "$res" "$lib"
(cd core; "$B" test; "$B" build aura --emit staticlib --emit-header ../build/Core.h -o ../build/libAura.a)
frameworks=../.aurascribe/blood/runtime/Frameworks
if [[ ${1:-} != fast ]]; then
cp native/{engine.h,sherpa.h} build/
cp ../.aurascribe/blood/runtime/Aura.icns "$res/"
cp "$frameworks"/{libonnxruntime.1.24.4,libsherpa-onnx-c-api}.dylib "$lib"
cp ../.aurascribe/tools/aurascribe-transcribe "$bin/transcribe"
cp ../assets/sounds/*.wav "$res"
source tools/workers.sh
if test -f ../.aurascribe/tools/AuraScribeMicrophone.pkg; then cp ../.aurascribe/tools/AuraScribeMicrophone.pkg "$res"; fi
export MACOSX_DEPLOYMENT_TARGET=15.0
clang++ -std=c++17 -O2 native/recognize.cpp -L"$lib" -lsherpa-onnx-c-api -Wl,-rpath,@executable_path/../Frameworks -o "$bin/recognize"

for item in "$lib"/*.dylib "$bin"/{recognize,transcribe}; do codesign --force --sign - "$item"; done
fi
bash tools/hex_runtime.sh
cp build/hex-models/runtime/bin/transcribe-cli "$bin/transcribe-hex"
codesign --force --sign - "$bin/transcribe-hex"
cp build/hex-models/transcribe.cpp-e5570b1e4584eacfb075d245366dc22a940e0f6e/THIRD-PARTY-LICENSES.md "$res/Hex-runtime-notices.md"
cp ../THIRD_PARTY_NOTICES.md "$res/"
mkdir -p "$res/notices"
cp notices/*.txt "$res/notices/"
python3 tools/catalog.py "$res"
cp Info.plist "$app/Contents/"
python3 tools/abi.py >build/Selectors.h
clang -fobjc-arc -fblocks -O2 -mmacosx-version-min=15.0 -Ibuild native/main.m build/libAura.a -framework Cocoa -framework Carbon -framework Speech -framework AVFoundation -framework CoreAudio -framework AudioToolbox -framework Security -framework ServiceManagement -framework ApplicationServices -framework Vision -framework ScreenCaptureKit -framework CoreMedia -framework ImageIO -o "$bin/AuraNative"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
if otool -L "$bin/AuraNative"|grep -Ei 'libswift|Flutter|Dart'; then exit 1; fi
# Never check from the app or the dictation path. Offline builds remain usable.
if [[ ${1:-} != fast && ${AURA_OFFLINE:-0} != 1 ]]; then
  python3 tools/check_versions.py --cached || echo 'Keeping local dependency pins.'
fi
