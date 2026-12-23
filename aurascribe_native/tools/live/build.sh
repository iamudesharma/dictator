#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
d=build/e2e/Editor.app/Contents
mkdir -p "$d/MacOS"
cat > "$d/Info.plist" <<'PLIST'
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Editor</string><key>CFBundleName</key><string>Dictation Test Editor</string><key>CFBundleIdentifier</key><string>org.aurascribe.disposable-editor</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>
PLIST
clang -fobjc-arc -O2 -framework Cocoa -framework Carbon tools/live/editor.m -o "$d/MacOS/Editor"
codesign -s - -f build/e2e/Editor.app
