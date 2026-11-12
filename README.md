# ModSynth_v8_3_Paste

Wavetable / sampler synth with unison, two filters, a modulation matrix, arpeggiator + step sequencer,
a reorderable effects chain, an output analyzer and **a prompt bar that builds presets from a text description via copy / paste with Claude**.
Formats: VST3, AU (macOS only), Standalone. Builds for macOS (universal Apple Silicon + Intel) and Windows.

## What is in it

Four pages (tabs under the prompt bar), with the keyboard, pitch wheel and mod wheel always visible at the bottom.

| Page | Contents |
|---|---|
| SOUND | 2 oscillators (basic shapes, wavetables and samples from audio files), noise, mixer, **unison** (1-7 voices, detune, stereo spread), **voice mode** (Poly / Mono / Legato, glide, master tune), **filter 1** (LP 12, LP 24, HP, BP, notch + key tracking), **filter 2** (serial), LFO 1 (tempo sync, custom shape from a sample, two routes), amp envelope, mod envelope |
| MOD | **6-slot modulation matrix** (sources: LFO 1, LFO 2, Mod Env, Env 2, Velocity, Key, Mod Wheel, Aftertouch, Slide; 15 targets), **LFO 2**, **envelope 2**, mod wheel target and amount (including "LFO Depth"), pitch bend range, **MPE** mode |
| FX | **Drag-to-reorder chain** of distortion, chorus, phaser, EQ, delay (ping-pong, tempo sync) and reverb, each with its own graph and on/off switch, plus the **output spectrum / waveform analyzer** |
| ARP / SEQ | **Arpeggiator** (up, down, up/down, random, as played; rate, gate, octaves, swing, latch) and a **16-step sequencer** that plays from the lowest held key |

Header: preset browser (51 factory presets + your own), **Save**, favourites (star, "Favs" filter),
**Dice** (random sound within musical ranges), **Mutate** (nudge the current sound), tempo (used when the host gives none).

New in v8.3: **Dice** now uses the built-in wavetables (about 70% of rolls pick one per oscillator), randomizes the Position
knobs, and usually routes LFO 1 route B to the table's Position so the roll morphs. Mutate nudges Position too.

New in v8.2: **16 built-in wavetables** (no files needed) in each oscillator's Source list, named "WT ...": Saw Sweep, Resonant Peak,
Pulse Width, Square-Saw, Vowels, Organ, Reed, Glass Bell, FM Electric, FM Metal, Hard Sync, Wavefold, Digital Grit, Moving Partial,
Comb and Crushed. Position (and any modulation of it) morphs through their 32 frames. 25 new factory presets use them, and the Claude
prompt knows what each one sounds like. Like loaded wavetables they are not band-limited, so the brightest ones can alias on very high notes.
Same parameters and plugin ID as v8 / v8.1: uninstall earlier v8 builds first.

New in v8.1: LFO 2 and Envelope 2 now have graphs (with live playheads); the AI prompt no longer mentions a
non-existent gain parameter, labels Mod Env Amount correctly, tells the model not to use file-based sources, and asks
for English preset names whatever language the description is in. Same parameters and plugin ID as v8: uninstall
v8 before installing so your DAW does not list two plugins with one ID.

Notes on behaviour:
- The arpeggiator clock starts at the first key you press. It is not locked to the host's bar position.
- Mono and Legato modes use one voice. Glide also works in Poly mode (each new note slides from the previous one).
- MPE mode expects the lower zone (master channel 1, notes on channels 2-16): per-note pitch bend, channel pressure and CC74 (Slide).
  Pitch bend that arrives in the same audio block as its note-on is applied from the next block.
- User presets are plain XML files (the full plugin state, including loaded sample paths):
  macOS `~/Library/Application Support/ModSynth/Presets`, Windows `%APPDATA%\ModSynth\Presets`.
- Presets and projects saved with v7 or earlier do not load (new plugin ID, more parameters).

## Build

- **macOS** (universal arm64 + Intel): `./build_mac.sh` (or `bash build_mac.sh`). Zips for VST3, AU and the standalone app land in `dist/`.
  Needs Xcode command line tools (`xcode-select --install`) and CMake (`brew install cmake`).
- **Windows**: run `build_windows.bat` on a Windows PC with Visual Studio 2022 ("Desktop development with C++") and CMake.
  If Inno Setup 6 is installed it also makes `dist\ModSynth_v8_3_Paste_Setup.exe`.
- **Both, without owning both machines**: put this folder in a GitHub repository and run the "Build ModSynth_v8_3_Paste" workflow
  (Actions tab). It builds Windows and macOS, runs pluginval on the plugins, and uploads zips plus the Windows installer.
- Plain CMake also works: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`.
  Pass `-DCOPY_AFTER_BUILD=OFF` to skip installing into your plugin folders.

## Sharing

- **macOS, unsigned**: the other person runs `xattr -dr com.apple.quarantine <plugin or app>` once, or right-click > Open.
  **Signed and notarized**: `DEV_ID_APP="Developer ID Application: Your Name (TEAMID)" ./sign_and_notarize_mac.sh`
  (needs a paid Apple Developer account; the script header explains the one-time notarytool setup).
- **Windows**: the installer from `build_windows.bat` / the workflow installs the VST3 for all users. Unsigned installers show a SmartScreen warning.
- JUCE is AGPLv3 or commercial: publicly distributing builds means following its licence terms (open source your code, or buy a JUCE licence).

## The AI prompt bar (this build: copy / paste, no API key)

1. Type a description ("spooky industrial pad with slow movement") and press **Copy prompt**. The clipboard now holds the full instructions, the parameter list, two examples and your request.
2. Paste it into any Claude conversation. Claude answers with a JSON object.
3. Copy that reply and press **Paste preset**. The plugin applies it (code fences and extra text around the JSON are ignored). **Undo** brings back the previous sound.
4. Turn on **Edit current** before step 1 to include the current parameter values and ask for changes to the sound you have.

No network access, no account settings, nothing stored. The same parameter list and rules are used as in the API build.

