#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// The one font of the whole interface (Korean and English). It is built into the plugin, so Windows and Mac look the same.
namespace UiFont
{
constexpr float scale = 1.22f;

struct Faces
{
    juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (BinaryData::SynthUISansKRRegular_ttf, (size_t) BinaryData::SynthUISansKRRegular_ttfSize);
    juce::Typeface::Ptr bold    = juce::Typeface::createSystemTypefaceFor (BinaryData::SynthUISansKRBold_ttf,    (size_t) BinaryData::SynthUISansKRBold_ttfSize);
};

// Every editor keeps one of these, so the fonts are loaded once and released before the plugin is unloaded.
using Keeper = juce::SharedResourcePointer<Faces>;

inline juce::Font get (float size, bool bold = false)
{
    Keeper faces;
    return juce::Font (juce::FontOptions (bold ? faces->bold : faces->regular).withHeight (size * scale));
}

// Breaks lines between words only (the default also breaks inside Korean words).
inline juce::String wrapped (const juce::String& text, const juce::Font& font, float width)
{
    juce::StringArray lines;
    for (const auto& paragraph : juce::StringArray::fromLines (text))
    {
        juce::String line;
        for (const auto& word : juce::StringArray::fromTokens (paragraph, " ", {}))
        {
            const auto longer = line.isEmpty() ? word : line + " " + word;
            if (line.isNotEmpty() && juce::GlyphArrangement::getStringWidth (font, longer.trimEnd()) > width - 2.0f)
            {
                lines.add (line.trimEnd());
                line = word;
            }
            else
            {
                line = longer;
            }
        }
        lines.add (line);
    }
    return lines.joinIntoString ("\n");
}
} // namespace UiFont
