#!/bin/bash
# Headless verification. No microphone, AX, or system clipboard.
set -euo pipefail
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
export B=${B:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
"$B" --version | grep 'blood 0.0.19 '
mkdir -p build
bash stage.sh
bash lease.sh
for i in host runtime packages sherpa inference whisper blocks voice parrot; do
    name=$i
    case "$i" in
        host) name=lab ;;
        packages) name=labpkg ;;
        voice) test -f voice/vendor/libmoonshine.dylib || continue ;;
        parrot) test -f parrot/vendor/libparakeet.dylib || continue ;;
    esac
    if [[ "$i" == blocks ]]; then
        for op in check lint; do
            if ! (cd blocks && "$B" "$op") >"build/blocks.$op" 2>&1; then
                grep -q 'objc.add_class_method.*std.Unsafe' "build/blocks.$op" || exit 1
                echo "Known v0.0.19 objc class_builder refusal during $op"
            fi
        done
    else
        (cd "$i"; "$B" check; "$B" lint >"../build/$i.lint" 2>&1)
    fi
    if [[ "$i" == host ]]; then bash bundle.sh; else bash compile.sh "$i" "$name"; fi
done
build/packages
build/blocks
build/sherpa speaker | grep '^synthetic$'
build/inference cancel
for name in sherpa inference whisper; do
  "build/$name" 2>"build/$name.decode" | python3 -c 'import sys; t=sys.stdin.read().strip(); assert t; print(len(t),"characters")'
done
if test -x build/voice; then
    if build/voice >build/voice-load.log 2>&1; then echo "Review newly accepted model"; exit 1; fi
    grep -q tokenizer.bin build/voice-load.log
fi
if test -x build/parrot; then
    if build/parrot >build/parrot-load.log 2>&1; then echo "Review newly accepted model"; exit 1; fi
    grep -q 'cannot load' build/parrot-load.log
fi
codesign --verify --strict build/AuraLab.app
python3 results.py measurements.json >/dev/null
echo 'Headless probes passed with the documented objc exception.'
