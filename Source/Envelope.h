#pragma once
#include <juce_core/juce_core.h>

// Linear ADSR with stage / progress read-outs so the GUI can draw a live position dot.
class Envelope
{
public:
    enum Stage { Idle = 0, Attack, Decay, Sustain, Release };

    void setSampleRate (double sr) { sampleRate = (float) sr; }

    void setParameters (float attackSecs, float decaySecs, float sustainLevel, float releaseSecs)
    {
        sustain     = juce::jlimit (0.0f, 1.0f, sustainLevel);
        attackInc   = 1.0f / juce::jmax (1.0f, attackSecs * sampleRate);
        decayDec    = (1.0f - sustain) / juce::jmax (1.0f, decaySecs * sampleRate);
        releaseTime = releaseSecs;
    }

    void noteOn() { stage = Attack; }

    void noteOff()
    {
        if (stage == Idle)
            return;
        releaseStart = level;
        relDec = releaseStart / juce::jmax (1.0f, releaseTime * sampleRate);
        stage = (level > 0.0f) ? Release : Idle;
    }

    void reset() { stage = Idle; level = 0.0f; releaseStart = 0.0f; }

    bool  isActive() const  { return stage != Idle; }
    int   getStage() const  { return (int) stage; }
    float getLevel() const  { return level; }

    // 0..1 position inside the current stage (used by the GUI)
    float getProgress() const
    {
        switch (stage)
        {
            case Attack:  return level;
            case Decay:   return sustain < 1.0f ? juce::jlimit (0.0f, 1.0f, (1.0f - level) / (1.0f - sustain)) : 1.0f;
            case Sustain: return 0.5f;
            case Release: return releaseStart > 0.0f ? juce::jlimit (0.0f, 1.0f, 1.0f - level / releaseStart) : 1.0f;
            default:      return 0.0f;
        }
    }

    float next()
    {
        switch (stage)
        {
            case Attack:  level += attackInc; if (level >= 1.0f)    { level = 1.0f;    stage = Decay; }   break;
            case Decay:   level -= decayDec;  if (level <= sustain) { level = sustain; stage = Sustain; } break;
            case Sustain: level = sustain; break;
            case Release: level -= relDec;    if (level <= 0.0f)    { level = 0.0f;    stage = Idle; }    break;
            default: break;
        }
        return level;
    }

private:
    Stage stage = Idle;
    float sampleRate = 44100.0f;
    float level = 0.0f, sustain = 0.8f, releaseStart = 0.0f;
    float attackInc = 0.01f, decayDec = 0.001f, relDec = 0.001f, releaseTime = 0.3f;
};
