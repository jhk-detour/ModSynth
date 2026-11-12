#!/usr/bin/env bash
# Signs and notarizes the macOS build so other people can open it without Gatekeeper warnings.
# Needs a paid Apple Developer account, a "Developer ID Application" certificate in your keychain,
# and a notarytool keychain profile, created once with:
#   xcrun notarytool store-credentials "modsynth-notary" --apple-id YOU@EXAMPLE.COM --team-id TEAMID --password APP-SPECIFIC-PASSWORD
#
# Usage:
#   DEV_ID_APP="Developer ID Application: Your Name (TEAMID)" ./sign_and_notarize_mac.sh
# Optional: NOTARY_PROFILE=modsynth-notary (default)
set -e
cd "$(dirname "$0")"

: "${DEV_ID_APP:?Set DEV_ID_APP to your 'Developer ID Application: ...' certificate name}"
PROFILE="${NOTARY_PROFILE:-modsynth-notary}"
ART="build/ModSynth_v8_3_Paste_artefacts/Release"
BUNDLES=("$ART/VST3/ModSynth_v8_3_Paste.vst3" "$ART/AU/ModSynth_v8_3_Paste.component" "$ART/Standalone/ModSynth_v8_3_Paste.app")

for b in "${BUNDLES[@]}"; do
  [ -e "$b" ] || { echo "Missing $b. Run ./build_mac.sh first."; exit 1; }
  echo "Signing $b"
  codesign --force --deep --options runtime --timestamp --sign "$DEV_ID_APP" "$b"
  codesign --verify --deep --strict --verbose=2 "$b"
done

mkdir -p dist
for b in "${BUNDLES[@]}"; do
  zipfile="dist/notarize_$(basename "$b").zip"
  ditto -c -k --keepParent "$b" "$zipfile"
  echo "Notarizing $b (this takes a few minutes)"
  xcrun notarytool submit "$zipfile" --keychain-profile "$PROFILE" --wait
  xcrun stapler staple "$b"
  rm -f "$zipfile"
done

rm -f dist/ModSynth_v8_3_Paste_mac_*.zip
ditto -c -k --keepParent "$ART/VST3/ModSynth_v8_3_Paste.vst3"        dist/ModSynth_v8_3_Paste_mac_vst3.zip
ditto -c -k --keepParent "$ART/AU/ModSynth_v8_3_Paste.component"     dist/ModSynth_v8_3_Paste_mac_au.zip
ditto -c -k --keepParent "$ART/Standalone/ModSynth_v8_3_Paste.app"   dist/ModSynth_v8_3_Paste_mac_standalone.zip
echo
echo "Signed, notarized and stapled. Zips are in ./dist"
