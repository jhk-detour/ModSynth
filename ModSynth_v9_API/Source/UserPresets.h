#pragma once
#include "PluginProcessor.h"

// User presets: one XML file per preset (the full plugin state), plus a favourites list.
//   macOS:   ~/Library/Application Support/ModSynth/Presets
//   Windows: %APPDATA%\ModSynth\Presets
namespace UserPresets
{
inline juce::File appFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    auto f = base.getChildFile ("ModSynth");
    f.createDirectory();
    return f;
}

inline juce::File languageFile() { return appFolder().getChildFile ("language.txt"); }

inline juce::File folder()
{
    auto f = appFolder().getChildFile ("Presets");
    f.createDirectory();
    return f;
}

inline juce::File fileFor (const juce::String& name)
{
    return folder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".msynth");
}

inline juce::StringArray list()
{
    juce::StringArray names;
    for (const auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.msynth"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

inline bool save (ModSynthAudioProcessor& proc, const juce::String& name)
{
    if (name.trim().isEmpty())
        return false;
    auto xml = proc.saveStateXml();
    return xml != nullptr && xml->writeTo (fileFor (name));
}

inline bool load (ModSynthAudioProcessor& proc, const juce::String& name)
{
    const auto f = fileFor (name);
    if (! f.existsAsFile())
        return false;
    if (auto xml = juce::XmlDocument::parse (f))
        return proc.loadStateXml (*xml);
    return false;
}

inline bool remove (const juce::String& name) { return fileFor (name).deleteFile(); }

// favourites are stored as "F:<factory name>" or "U:<user name>"
inline juce::File favouritesFile() { return folder().getChildFile ("favourites.txt"); }

inline juce::StringArray favourites()
{
    juce::StringArray a;
    a.addLines (favouritesFile().loadFileAsString());
    a.removeEmptyStrings();
    return a;
}

inline void setFavourite (const juce::String& key, bool on)
{
    auto a = favourites();
    a.removeString (key);
    if (on)
        a.add (key);
    favouritesFile().replaceWithText (a.joinIntoString ("\n"));
}
} // namespace UserPresets
