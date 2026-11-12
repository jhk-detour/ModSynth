#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// Distortion maths shared by the audio engine and the GUI curve, so the picture matches the sound.
namespace Fx
{
constexpr float preGain  = 2.5f;     // input trim (the synth runs fairly quiet per voice)
constexpr float wetScale = 0.4f;     // keeps the distorted signal at a similar loudness to the dry one

inline float driveGain (float drive) { return std::pow (10.0f, drive * 1.5f); }    // 1x .. ~32x

// type: 0 soft (tanh), 1 hard clip, 2 fold (sine waveshaper)
inline float shape (int type, float x)
{
    switch (type)
    {
        case 0:  return std::tanh (x);
        case 1:  return juce::jlimit (-1.0f, 1.0f, x);
        default: return std::sin (x);
    }
}
} // namespace Fx
