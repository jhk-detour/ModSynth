#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

// Effect names, in the order of the fxOrder indices.
namespace FxInfo
{
inline const char* const names[6] = { "Distortion", "Chorus", "Phaser", "EQ", "Delay", "Reverb" };
inline const char* const onIds[6] = { "dsOn", "chOn", "phOn", "eqOn", "dlOn", "rvOn" };
}

//==============================================================================
struct ChorusFx
{
    std::array<std::vector<float>, 2> buf;
    int size = 0, w = 0;
    float ph = 0.0f;

    void prepare (double sr)
    {
        size = (int) (sr * 0.05) + 8;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        w = 0;
        ph = 0.0f;
    }

    void clear()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
    }

    float tap (const std::vector<float>& b, float delaySamples) const
    {
        float rp = (float) w - delaySamples;
        while (rp < 0.0f) rp += (float) size;
        const int i0 = (int) rp % size;
        const float fr = rp - std::floor (rp);
        const int i1 = (i0 + 1) % size;
        return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
    }

    void process (float* L, float* R, int n, bool stereo, float rate, float depth, float mix, double sr)
    {
        if (size < 16) return;
        const float base = 0.010f * (float) sr;                  // 10 ms centre delay
        const float dev  = depth * 0.006f * (float) sr;          // up to +/- 6 ms
        const float inc  = rate / (float) sr;
        const float twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < n; ++i)
        {
            buf[0][(size_t) w] = L[i];
            buf[1][(size_t) w] = stereo ? R[i] : L[i];

            const float a = std::sin (twoPi * ph);
            const float b = std::sin (twoPi * (ph + 0.25f));
            const float wetL = 0.5f * (tap (buf[0], base + dev * a) + tap (buf[0], base - dev * a));
            const float wetR = 0.5f * (tap (buf[1], base + dev * b) + tap (buf[1], base - dev * b));

            L[i] = L[i] * (1.0f - 0.4f * mix) + wetL * mix * 0.8f;
            if (stereo)
                R[i] = R[i] * (1.0f - 0.4f * mix) + wetR * mix * 0.8f;

            w = (w + 1) % size;
            ph += inc;
            if (ph >= 1.0f) ph -= 1.0f;
        }
    }
};

//==============================================================================
struct PhaserFx
{
    float z[2][4] = {};
    float fb[2] = { 0.0f, 0.0f };
    float ph = 0.0f;

    void reset()
    {
        for (auto& ch : z) for (auto& v : ch) v = 0.0f;
        fb[0] = fb[1] = 0.0f;
        ph = 0.0f;
    }

    static float centreHz (float lfo01, float depth) { return 250.0f * std::pow (16.0f, depth * lfo01); }

    void process (float* L, float* R, int n, bool stereo, float rate, float depth, float feedback, float mix, double sr)
    {
        const float inc = rate / (float) sr;
        const float twoPi = juce::MathConstants<float>::twoPi;
        const int chans = stereo ? 2 : 1;

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < chans; ++c)
            {
                float* d = (c == 0 ? L : R);
                const float lfo = 0.5f + 0.5f * std::sin (twoPi * (ph + (c == 0 ? 0.0f : 0.25f)));
                const float f = juce::jmin (centreHz (lfo, depth), 0.45f * (float) sr);
                const float t = std::tan (juce::MathConstants<float>::pi * f / (float) sr);
                const float a = (t - 1.0f) / (t + 1.0f);

                const float in = d[i];
                float x = in + fb[c] * feedback;
                for (int s = 0; s < 4; ++s)
                {
                    const float y = a * x + z[c][s];
                    z[c][s] = x - a * y;
                    x = y;
                }
                fb[c] = juce::jlimit (-4.0f, 4.0f, x);
                d[i] = in * (1.0f - 0.5f * mix) + x * (0.5f * mix);
            }
            ph += inc;
            if (ph >= 1.0f) ph -= 1.0f;
        }
    }
};

//==============================================================================
// Three-band EQ: low shelf (120 Hz), peak (adjustable), high shelf (6 kHz).
struct EqFx
{
    static constexpr float lowHz = 120.0f, highHz = 6000.0f, midQ = 0.9f;
    using Filt = juce::dsp::IIR::Filter<float>;
    using Coef = juce::dsp::IIR::Coefficients<float>;

    std::array<std::array<Filt, 3>, 2> f;
    float cLow = 1.0e9f, cMid = 1.0e9f, cFreq = 1.0e9f, cHigh = 1.0e9f;
    double sampleRate = 44100.0;

    static Coef::Ptr makeLow (double sr, float db)            { return Coef::makeLowShelf (sr, lowHz, 0.7071f, juce::Decibels::decibelsToGain (db)); }
    static Coef::Ptr makeMid (double sr, float hz, float db)  { return Coef::makePeakFilter (sr, hz, midQ, juce::Decibels::decibelsToGain (db)); }
    static Coef::Ptr makeHigh (double sr, float db)           { return Coef::makeHighShelf (sr, highHz, 0.7071f, juce::Decibels::decibelsToGain (db)); }

    void prepare (double sr)
    {
        sampleRate = sr;
        for (auto& ch : f)
        {
            ch[0].coefficients = makeLow (sr, 0.0f);
            ch[1].coefficients = makeMid (sr, 1000.0f, 0.0f);
            ch[2].coefficients = makeHigh (sr, 0.0f);
            for (auto& x : ch) x.reset();
        }
        cLow = cMid = cFreq = cHigh = 1.0e9f;
    }

    void clear()
    {
        for (auto& ch : f)
            for (auto& x : ch) x.reset();
    }

    void update (float low, float mid, float freq, float high)
    {
        if (low == cLow && mid == cMid && freq == cFreq && high == cHigh)
            return;
        cLow = low; cMid = mid; cFreq = freq; cHigh = high;
        const auto lo = makeLow (sampleRate, low);
        const auto mi = makeMid (sampleRate, freq, mid);
        const auto hi = makeHigh (sampleRate, high);
        for (auto& ch : f)
        {
            *ch[0].coefficients = *lo;      // same size: copies in place, no allocation of a new object
            *ch[1].coefficients = *mi;
            *ch[2].coefficients = *hi;
        }
    }

    void process (float* L, float* R, int n, bool stereo)
    {
        const int chans = stereo ? 2 : 1;
        for (int c = 0; c < chans; ++c)
        {
            float* d = (c == 0 ? L : R);
            auto& ch = f[(size_t) c];
            for (int i = 0; i < n; ++i)
                d[i] = ch[2].processSample (ch[1].processSample (ch[0].processSample (d[i])));
        }
    }
};
