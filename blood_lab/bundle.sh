#!/bin/bash
set -eu
bash compile.sh host lab
app=build/AuraLab.app
mkdir -p "$app/Contents/MacOS"
cp build/host "$app/Contents/MacOS/AuraLab"
cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>org.aurascribe.research.AuraLab</string>
<key>CFBundleName</key><string>AuraLab</string>
<key>CFBundleExecutable</key><string>AuraLab</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSUIElement</key><true/>
<key>NSMicrophoneUsageDescription</key><string>Count one second of audio frames in memory. No audio is saved.</string>
</dict></plist>
PLIST
codesign -s - --force "$app"
