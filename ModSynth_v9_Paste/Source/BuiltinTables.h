#pragma once
#include "OscSource.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

// Built-in wavetables, generated in code (no files needed). Each has 32 frames; the oscillator's Position
// knob (or any modulation of it) morphs through them exactly as it does for a loaded wavetable.
// They appear in each oscillator's Source list after "One-shot" (choice index 7 and up).
//
// Note: like loaded wavetables, these are played back without band-limiting, so the brightest frames
// can alias on high notes. Most are tame; Hard Sync, FM Metal, Wavefold, Digital Grit and Crushed are
// deliberately rough.
namespace Builtin
{
constexpr int firstIndex = 7;      // choice index of the first built-in table
constexpr int numFrames  = 32;

inline const char* const names[] = {
    "WT Saw Sweep", "WT Resonant Peak", "WT Pulse Width", "WT Square-Saw",
    "WT Vowels",    "WT Organ",         "WT Reed",        "WT Glass Bell",
    "WT FM Electric", "WT FM Metal",    "WT Hard Sync",   "WT Wavefold",
    "WT Digital Grit", "WT Moving Partial", "WT Comb",    "WT Crushed"
};
constexpr int count = (int) (sizeof (names) / sizeof (names[0]));

// 0-6 are the original sources; 7+ are the built-in tables (they behave like "Wavetable").
inline int effective (int wave) { return wave >= firstIndex ? 4 : wave; }

namespace detail
{
constexpr int N = Osc::frameSize;               // 2048, a power of two
constexpr float pi = 3.14159265358979323846f;

inline const std::vector<float>& sinLut()
{
    static const std::vector<float> lut = []
    {
        std::vector<float> v ((size_t) N);
        for (int i = 0; i < N; ++i)
            v[(size_t) i] = (float) std::sin (2.0 * 3.14159265358979323846 * (double) i / (double) N);
        return v;
    }();
    return lut;
}

// adds amp * sin (2 pi h x + phase); phase is in table units (N = one full turn)
inline void addHarm (float* d, int h, float amp, int phase = 0)
{
    const auto& L = sinLut();
    const int ph = ((phase % N) + N) % N;
    for (int i = 0; i < N; ++i)
        d[i] += amp * L[(size_t) ((h * i + ph) & (N - 1))];
}

// Lanczos sigma factor: tames Gibbs ringing when a spectrum is cut at harmonic H
inline float sigma (int h, int H)
{
    const float x = pi * (float) h / (float) (H + 1);
    return std::sin (x) / x;
}

using FrameFn = void (*) (float*, float);

// ---- additive tables -------------------------------------------------------------------------------
inline void sawSweep (float* d, float t)
{
    const float c = 1.5f + t * t * 40.0f;
    for (int h = 1; h <= 48; ++h)
        addHarm (d, h, (1.0f / (float) h) / std::sqrt (1.0f + std::pow ((float) h / c, 6.0f)));
}

inline void resonantPeak (float* d, float t)
{
    const float c = 2.0f + t * 28.0f;
    for (int h = 1; h <= 48; ++h)
    {
        const float x = ((float) h - c) / 1.2f;
        const float body = (1.0f / (float) h) / std::sqrt (1.0f + std::pow ((float) h / c, 4.0f));
        addHarm (d, h, body * (1.0f + 6.0f * std::exp (-x * x)));
    }
}

inline void pulseWidth (float* d, float t)
{
    const float w = 0.5f - 0.46f * t;                   // duty cycle 50% -> 4%
    constexpr int H = 40;
    for (int h = 1; h <= H; ++h)
    {
        const float a = (2.0f / (pi * (float) h)) * std::sin (pi * (float) h * w) * sigma (h, H);
        addHarm (d, h, a, 512 - (int) std::lround ((float) h * w * 1024.0f));   // cos (2 pi h x - pi h w)
    }
}

inline void squareSaw (float* d, float t)
{
    constexpr int H = 48;
    for (int h = 1; h <= H; ++h)
        addHarm (d, h, ((h & 1) ? 1.0f : t) / (float) h * sigma (h, H));
}

inline void vowels (float* d, float t)
{
    static const float V[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 270, 2140, 2950 },
                                   { 450, 800, 2830 },  { 325, 700, 2700 } };      // a e i o u
    const float q = t * 4.0f;
    const int   k = std::min ((int) q, 3);
    const float f = q - (float) k;
    float F[3];
    for (int j = 0; j < 3; ++j)
        F[j] = V[k][j] + (V[k + 1][j] - V[k][j]) * f;

