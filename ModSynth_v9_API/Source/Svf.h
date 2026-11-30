#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// Zero-delay-feedback state-variable filter (TPT), shared by the voices and the GUI response curve.
// mode: 0 low-pass, 1 high-pass, 2 band-pass, 3 notch
struct SvfCoef
{
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f;

    void set (float fc, float q, float sampleRate)
    {
        const float g = std::tan (juce::MathConstants<float>::pi * fc / sampleRate);
        k  = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
};

struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;

    void reset() { ic1 = ic2 = 0.0f; }

    float run (const SvfCoef& c, float v0, int mode)
    {
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;               // band
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;         // low
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        switch (mode)
        {
            case 0:  return v2;
            case 1:  return v0 - c.k * v1 - v2;
            case 2:  return c.k * v1;
            default: return v0 - c.k * v1;
        }
    }
};

namespace FilterMath
{
// Filter 1 types: 0 LP 12, 1 LP 24, 2 HP 12, 3 BP, 4 Notch
inline int mode1 (int type)  { return type == 2 ? 1 : type == 3 ? 2 : type == 4 ? 3 : 0; }
// Filter 2 types: 0 Off, 1 LP 12, 2 HP 12, 3 BP, 4 Notch
inline int mode2 (int type)  { return juce::jmax (0, type - 1); }

// Magnitude of a 2-pole response at frequency f (used to draw the curve).
inline float magnitude (int mode, float f, float fc, float q)
{
    const float x   = f / fc;
    const float x2  = x * x;
    const float den = std::sqrt ((1.0f - x2) * (1.0f - x2) + (x / q) * (x / q));
    const float num = mode == 0 ? 1.0f
                    : mode == 1 ? x2
                    : mode == 2 ? x / q
                    :             std::abs (1.0f - x2);
    return num / juce::jmax (den, 1.0e-6f);
}
} // namespace FilterMath
