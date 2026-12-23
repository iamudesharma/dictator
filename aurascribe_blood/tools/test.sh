#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="$PWD/build/AuraScribe Blood.app"
bin="$app/Contents/MacOS/AuraBlood"
lib="$app/Contents/Frameworks"
codesign --verify --strict --deep "$app"
if otool -L "$bin" | grep -Ei 'Flutter|Dart'; then exit 1; fi
"$bin" --check
bash tools/bridge-test.sh
"$bin" --warm-test
"$bin" --meeting-test
python3 tools/test_stream.py
clang++ -std=c++17 -Ibuild tools/test_live.cpp -L"$lib" -lsherpa-onnx-c-api -Wl,-rpath,"$lib" -o build/test-live
build/test-live ../.aurascribe/benchmarks/memory/fixture.wav "../.aurascribe/blood/tmp/test-$$.wav"
for id in moonshine parakeet_v3; do
  "$bin" --benchmark "$id" ../.aurascribe/benchmarks/memory/fixture.wav
done
if test -f ../.aurascribe/blood/models/whisper/ggml-tiny.en.bin; then
  "$bin" --benchmark tiny.en ../.aurascribe/benchmarks/memory/fixture.wav
fi
if [[ "${1:-}" == --gui ]]; then
  "$bin" --probe
  "$bin" --ui-test
  "$bin" --practice-test
fi