    const float f0 = 110.0f;                            // formants are fixed in Hz for a 110 Hz voice
    const float sg[3] = { 90.0f, 130.0f, 170.0f }, g[3] = { 1.0f, 0.55f, 0.3f };
    for (int h = 1; h <= 40; ++h)
    {
        const float hz = (float) h * f0;
        float a = 0.05f / (float) h;
        for (int j = 0; j < 3; ++j)
        {
            const float x = (hz - F[j]) / sg[j];
            a += g[j] * std::exp (-0.5f * x * x);
        }
        addHarm (d, h, a);
    }
}

inline void organ (float* d, float t)
{
    static const int   Hs[7]   = { 1, 2, 3, 4, 5, 6, 8 };
    static const float R[4][7] = { { 1, 0, 0, 0, 0, 0, 0 },
                                   { 1, 0.8f, 0, 0.5f, 0, 0, 0 },
                                   { 1, 1, 0.8f, 0.8f, 0, 0.6f, 0.5f },
                                   { 0.3f, 0.6f, 1, 0.8f, 0.7f, 0.5f, 0.4f } };
    const float q = t * 3.0f;
    const int   k = std::min ((int) q, 2);
    const float f = q - (float) k;
    for (int j = 0; j < 7; ++j)
        addHarm (d, Hs[j], R[k][j] + (R[k + 1][j] - R[k][j]) * f);
}

inline void reed (float* d, float t)
{
    for (int h = 1; h <= 40; ++h)
    {
        float a = 1.0f / std::pow ((float) h, 0.9f);
        if ((h & 1) == 0)
            a *= 0.08f + 0.92f * t;                     // clarinet (odd only) -> oboe (all harmonics)
        const float x = ((float) h - 9.0f) / 3.0f;
        a *= 1.0f + 2.5f * t * std::exp (-x * x);
        addHarm (d, h, a);
    }
}

inline void glassBell (float* d, float t)
{
    static const int Hs[12] = { 1, 2, 3, 4, 5, 6, 7, 9, 11, 13, 16, 19 };
    for (int h : Hs)
    {
        const float shimmer = 0.5f + 0.5f * std::sin (2.0f * pi * (1.5f * t + 0.618f * (float) h));
        addHarm (d, h, shimmer / std::sqrt ((float) h));
    }
}

inline void movingPartial (float* d, float t)
{
    const float q  = t * 14.0f;
    const int   p0 = 2 + (int) q;
    const float f  = q - (float) (int) q;
    addHarm (d, 1, 1.0f);
    addHarm (d, p0, 0.7f * (1.0f - f));
    addHarm (d, p0 + 1, 0.7f * f);
    addHarm (d, 3, 0.12f);
}

inline void comb (float* d, float t)
{
    const float kk = 1.0f + t * 7.0f;
    const int   k0 = (int) kk;
    const float f  = kk - (float) k0;
    for (int h = 1; h <= 48; ++h)
    {
        const float a0 = (h % k0 == 0) ? 1.0f : 0.08f;
        const float a1 = (h % (k0 + 1) == 0) ? 1.0f : 0.08f;
        addHarm (d, h, (a0 * (1.0f - f) + a1 * f) / (float) h);
    }
}

// ---- time-domain tables ----------------------------------------------------------------------------
inline void fmElectric (float* d, float t)
{
    const float I = t * 4.5f;
    for (int i = 0; i < N; ++i)
    {
        const float x = (float) i / (float) N;
        d[i] = std::sin (2.0f * pi * x + I * std::sin (2.0f * pi * 2.0f * x));
    }
}

inline void fmMetal (float* d, float t)
{
    const float I = t * 8.0f;
    for (int i = 0; i < N; ++i)
    {
        const float x = (float) i / (float) N;
        d[i] = std::sin (2.0f * pi * 2.0f * x + I * std::sin (2.0f * pi * 3.0f * x));
    }
}

inline void hardSync (float* d, float t)
{
    const float r = 1.0f + t * 7.0f;
    std::vector<float> tmp ((size_t) N);
    for (int i = 0; i < N; ++i)
    {
        float ph = r * (float) i / (float) N;
        ph -= std::floor (ph);
        tmp[(size_t) i] = 2.0f * ph - 1.0f;
    }
    for (int i = 0; i < N; ++i)                          // light smoothing keeps the edges from being pure clicks
        d[i] = 0.25f * tmp[(size_t) ((i + N - 1) % N)] + 0.5f * tmp[(size_t) i] + 0.25f * tmp[(size_t) ((i + 1) % N)];
}

inline void wavefold (float* d, float t)
{
    const float g = 0.4f + t * 7.0f;
    for (int i = 0; i < N; ++i)
        d[i] = std::sin (g * std::sin (2.0f * pi * (float) i / (float) N));
}

inline const std::array<std::vector<float>, 5>& gritAnchors()
{
    static const std::array<std::vector<float>, 5> anchors = []
    {
        std::array<std::vector<float>, 5> a;
        for (size_t k = 0; k < a.size(); ++k)
        {
            std::uint32_t s = 0x9e3779b9u * (std::uint32_t) (k + 1);
            auto rnd = [&s] { s = s * 1664525u + 1013904223u; return (float) (s >> 8) / 16777216.0f; };
            a[k].assign ((size_t) N, 0.0f);
            for (int h = 1; h <= 40; ++h)
                addHarm (a[k].data(), h, rnd() / std::pow ((float) h, 0.6f), (int) (rnd() * (float) N));
            float peak = 0.0f;
            for (float v : a[k]) peak = std::max (peak, std::abs (v));
            if (peak > 1.0e-6f)
                for (float& v : a[k]) v /= peak;
        }
        return a;
    }();
    return anchors;
}

inline void digitalGrit (float* d, float t)
{
    const auto& A = gritAnchors();
    const float q = t * 4.0f;
    const int   k = std::min ((int) q, 3);
    const float f = q - (float) k;
    for (int i = 0; i < N; ++i)
        d[i] = A[(size_t) k][(size_t) i] * (1.0f - f) + A[(size_t) k + 1][(size_t) i] * f;
}

inline void crushed (float* d, float t)
{
    const float half = (3.0f + t * 61.0f) * 0.5f;        // quantisation levels / 2: 3 levels -> 64 levels
    for (int i = 0; i < N; ++i)
    {
        const float s = std::sin (2.0f * pi * (float) i / (float) N);
        d[i] = std::round (s * half) / half;
    }
}

inline const FrameFn* generators()
{
    static const FrameFn fns[count] = {
        sawSweep, resonantPeak, pulseWidth, squareSaw,
        vowels,   organ,        reed,       glassBell,
        fmElectric, fmMetal,    hardSync,   wavefold,
        digitalGrit, movingPartial, comb,   crushed
    };
    return fns;
}

inline void finish (float* d)
{
    float mean = 0.0f;
    for (int i = 0; i < N; ++i) mean += d[i];
    mean /= (float) N;
    float peak = 0.0f;
    for (int i = 0; i < N; ++i) { d[i] -= mean; peak = std::max (peak, std::abs (d[i])); }
    if (peak > 1.0e-6f)
        for (int i = 0; i < N; ++i) d[i] *= 0.9f / peak;
}
} // namespace detail

