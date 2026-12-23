#!/bin/bash
set -eu
mkdir -p {inference,whisper,sherpa,parrot,voice}/vendor
cp -f ../aurascribe_blood/build/sherpa.h sherpa/vendor/
cp -f ../.aurascribe/blood/runtime/Frameworks/{libsherpa-onnx-c-api,libonnxruntime.1.24.4}.dylib sherpa/vendor/
cp -f ../.reference/transcribe.cpp/include/transcribe.h inference/vendor/
base=../.aurascribe/tools/transcribe-build
cp -f "$base"/src/libtranscribe.a "$base"/ggml/src/{libggml,libggml-base,libggml-cpu,ggml-metal/libggml-metal}.a inference/vendor/
cp -f /opt/homebrew/include/{whisper,ggml*,gguf}.h whisper/vendor/
cp -f /opt/homebrew/lib/{libwhisper,libggml}.dylib whisper/vendor/
for d in inference whisper sherpa; do cp bench.h "$d/vendor/"; done
if test -f build/pk/libparakeet.dylib; then cp -f build/pk/libparakeet.dylib parrot/vendor/; fi
if test -d build/moon; then cp -f build/moon/moonshine_voice/*.dylib voice/vendor/; fi
