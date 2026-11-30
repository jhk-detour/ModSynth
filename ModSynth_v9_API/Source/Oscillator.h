#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// Shared by the audio engine and the GUI scope so what you see is what you hear.
namespace Osc
{
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt;             return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// wave: 0 sine, 1 saw, 2 square, 3 triangle.  phase in [0,1), dt = freq / sampleRate
inline float sample (int wave, float phase, float dt)
{
    switch (wave)
    {
        case 0:  return std::sin (phase * juce::MathConstants<float>::twoPi);
        case 1:  return 2.0f * phase - 1.0f - polyBlep (phase, dt);
        case 2:  return (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, dt)
                        - polyBlep (std::fmod (phase + 0.5f, 1.0f), dt);
        default: return 4.0f * std::abs (phase - 0.5f) - 1.0f;
    }
}
} // namespace Osc
