cmake_minimum_required(VERSION 3.22)
project(ModSynth_v9_Paste VERSION 0.9.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Install the plugins into the system plugin folders after building.
# Turn off for CI / packaging:  -DCOPY_AFTER_BUILD=OFF
option(COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" ON)

# AU is only built on macOS; JUCE skips it on other platforms.
juce_add_plugin(ModSynth_v9_Paste
    COMPANY_NAME "MyCompany"
    PLUGIN_MANUFACTURER_CODE Mycp
    PLUGIN_CODE Msp9
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "ModSynth_v9_Paste"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD})

# the interface font (SIL Open Font License, see Fonts/OFL.txt); the license is built in with it
juce_add_binary_data(UiFontData SOURCES
    Fonts/SynthUISansKR-Regular.ttf
    Fonts/SynthUISansKR-Bold.ttf
    Fonts/OFL.txt)

target_sources(ModSynth_v9_Paste PRIVATE
    Source/Oscillator.h
    Source/OscSource.h
    Source/Envelope.h
    Source/Sync.h
    Source/Fx.h
    Source/FxDsp.h
    Source/Svf.h
    Source/Arp.h
    Source/Presets.h
    Source/UserPresets.h
    Source/Lang.h
    Source/UiFont.h
    Source/AiPreset.h
    Source/Lesson.h
    Source/LessonOverlay.h
    Source/LessonOverlay.cpp
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

target_compile_definitions(ModSynth_v9_Paste PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    MODSYNTH_AI_API=0)

# the Korean texts in Lang.h are UTF-8
if(MSVC)
    target_compile_options(ModSynth_v9_Paste PRIVATE /utf-8)
endif()

target_link_libraries(ModSynth_v9_Paste PRIVATE
    UiFontData
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
