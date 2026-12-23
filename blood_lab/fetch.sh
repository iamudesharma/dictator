#!/bin/bash
# Optional dependencies for the negative loader tests only. No models.
set -euo pipefail
mkdir -p build
rev=01abde80dd018570f7590bf59fcb46a495e8c0c2
if ! test -e build/parakeet; then
  git init -q build/parakeet
  git -C build/parakeet remote add origin https://github.com/mudler/parakeet.cpp
  git -C build/parakeet fetch --depth 1 origin "$rev"
  git -C build/parakeet checkout --detach FETCH_HEAD
fi
test "$(git -C build/parakeet rev-parse HEAD)" = "$rev"
git -C build/parakeet submodule update --init --depth 1 third_party/ggml
bash parakeet.sh
if ! test -f build/moon.whl; then
  curl -fsSL https://files.pythonhosted.org/packages/25/ad/91ef5908f592faff47dd4e03073b3eb073ce88f984f6bc86031e02057a69/moonshine_voice-0.1.6-py3-none-macosx_15_0_arm64.whl -o build/moon.whl
fi
echo "71f0fa9d0b01fa317f86a85e846e9faa247be985f92b50970817dd999e400ff4  build/moon.whl" | shasum -a 256 -c -
unzip -oq build/moon.whl 'moonshine_voice/*.dylib' -d build/moon
