#!/bin/bash
# Re-sign and check the local test bundle after a metadata-only change.
set -euo pipefail
cd "$(dirname "$0")/.."
app="build/AuraScribe Native.app"
cp Info.plist "$app/Contents/"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
plutil -lint "$app/Contents/Info.plist"
find "$app" -type f \( -name '*.dylib' -o -perm +111 \) -exec otool -L {} + >build/linked.txt
if grep -Ei 'libswift|Flutter|Dart|/Volumes/|/opt/homebrew/' build/linked.txt; then exit 1;fi
shasum -a 256 "$app/Contents/MacOS/"* >build/native.sha256
