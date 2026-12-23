#!/bin/bash
# Test disk image for this checkout. Does not include models, transcripts or settings.
set -euo pipefail
cd "$(dirname "$0")/.."
app=${1:-"build/AuraScribe Native.app"}
codesign --verify --deep --strict "$app"
stage="$(mktemp -d /private/tmp/AuraNative.XXXXXXXX)"
trap 'if [ -d "$stage" ]; then /usr/bin/find "$stage" -depth -delete; fi' EXIT
ditto --noextattr --norsrc "$app" "$stage/AuraScribe Native.app"
cp ../THIRD_PARTY_NOTICES.md "$stage/"
cp INSTALL.md "$stage/"
cp -R notices "$stage/"
ln -s /Applications "$stage/Applications"
codesign --verify --deep --strict "$stage/AuraScribe Native.app"
version=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$app/Contents/Info.plist")
image="build/AuraScribe-Native-$version-local.dmg"
if [[ ${2:-} == prerelease ]]; then
  test ! -e "$app/Contents/Resources/AuraScribeMicrophone.pkg"
  image="build/AuraScribe-Native-$version-arm64.dmg"
fi
hdiutil create -ov -volname 'AuraScribe Native' -srcfolder "$stage" -format UDZO "$image"
hdiutil verify "$image"
(cd build; shasum -a 256 "${image##*/}" | tee "${image##*/}.sha256")
