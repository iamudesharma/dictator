#!/bin/bash
# Isolated decoder for the additions in Hex 8c6fd7d8. Keep Flutter and the
# optimized Parakeet worker on their existing transcribe.cpp revision.
set -euo pipefail
cd "$(dirname "$0")/.."
rev=e5570b1e4584eacfb075d245366dc22a940e0f6e
sha=bf3057dfcc8f30fb6a65037429923876ac93822a171c4ad92f56b2a7b1fd0b96
mkdir -p build/hex-models
cd build/hex-models
if [[ ! -f runtime.tar.gz ]]; then
  curl -fsSL "https://codeload.github.com/anomalyco/transcribe.cpp/tar.gz/$rev" -o runtime.tar.gz.part
  echo "$sha  runtime.tar.gz.part" | shasum -a 256 -c -
  mv runtime.tar.gz.part runtime.tar.gz
fi
echo "$sha  runtime.tar.gz" | shasum -a 256 -c -
if [[ ! -d transcribe.cpp-$rev ]]; then tar -xzf runtime.tar.gz; fi
cmake -S "transcribe.cpp-$rev" -B runtime -DCMAKE_BUILD_TYPE=Release \
  -DTRANSCRIBE_BUILD_TESTS=OFF -DTRANSCRIBE_BUILD_EXAMPLES=ON \
  -DTRANSCRIBE_BUILD_SHARED=OFF -DGGML_METAL_EMBED_LIBRARY=ON \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build runtime --target transcribe-cli --parallel 3
