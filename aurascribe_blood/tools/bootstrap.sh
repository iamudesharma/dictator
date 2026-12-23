#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
root=/private/tmp/aurascribe-blood-sdk
version=0.0.19
compiler="$root/toolchains/v$version/blood"
if ! test -x "$compiler"; then
    mkdir -p build
    curl -fsSL https://raw.githubusercontent.com/anomalyco/blood/2859bbc3f8f252223229d5cda9c4ebebc089e7b2/tools/install/install.sh -o build/install.sh
    echo "2e2c0e901fda87443130bc45e69678974c581a466e645b441b3dc0d0dfe44ab8  build/install.sh" | shasum -a 256 -c -
    sh build/install.sh --root "$root" --version "$version" --no-default
fi
test "$(cat "$root/toolchains/v$version/.archive-sha256")" = 7cbb55dae59d7224e2d1fb1c6a204a4d360105c258f7a8a0e463637ced922128
(cd core && "$compiler" pkg fetch)
