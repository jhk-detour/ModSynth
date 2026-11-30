#pragma once
#include <juce_core/juce_core.h>
#include <memory>
#include <vector>
#include <cmath>

namespace Osc
{
constexpr int frameSize    = 2048;   // samples per wavetable frame
constexpr int overviewSize = 512;    // points used to draw a loaded sample in the scope
constexpr int lfoTableSize = 2048;   // points in a custom LFO shape
}

// One loaded audio file, stored both ways: as a wavetable (frames) and as a raw sample.
struct OscSource
{
    juce::String name;
    double sampleRate = 44100.0;
    std::vector<float> sample;       // mono audio, normalised
    std::vector<float> frames;       // numFrames * Osc::frameSize
    std::vector<float> overview;     // Osc::overviewSize points, for the GUI
    int numFrames = 0;
};

// A custom LFO shape (one cycle, -1..1) made from an audio file.
struct LfoTable
{
    juce::String name;
    std::vector<float> table;        // Osc::lfoTableSize points
};

namespace Osc
{
// Linear interpolation inside a frame and between neighbouring frames. pos in [0,1].
inline float wavetableSample (const OscSource& s, float phase, float pos)
{
    const float fpos = juce::jlimit (0.0f, 1.0f, pos) * (float) (s.numFrames - 1);
    const int   f0   = (int) fpos;
    const int   f1   = juce::jmin (f0 + 1, s.numFrames - 1);
    const float ff   = fpos - (float) f0;

    const float p  = phase * (float) frameSize;
    const int   i0 = juce::jmin ((int) p, frameSize - 1);
    const int   i1 = (i0 + 1) % frameSize;
    const float fr = p - (float) i0;

    auto at = [&] (int f, int i) { return s.frames[(size_t) f * (size_t) frameSize + (size_t) i]; };
    const float a = at (f0, i0) + fr * (at (f0, i1) - at (f0, i0));
    const float b = at (f1, i0) + fr * (at (f1, i1) - at (f1, i0));
    return a + ff * (b - a);
}

// LFO shapes: 0 sine, 1 triangle, 2 saw up, 3 saw down, 4 square, 5 random (held value), 6 custom table.
// ph in [0,1].  Output -1..1.
inline float lfoShapeValue (int shape, float ph, const LfoTable* tbl, float held)
{
    switch (shape)
    {
        case 0:  return std::sin (ph * juce::MathConstants<float>::twoPi);
        case 1:  return ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f);
        case 2:  return 2.0f * ph - 1.0f;
        case 3:  return 1.0f - 2.0f * ph;
        case 4:  return ph < 0.5f ? 1.0f : -1.0f;
        case 5:  return held;
        default:
        {
            if (tbl == nullptr || tbl->table.empty())
                return 0.0f;
            const float fp = ph * (float) lfoTableSize;
            const int   i0 = juce::jmin ((int) fp, lfoTableSize - 1);
            const int   i1 = (i0 + 1) % lfoTableSize;
            const float fr = fp - (float) i0;
            return tbl->table[(size_t) i0] + fr * (tbl->table[(size_t) i1] - tbl->table[(size_t) i0]);
        }
    }
}
} // namespace Osc