// Built once (on first call; the processor calls it from its constructor, so never on the audio thread).
inline const std::vector<std::shared_ptr<const OscSource>>& tables()
{
    static const std::vector<std::shared_ptr<const OscSource>> list = []
    {
        std::vector<std::shared_ptr<const OscSource>> v;
        for (int k = 0; k < count; ++k)
        {
            auto s = std::make_shared<OscSource>();
            s->name = names[k];
            s->numFrames = numFrames;
            s->frames.assign ((size_t) numFrames * (size_t) detail::N, 0.0f);
            for (int f = 0; f < numFrames; ++f)
            {
                float* d = &s->frames[(size_t) f * (size_t) detail::N];
                detail::generators()[k] (d, (float) f / (float) (numFrames - 1));
                detail::finish (d);
            }
            v.push_back (std::move (s));
        }
        return v;
    }();
    return list;
}

// The table for a Source choice index, or nullptr when the index is not a built-in table.
inline const OscSource* get (int waveIndex)
{
    const int k = waveIndex - firstIndex;
    return (k >= 0 && k < count) ? tables()[(size_t) k].get() : nullptr;
}

// Full list for the Source dropdown.
inline juce::StringArray waveChoices()
{
    juce::StringArray a { "Sine", "Saw", "Square", "Triangle", "Wavetable", "Sample", "One-shot" };
    for (const char* n : names)
        a.add (n);
    return a;
}
} // namespace Builtin
