ModSynth v9 is a wavetable synth that teaches sound design: describe a sound and Claude builds it, then ask for a change and it shows you which controls to move, and why.

## New in v9

- **Guided lessons.** Ask for a change ("darker, with a slower attack"). The controls involved are highlighted, and a message bubble on each one says what to do and why. You make the moves; the lesson follows along.
- **Do it for me, or all at once.** Each bubble can make its own move for you, and **Apply all changes for me** makes every remaining move in one click. The highlights stay, so you can still see what changed.
- **Third oscillator**, with its own level, octave, detune, position, phase and modulation targets.
- **Factory presets rebuilt around oscillator 3** (all except Init).
- **English and Korean interface**, switchable at any time. Lesson instructions and Claude's explanations follow the language you choose.
- **Easier to read.** A new built-in font, the same on Mac and Windows and made for both Korean and English, in larger sizes and near-white text. The prompt box is taller and has a shorter hint, and Korean words no longer break across lines.

v9 installs next to v8 and can load v8 user presets.

## Which file?

| | Mac (Apple Silicon and Intel, macOS 10.15 or later) | Windows (64-bit) |
|---|---|---|
| **Paste**: copy and paste with any Claude chat, no API key | `ModSynth_v9_Paste.dmg` | `ModSynth_v9_Paste_Setup.exe` |
| **API**: talks to Claude directly, needs your own Anthropic API key | `ModSynth_v9_API.dmg` | `ModSynth_v9_API_Setup.exe` |

## Installing

- **Mac:** open the .dmg and drag what you need: the app, the VST3 or the AU (Logic, GarageBand). The files are not notarized by Apple, so macOS may block them at first; `READ ME.txt` inside the .dmg explains what to do.
- **Windows:** run the Setup.exe. It installs the app and the VST3. The installer is not signed, so Windows may show a SmartScreen warning.

## Good to know

- The API version stores your key as plain text in `settings.xml` in your user folder. Never share that file.
- The Mac builds were validated on an Intel Mac. The Apple Silicon build is included but was not run during testing.
- The interface font is a modified version of Noto Sans KR, used under the SIL Open Font License. The license comes with each download.