// Builds the wavetable frames + overview from mono audio. Returns nullptr for silence / tiny files.
// - A file whose length is a multiple of 2048 samples is treated as a ready-made wavetable (Serum/Vital style).
// - Anything else is cut into up to 32 segments, each stretched to one cycle and made loopable.
inline std::shared_ptr<const OscSource> makeOscSource (const juce::String& name, std::vector<float> mono, double sr)
{
    constexpr int N = Osc::frameSize;
    const int len = (int) mono.size();
    if (len < 64)
        return nullptr;

    float filePeak = 0.0f;
    for (auto v : mono) filePeak = juce::jmax (filePeak, std::abs (v));
    if (filePeak < 1.0e-6f)
        return nullptr;

    auto src = std::make_shared<OscSource>();
    src->name = name;
    src->sampleRate = sr;

    // --- wavetable frames ---
    const bool native = len >= N && len % N == 0 && len / N <= 256;
    src->numFrames = native ? len / N : juce::jlimit (1, 32, len / 256);
    src->frames.assign ((size_t) src->numFrames * (size_t) N, 0.0f);

    for (int f = 0; f < src->numFrames; ++f)
    {
        float* dst = &src->frames[(size_t) f * (size_t) N];

        if (native)
        {
            for (int i = 0; i < N; ++i)
                dst[i] = mono[(size_t) (f * N + i)];
        }
        else
        {
            const int s0 = (int) ((juce::int64) f * len / src->numFrames);
            const int s1 = (int) ((juce::int64) (f + 1) * len / src->numFrames);
            const int segLen = juce::jmax (2, s1 - s0);

            for (int i = 0; i < N; ++i)
            {
                const double pos = (double) i * (double) (segLen - 1) / (double) (N - 1);
                const int    ip  = (int) pos;
                const float  fr  = (float) (pos - (double) ip);
                const int    i0  = juce::jmin (s0 + ip, len - 1);
                const int    i1  = juce::jmin (i0 + 1, len - 1);
                dst[i] = mono[(size_t) i0] + fr * (mono[(size_t) i1] - mono[(size_t) i0]);
            }

            // make the cycle loop seamlessly: remove the ramp between first and last sample
            const float diff = dst[N - 1] - dst[0];
            for (int i = 0; i < N; ++i)
                dst[i] -= diff * (float) i / (float) (N - 1);
        }

        // remove DC, normalise each frame
        float mean = 0.0f;
        for (int i = 0; i < N; ++i) mean += dst[i];
        mean /= (float) N;
        float peak = 0.0f;
        for (int i = 0; i < N; ++i) { dst[i] -= mean; peak = juce::jmax (peak, std::abs (dst[i])); }
        if (peak > 1.0e-6f)
            for (int i = 0; i < N; ++i) dst[i] /= peak;
    }

    // --- overview for the scope: the largest-magnitude sample in each bucket ---
    src->overview.assign ((size_t) Osc::overviewSize, 0.0f);
    for (int b = 0; b < Osc::overviewSize; ++b)
    {
        const int s0 = (int) ((juce::int64) b * len / Osc::overviewSize);
        const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * len / Osc::overviewSize));
        float best = 0.0f;
        for (int i = s0; i < s1 && i < len; ++i)
            if (std::abs (mono[(size_t) i]) > std::abs (best)) best = mono[(size_t) i];
        src->overview[(size_t) b] = best / filePeak;
    }

    // --- raw sample, normalised ---
    for (auto& v : mono) v /= filePeak;
    src->sample = std::move (mono);

    return src;
}

// Builds a custom LFO shape from an audio file.
// - Short file (<= 16384 samples): its waveform is used directly as one LFO cycle.
// - Longer file: its loudness contour (RMS envelope) over the whole file becomes one LFO cycle.
inline std::shared_ptr<const LfoTable> makeLfoTable (const juce::String& name, const std::vector<float>& mono)
{
    constexpr int N = Osc::lfoTableSize;
    const int len = (int) mono.size();
    if (len < 8)
        return nullptr;

    const bool isWave = len <= 16384;
    std::vector<float> src;

    if (isWave)
    {
        src = mono;
    }
    else
    {
        src.assign ((size_t) N, 0.0f);
        for (int b = 0; b < N; ++b)
        {
            const int s0 = (int) ((juce::int64) b * len / N);
            const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * len / N));
            double sum = 0.0;
            int count = 0;
            for (int i = s0; i < s1 && i < len; ++i) { sum += (double) mono[(size_t) i] * (double) mono[(size_t) i]; ++count; }
            src[(size_t) b] = count > 0 ? (float) std::sqrt (sum / (double) count) : 0.0f;
        }
    }

    const int n = (int) src.size();
    auto t = std::make_shared<LfoTable>();
    t->name = name;
    t->table.assign ((size_t) N, 0.0f);

    for (int i = 0; i < N; ++i)
    {
        const double pos = (double) i * (double) (n - 1) / (double) (N - 1);
        const int    i0  = (int) pos;
        const float  fr  = (float) (pos - (double) i0);
        const int    i1  = juce::jmin (i0 + 1, n - 1);
        t->table[(size_t) i] = src[(size_t) i0] + fr * (src[(size_t) i1] - src[(size_t) i0]);
    }

    float lo = t->table[0], hi = t->table[0], mean = 0.0f;
    for (auto v : t->table) { lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); mean += v; }
    mean /= (float) N;
    if (hi - lo < 1.0e-6f)
        return nullptr;

    if (isWave)
    {
        float peak = 0.0f;
        for (auto& v : t->table) { v -= mean; peak = juce::jmax (peak, std::abs (v)); }
        for (auto& v : t->table) v /= peak;
    }
    else
    {
        for (auto& v : t->table) v = (v - lo) / (hi - lo) * 2.0f - 1.0f;   // stretch loudness contour to -1..1
    }

    return t;
}
