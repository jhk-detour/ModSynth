#!/usr/bin/env bash
# Builds ModSynth_v8_3_Paste for macOS as universal binaries (Apple Silicon + Intel)
# and zips the VST3, AU and Standalone app into ./dist, ready to share.
# Needs: Xcode command line tools (xcode-select --install) and CMake (brew install cmake).
set -e
cd "$(dirname "$0")"

cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCOPY_AFTER_BUILD=OFF
cmake --build build --config Release --parallel

ART="build/ModSynth_v8_3_Paste_artefacts/Release"
mkdir -p dist
rm -f dist/ModSynth_v8_3_Paste_mac_*.zip
ditto -c -k --keepParent "$ART/VST3/ModSynth_v8_3_Paste.vst3"        dist/ModSynth_v8_3_Paste_mac_vst3.zip
ditto -c -k --keepParent "$ART/AU/ModSynth_v8_3_Paste.component"     dist/ModSynth_v8_3_Paste_mac_au.zip
ditto -c -k --keepParent "$ART/Standalone/ModSynth_v8_3_Paste.app"   dist/ModSynth_v8_3_Paste_mac_standalone.zip

echo
echo "Done. Zips for sharing are in ./dist  (unsigned: see README, or run ./sign_and_notarize_mac.sh)"
echo "To install on this Mac:"
echo "  cp -R \"$ART/VST3/ModSynth_v8_3_Paste.vst3\"    ~/Library/Audio/Plug-Ins/VST3/"
echo "  cp -R \"$ART/AU/ModSynth_v8_3_Paste.component\" ~/Library/Audio/Plug-Ins/Components/"
