#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
B=${B:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
app="build/AuraScribe Native.app"
for d in core sherpa inference; do
 (cd "$d"; "$B" check; "$B" lint > "../build/$d.lint" 2>&1)
done
(cd core; "$B" test)
codesign --verify --deep --strict "$app"
find "$app" -type f \( -name "*.dylib" -o -perm +111 \) -exec otool -L {} + >build/linked.txt
if grep -Ei 'libswift|Flutter|Dart|/Volumes/|/opt/homebrew/' build/linked.txt; then exit 1; fi
if find "$app" \( -name 'fixture.wav' -o -name '*.onnx' -o -name '*.gguf' -o -name '*.swift' \) |grep .;then exit 1;fi
if grep -Ei 'gemma|nemotron' "$app"/Contents/Resources/{models,weights}.json;then exit 1;fi
python3 tools/test_import.py
python3 tools/test_automation.py
if command -v tsc >/dev/null && command -v node >/dev/null; then
  tsc --target es2022 --module commonjs --strict --outDir build/sdk sdk/client.ts
  node tools/test_sdk.cjs
fi
python3 tools/stream.py
python3 tools/practice.py
