#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
swiftc -module-cache-path /private/tmp/aura-blood-module-cache native/Service.swift build/{Accessibility,VoiceFilter}Plugin.swift ../macos/Runner/{DictationIndicatorPanel,TextInsertionPolicy}.swift tools/ax/main.swift -o build/ax-test
work="$(mktemp -d "$PWD/build/ax.XXXXXX")"
"$PWD/build/ax-test" "$work"
