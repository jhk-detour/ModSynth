#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <vector>

// Arpeggiator / step sequencer. Sits between the MIDI input (host + on-screen keyboard) and the synth.
// Modes: 0 Off, 1 Up, 2 Down, 3 Up/Down, 4 Random, 5 As Played, 6 Sequencer.
// The step clock is free-running from the first key pressed (it is not locked to the host bar position).
struct ArpSettings
{
    int   mode = 0;
    float beats = 0.25f;          // length of one step in quarter notes
    float gate = 0.6f;            // note length as a fraction of a step
    int   octaves = 1;
    float swing = 0.0f;           // 0..0.5, delays every second step
    bool  latch = false;
    int   seqLen = 16;
    std::array<int, 16>  seqPitch {};
    std::array<bool, 16> seqOn {};
};

namespace ArpInfo
{
inline const float rateBeats[] = { 1.0f, 0.5f, 0.25f, 0.125f, 2.0f / 3.0f, 1.0f / 3.0f, 1.0f / 6.0f, 0.75f, 0.375f };
inline const char* const rateNames[] = { "1/4", "1/8", "1/16", "1/32", "1/4 T", "1/8 T", "1/16 T", "1/8 .", "1/16 ." };
inline const char* const modeNames[] = { "Off", "Up", "Down", "Up/Down", "Random", "As Played", "Sequencer" };
}

class Arp
{
public:
    void prepare (double sr) { sampleRate = sr; reset(); }

    // Which step is playing (-1 when idle); read by the GUI for the sequencer cursor.
    std::atomic<int> currentStep { -1 };

    void process (juce::MidiBuffer& midi, int numSamples, const ArpSettings& s, double bpm)
    {
        if (s.mode == 0)
        {
            if (active)
            {
                // arp just switched off: release what it was playing
                juce::MidiBuffer out;
                if (sounding >= 0)
                    out.addEvent (juce::MidiMessage::noteOff (1, sounding), 0);
                out.addEvents (midi, 0, numSamples, 0);
                midi.swapWith (out);
                reset();
            }
            return;
        }

        if (s.mode != lastMode)
        {
            stepIndex = 0;
            lastMode = s.mode;
        }
        active = true;

        const double stepLen = juce::jmax (16.0, (double) s.beats * 60.0 / juce::jmax (20.0, bpm) * sampleRate);
        juce::MidiBuffer out;
        const double inf = std::numeric_limits<double>::infinity();

        auto emitOff = [&] (double t)
        {
            if (sounding >= 0)
            {
                out.addEvent (juce::MidiMessage::noteOff (1, sounding), clampPos (t, numSamples));
                sounding = -1;
            }
            noteOffAt = inf;
        };

        if (! s.latch && physicalDown == 0 && ! held.empty())      // latch switched off while a chord was latched
        {
            held.clear();
            stopRunning (0, emitOff);
        }

        auto generateUntil = [&] (double end)
        {
            for (;;)
            {
                const double tStep = running ? nextStep : inf;
                const double tOff  = sounding >= 0 ? noteOffAt : inf;
                const double t = juce::jmin (tStep, tOff);
                if (t >= end)
                    break;

                if (tOff <= tStep)
                {
                    emitOff (t);
                    continue;
                }

                // a step
                emitOff (t);
                const int note = pickNote (s);
                if (note >= 0)
                {
                    out.addEvent (juce::MidiMessage::noteOn (1, note, lastVel), clampPos (t, numSamples));
                    sounding = note;
                    noteOffAt = t + stepLen * (double) juce::jlimit (0.05f, 1.0f, s.gate);
                }
                currentStep.store (s.mode == 6 ? stepIndex % juce::jlimit (1, 16, s.seqLen) : -1);

                const bool odd = (stepIndex % 2) == 1;
                nextStep += stepLen * (1.0 + (odd ? -1.0 : 1.0) * (double) juce::jlimit (0.0f, 0.5f, s.swing));
                ++stepIndex;
            }
        };

        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            const int pos = meta.samplePosition;
            generateUntil ((double) pos);

            if (msg.isNoteOn())
            {
                if (physicalDown == 0 && s.latch)
                    held.clear();                                  // first key after a latched chord replaces it
                ++physicalDown;
                const int n = msg.getNoteNumber();
                if (std::find (held.begin(), held.end(), n) == held.end())
                    held.push_back (n);
                lastVel = msg.getFloatVelocity();

                if (! running)
                {
                    running = true;
                    stepIndex = 0;
                    nextStep = (double) pos;
                }
            }
            else if (msg.isNoteOff())
            {
                physicalDown = juce::jmax (0, physicalDown - 1);
                if (! s.latch)
                {
                    held.erase (std::remove (held.begin(), held.end(), msg.getNoteNumber()), held.end());
                    if (held.empty())
                        stopRunning (pos, emitOff);
                }
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                held.clear();
                physicalDown = 0;
                stopRunning (pos, emitOff);
                out.addEvent (msg, pos);
            }
            else
            {
                out.addEvent (msg, pos);                           // pitch wheel, CC, aftertouch ... pass through
            }
        }

        generateUntil ((double) numSamples);

        if (running)           nextStep  -= (double) numSamples;
        if (sounding >= 0)     noteOffAt -= (double) numSamples;

        midi.swapWith (out);
    }

private:
    template <typename F>
    void stopRunning (int pos, F& emitOff)
    {
        emitOff ((double) pos);
        running = false;
        stepIndex = 0;
        currentStep.store (-1);
    }

    static int clampPos (double t, int n) { return juce::jlimit (0, juce::jmax (0, n - 1), (int) t); }

    void reset()
    {
        held.clear();
        physicalDown = 0;
        running = false;
        active = false;
        sounding = -1;
        stepIndex = 0;
        lastMode = -1;
        noteOffAt = std::numeric_limits<double>::infinity();
        currentStep.store (-1);
    }

    int pickNote (const ArpSettings& s)
    {
        if (held.empty())
            return -1;

        if (s.mode == 6)                                            // sequencer: transpose from the lowest held key
        {
            const int len = juce::jlimit (1, 16, s.seqLen);
            const int i = stepIndex % len;
            if (! s.seqOn[(size_t) i])
                return -1;
            const int root = *std::min_element (held.begin(), held.end());
            return juce::jlimit (0, 127, root + s.seqPitch[(size_t) i]);
        }

        std::vector<int> pool = held;
        if (s.mode != 5)
            std::sort (pool.begin(), pool.end());

        std::vector<int> all;
        for (int o = 0; o < juce::jlimit (1, 4, s.octaves); ++o)
            for (int n : pool)
                if (n + 12 * o <= 127)
                    all.push_back (n + 12 * o);
        if (all.empty())
            return -1;

        const int size = (int) all.size();
        int idx = 0;
        switch (s.mode)
        {
            case 1:  idx = stepIndex % size; break;
            case 2:  idx = size - 1 - (stepIndex % size); break;
            case 3:
            {
                if (size == 1) { idx = 0; break; }
                const int cycle = 2 * size - 2;
                const int p = stepIndex % cycle;
                idx = p < size ? p : cycle - p;
                break;
            }
            case 4:  idx = rng.nextInt (size); break;
            default: idx = stepIndex % size; break;                 // 5: as played
        }
        return all[(size_t) idx];
    }

    double sampleRate = 44100.0;
    std::vector<int> held;
    int physicalDown = 0;
    bool running = false, active = false;
    int stepIndex = 0, lastMode = -1;
    int sounding = -1;
    double nextStep = 0.0;
    double noteOffAt = std::numeric_limits<double>::infinity();
    float lastVel = 0.8f;
    juce::Random rng;
};
