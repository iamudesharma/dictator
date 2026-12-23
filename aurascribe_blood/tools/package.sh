#!/bin/bash
# Test disk image for this checkout. Does not include models, transcripts or settings.
set -euo pipefail
cd "$(dirname "$0")/.."
app='build/AuraScribe Blood.app'
codesign --verify --deep --strict "$app"
stage="$(mktemp -d /private/tmp/AuraBlood.XXXXXXXX)"
trap 'if [ -d "$stage" ]; then /usr/bin/find "$stage" -depth -delete; fi' EXIT
ditto "$app" "$stage/AuraScribe Blood.app"
cp ../THIRD_PARTY_NOTICES.md "$stage/"
echo 'Local test build only. Requires the original AuraScribe checkout and its project-local model directory. Open Test dictation from the B menu.' > "$stage/Local build.txt"
image=build/AuraScribe-Blood-0.1.0-local.dmg
hdiutil create -ov -volname 'AuraScribe Blood' -srcfolder "$stage" -format UDZO "$image"
hdiutil verify "$image"
shasum -a 256 "$image"
