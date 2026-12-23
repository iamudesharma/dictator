#!/bin/bash
set -eu
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
B=${B:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
cd "$1"
"$B" build "$2.main" -o "../build/$1"
if [[ "$1" == sherpa || "$1" == voice || "$1" == parrot ]]; then
    install_name_tool -add_rpath "@executable_path/../$1/vendor" "../build/$1"
    codesign --force --sign - "../build/$1"
fi
