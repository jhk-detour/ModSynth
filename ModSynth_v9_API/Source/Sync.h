#pragma once
#include <juce_core/juce_core.h>

// Tempo-sync divisions shared by the LFO and the delay.
namespace Sync
{
inline juce::StringArray names()
{
    return { "Free", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32",
             "1/4 T", "1/8 T", "1/16 T", "1/4 .", "1/8 .", "1/16 ." };
}

// Length of one division in quarter-note beats (index 0 = Free, not tempo-synced).
inline float beats (int idx)
{
    static const float b[] = { 0.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f,
                               2.0f / 3.0f, 1.0f / 3.0f, 1.0f / 6.0f, 1.5f, 0.75f, 0.375f };
    return b[juce::jlimit (0, 13, idx)];
}

// LFO frequency: the free rate knob when idx == 0, otherwise one cycle per division at the given tempo.
inline float lfoHz (int idx, float freeHz, float bpm)
{
    if (idx <= 0)
        return freeHz;
    return (juce::jmax (20.0f, bpm) / 60.0f) / beats (idx);
}
} // namespace Sync
