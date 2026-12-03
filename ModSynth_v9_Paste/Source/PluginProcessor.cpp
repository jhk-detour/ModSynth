#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Oscillator.h"
#include "Envelope.h"
#include "Sync.h"
#include "Fx.h"
#include "Presets.h"
#include "Svf.h"
#include "BuiltinTables.h"

namespace
{
using Sources = std::array<std::shared_ptr<const OscSource>, 3>;
using LfoPtr  = std::shared_ptr<const LfoTable>;

struct SynthSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct OscState
{
    float  phase = 0.0f;
    double samplePos = 0.0;
};

// wave: 0-3 basic shapes, 4 wavetable, 5 sample (loop), 6 sample (one-shot)
float renderOsc (int wave, const OscSource* src, OscState& st, float freq, float dt,
                 float pos, float rootHz, float sr, float phaseOff)
{
    if (wave < 5)
    {
        float v = 0.0f;
        float ph = st.phase + phaseOff;                 // phase knob shifts the waveform
        ph -= std::floor (ph);
        if (wave < 4)
            v = Osc::sample (wave, ph, dt);
        else if (src != nullptr && src->numFrames > 0)
            v = Osc::wavetableSample (*src, ph, pos);

        st.phase += dt;
        if (st.phase >= 1.0f) st.phase -= std::floor (st.phase);
        return v;
    }

    if (src == nullptr || src->sample.empty())
        return 0.0f;

    const auto& d = src->sample;
    const double n = (double) d.size();
    const bool loop = (wave == 5);

    if (st.samplePos >= n)
    {
        if (loop) st.samplePos = std::fmod (st.samplePos, n);
        else      return 0.0f;
    }

    const size_t i0 = (size_t) st.samplePos;
    const float frac = (float) (st.samplePos - (double) i0);
    size_t i1 = i0 + 1;
    if (i1 >= d.size()) i1 = loop ? 0 : d.size() - 1;

    const float v = d[i0] + frac * (d[i1] - d[i0]);
    st.samplePos += (double) (freq / rootHz) * (src->sampleRate / (double) sr);
    return v;
}

//==============================================================================
// Modulation routing. Targets (same order as the GUI dropdowns):
// 0 Off, 1 Osc1 Pitch, 2 Osc2 Pitch, 3 Osc1 WT Pos, 4 Osc2 WT Pos, 5 Osc1 Level, 6 Osc2 Level,
// 7 Cutoff, 8 Resonance, 9 Amp, 10 Noise Level, 11 Filter 2 Cutoff, 12 Unison Detune,
// 13 Pitch (all oscillators), 14 Pan, 15 Osc3 Pitch, 16 Osc3 WT Pos, 17 Osc3 Level.
// The mod wheel's own list has LFO Depth at 15 (as in v8, so old presets keep working) and the Osc3 targets at 16-18.
// Matrix sources: 0 None, 1 LFO 1, 2 LFO 2, 3 Mod Env, 4 Env 2, 5 Velocity, 6 Key, 7 Mod Wheel, 8 Aftertouch, 9 Slide
struct Mods
{
    float pitch1 = 0.0f, pitch2 = 0.0f, pitch3 = 0.0f;      // octaves
    float p1 = 0.0f, p2 = 0.0f, p3 = 0.0f;   // wavetable positions 0..1
    float lvl1 = 1.0f, lvl2 = 1.0f, lvl3 = 1.0f, amp = 1.0f, noise = 0.0f;
    float cutOct = 0.0f, resOct = 0.0f, cut2Oct = 0.0f;
    float uniCents = 0.0f, pan = 0.0f;
};

inline float levelFactor (float amount, float u)
{
    return 1.0f - std::abs (amount) * (amount >= 0.0f ? u : 1.0f - u);
}

// m: modulator in -1..1 (LFO) or 0..1 (envelope). u: the same signal as 0..1.
// amount: -1..1.  Position sweeps toward 100% (amount > 0) or toward 0% (amount < 0).
void applyMod (Mods& M, int target, float amount, float m, float u)
{
    if (target == 0 || amount == 0.0f)
        return;

    switch (target)
    {
        case 1: M.pitch1 += m * amount; break;                                   // +/- 1 octave at 100%
        case 2: M.pitch2 += m * amount; break;
        case 3: M.p1 += amount * u * (amount >= 0.0f ? 1.0f - M.p1 : M.p1); break;
        case 4: M.p2 += amount * u * (amount >= 0.0f ? 1.0f - M.p2 : M.p2); break;
        case 5: M.lvl1 *= levelFactor (amount, u); break;
        case 6: M.lvl2 *= levelFactor (amount, u); break;
        case 7: M.cutOct += m * amount * 4.0f; break;                            // +/- 4 octaves
        case 8: M.resOct += m * amount * 2.0f; break;
        case 9: M.amp *= levelFactor (amount, u); break;
        case 10: M.noise += amount * u; break;                                  // adds / removes noise
        case 11: M.cut2Oct += m * amount * 4.0f; break;
        case 12: M.uniCents += m * amount * 50.0f; break;                       // +/- 50 cents at 100%
        case 13: M.pitch1 += m * amount; M.pitch2 += m * amount; M.pitch3 += m * amount; break;
        case 14: M.pan += m * amount; break;
        case 15: M.pitch3 += m * amount; break;
        case 16: M.p3 += amount * u * (amount >= 0.0f ? 1.0f - M.p3 : M.p3); break;
        case 17: M.lvl3 *= levelFactor (amount, u); break;
        default: break;
    }
}

//==============================================================================
class SynthVoice : public juce::SynthesiserVoice
{
public:
    static constexpr int kMaxUnison = 7;

    SynthVoice (const ParamRefs& p, const Sources& s, const LfoPtr& l, VizState& v)
        : params (p), sources (s), lfoTable (l), viz (v) {}

    // per-note controllers, written by ModSynthesiser (audio thread, between sub-blocks)
    int   midiChannel = 1;
    float mpeBend = 0.0f;                 // -1..1
    float pressure = 0.0f, slide = 0.0f;  // 0..1

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<SynthSound*> (s) != nullptr;
    }

    void setCurrentPlaybackSampleRate (double newRate) override
    {
        juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
        ampEnv.setSampleRate (newRate);
        modEnv.setSampleRate (newRate);
        env2.setSampleRate (newRate);
    }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        const float f = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
        const float prev = viz.lastNoteFreq.load();
        glideOct = (params.glide->load() > 0.5f && prev > 0.0f) ? std::log2 (prev / f) : 0.0f;
        baseFreq = f;
        noteNumber = midiNote;
        viz.lastNoteFreq.store (f);

        level = velocity;
        vel = velocity;
        mpeBend = 0.0f;
        pressure = 0.0f;
        slide = 0.0f;

        for (int u = 0; u < kMaxUnison; ++u)
        {
            st1[u] = {};
            st2[u] = {};
            st3[u] = {};
            if (u > 0)                                   // unison voices start at random phases
            {
                st1[u].phase = rng.nextFloat();
                st2[u].phase = rng.nextFloat();
                st3[u].phase = rng.nextFloat();
            }
        }
        lfoPhase = 0.0f;
        lfo2Phase = 0.0f;
        held = rng.nextFloat() * 2.0f - 1.0f;
        held2 = rng.nextFloat() * 2.0f - 1.0f;
        for (auto& s : f1a) s.reset();
        for (auto& s : f1b) s.reset();
        for (auto& s : f2)  s.reset();
        for (auto& v : pk) v = 0.0f;
        brown = 0.0f;
        ampEnv.noteOn();
        modEnv.noteOn();
        env2.noteOn();
    }

    // Mono/legato: change pitch without retriggering the envelopes.
    void legatoNote (int midiNote)
    {
        const float cur = baseFreq * std::exp2 (glideOct);
        const float f = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
        baseFreq = f;
        noteNumber = midiNote;
        glideOct = params.glide->load() > 0.5f ? std::log2 (cur / f) : 0.0f;
        viz.lastNoteFreq.store (f);
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            modEnv.noteOff();
            env2.noteOff();
        }
        else
        {
            ampEnv.reset();
            modEnv.reset();
            env2.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    // 0 white, 1 pink (Paul Kellet filter), 2 brown (leaky integrator); roughly -1..1
    float nextNoise (int type)
    {
        const float white = rng.nextFloat() * 2.0f - 1.0f;

        if (type == 1)
        {
            pk[0] = 0.99886f * pk[0] + white * 0.0555179f;
            pk[1] = 0.99332f * pk[1] + white * 0.0750759f;
            pk[2] = 0.96900f * pk[2] + white * 0.1538520f;
            pk[3] = 0.86650f * pk[3] + white * 0.3104856f;
            pk[4] = 0.55000f * pk[4] + white * 0.5329522f;
            pk[5] = -0.7616f * pk[5] - white * 0.0168980f;
            const float pink = pk[0] + pk[1] + pk[2] + pk[3] + pk[4] + pk[5] + pk[6] + white * 0.5362f;
            pk[6] = white * 0.115926f;
            return pink * 0.11f;
        }

        if (type == 2)
        {
            brown = (brown + 0.02f * white) / 1.02f;
            return juce::jlimit (-1.0f, 1.0f, brown * 3.5f);
        }

        return white;
    }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive())
            return;

        const auto  sr      = (float) getSampleRate();
        const int   wave1   = (int) params.wave1->load();
        const int   wave2   = (int) params.wave2->load();
        const float pos1    = params.pos1->load();
        const float pos2    = params.pos2->load();
        const int   wave3   = (int) params.wave3->load();
        const float pos3    = params.pos3->load();
        const float level3  = params.level3->load();
        const float phase3  = params.phase3->load();
        const float root3Hz = (float) juce::MidiMessage::getMidiNoteInHertz ((int) params.root3->load());
        const float root1Hz = (float) juce::MidiMessage::getMidiNoteInHertz ((int) params.root1->load());
        const float root2Hz = (float) juce::MidiMessage::getMidiNoteInHertz ((int) params.root2->load());
        const float octave2 = params.octave2->load();
        const float detune  = params.detune->load();
        const float mix     = params.mix->load();
        const float cutoff  = params.cutoff->load();
        const float res     = params.resonance->load();
        const float noiseLevel = params.noiseLevel->load();
        const int   noiseType  = (int) params.noiseType->load();
        const float phase1 = params.phase1->load();
        const float phase2 = params.phase2->load();

        // LFO 1 (with the legacy routes) and LFO 2
        const int   shape   = (int) params.lfoShape->load();
        const float bpm     = viz.bpm.load();
        const float lfoRate = Sync::lfoHz ((int) params.lfoSync->load(), params.lfoRate->load(), bpm);
        const int   shape2  = juce::jlimit (0, 5, (int) params.lfo2Shape->load());
        const float lfo2Rate = Sync::lfoHz ((int) params.lfo2Sync->load(), params.lfo2Rate->load(), bpm);
        const int   t1 = (int) params.lfoTarget1->load();
        const int   t2 = (int) params.lfoTarget2->load();
        const float a1 = params.lfoAmt1->load();
        const float a2 = params.lfoAmt2->load();
        const int   mt = (int) params.mTarget->load();
        const float ma = params.mAmt->load();

        // mod matrix
        int   mxS[ParamRefs::numMatrix], mxD[ParamRefs::numMatrix];
        float mxA[ParamRefs::numMatrix];
        for (int s = 0; s < ParamRefs::numMatrix; ++s)
        {
            mxS[s] = (int) params.mxSrc[(size_t) s]->load();
            mxD[s] = (int) params.mxDst[(size_t) s]->load();
            mxA[s] = params.mxAmt[(size_t) s]->load();
        }

        // wheels, aftertouch, MPE
        const int   mwT   = (int) params.mwTarget->load();
        const int   mwRoute = mwT == 15 ? 0 : (mwT > 15 ? mwT - 1 : mwT);      // wheel list -> shared target numbers
        const float mwA   = params.mwAmt->load();
        const float wheel = viz.modWheel.load();
        const bool  mpeOn = params.mpe->load() > 0.5f;
        const float bendSemis = viz.pitchBend.load() * params.bendRange->load()
                              + (mpeOn ? mpeBend * params.mpeRange->load() : 0.0f);
        const float bendMul = bendSemis != 0.0f ? std::exp2 (bendSemis / 12.0f) : 1.0f;
        const float touch = juce::jmax (viz.aftertouch.load(), pressure);
        const float keyM  = juce::jlimit (-1.0f, 1.0f, (float) (noteNumber - 60) / 48.0f);
        float lfoScale = 1.0f;                           // "LFO Depth" target: the wheel scales both LFO routes
        if (mwT == 15)
            lfoScale = mwA >= 0.0f ? 1.0f - mwA + mwA * wheel : 1.0f - std::abs (mwA) * wheel;

        // unison, tuning, glide
        const int   uni      = juce::jlimit (1, kMaxUnison, (int) params.uniVoices->load());
        const float uniDet   = params.uniDetune->load();
        const float uniSpread = params.uniSpread->load();
        const float tuneRatio = std::exp2 (params.tune->load() / 1200.0f);
        const float glideMs  = params.glide->load();
        const float glideCoef = glideMs > 0.5f ? std::exp (-1.0f / (glideMs * 0.001f * sr)) : 0.0f;

        float sp[kMaxUnison], gl[kMaxUnison], gr[kMaxUnison];
        for (int u = 0; u < uni; ++u)
        {
            sp[u] = uni > 1 ? 2.0f * (float) u / (float) (uni - 1) - 1.0f : 0.0f;
            const float a = (sp[u] * uniSpread + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            gl[u] = std::cos (a) * 1.41421356f;          // equal power; centre = 1.0
            gr[u] = std::sin (a) * 1.41421356f;
        }
        const float uniNorm = 1.0f / std::sqrt ((float) uni);

        // filters
        const int   fType   = juce::jlimit (0, 4, (int) params.fType->load());
        const int   f2Type  = juce::jlimit (0, 4, (int) params.f2Type->load());
        const int   mode1   = FilterMath::mode1 (fType);
        const int   mode2   = FilterMath::mode2 (f2Type);
        const float keyTrack = params.keyTrack->load();
        const float keyRatio = keyTrack > 0.0f ? std::pow (baseFreq / 261.63f, keyTrack) : 1.0f;
        const float f2Cut   = params.f2Cutoff->load();
        const float f2Q     = params.f2Res->load();

        // choice index 7+ selects a built-in wavetable; it plays like the "Wavetable" source (4)
        const OscSource* src1 = wave1 >= Builtin::firstIndex ? Builtin::get (wave1) : sources[0].get();
        const OscSource* src2 = wave2 >= Builtin::firstIndex ? Builtin::get (wave2) : sources[1].get();
        const int waveE1 = Builtin::effective (wave1), waveE2 = Builtin::effective (wave2);
        const OscSource* src3 = wave3 >= Builtin::firstIndex ? Builtin::get (wave3) : sources[2].get();
        const int waveE3 = Builtin::effective (wave3);
        const LfoTable*  tbl  = lfoTable.get();

        ampEnv.setParameters (params.attack->load(), params.decay->load(),
                              params.sustain->load(), params.release->load());
        modEnv.setParameters (params.mAttack->load(), params.mDecay->load(),
                              params.mSustain->load(), params.mRelease->load());
        env2.setParameters (params.e2Attack->load(), params.e2Decay->load(),
                            params.e2Sustain->load(), params.e2Release->load());

        const float osc2Ratio = std::pow (2.0f, octave2 + detune / 1200.0f);
        const float osc3Ratio = std::pow (2.0f, params.octave3->load() + params.detune3->load() / 1200.0f);
        const float maxFc     = juce::jmin (20000.0f, sr * 0.45f);
        const float maxFreq   = sr * 0.45f;
        const bool  stereoOut = out.getNumChannels() > 1;

        float lastP1 = pos1, lastP2 = pos2, lastP3 = pos3, lastLfo = 0.0f, lastLfo2 = 0.0f;
        float srcM[10] = {}, srcU[10] = {};
        srcM[5] = srcU[5] = vel;
        srcM[6] = keyM;  srcU[6] = 0.5f + 0.5f * keyM;
        srcM[7] = srcU[7] = wheel;
        srcM[8] = srcU[8] = touch;
        srcM[9] = srcU[9] = slide;

        for (int i = 0; i < num; ++i)
        {
            const float ae = ampEnv.next();
            const float me = modEnv.next();
            const float e2 = env2.next();

            // --- LFOs ---
            const float lfo = Osc::lfoShapeValue (shape, lfoPhase, tbl, held);
            lastLfo = lfo;
            lfoPhase += lfoRate / sr;
            if (lfoPhase >= 1.0f)
            {
                lfoPhase -= std::floor (lfoPhase);
                held = rng.nextFloat() * 2.0f - 1.0f;       // new value for the Random shape
            }
            const float lfoU = 0.5f + 0.5f * lfo;

            const float lfo2 = Osc::lfoShapeValue (shape2, lfo2Phase, nullptr, held2);
            lastLfo2 = lfo2;
            lfo2Phase += lfo2Rate / sr;
            if (lfo2Phase >= 1.0f)
            {
                lfo2Phase -= std::floor (lfo2Phase);
                held2 = rng.nextFloat() * 2.0f - 1.0f;
            }

            srcM[1] = lfo;   srcU[1] = lfoU;
            srcM[2] = lfo2;  srcU[2] = 0.5f + 0.5f * lfo2;
            srcM[3] = srcU[3] = me;
            srcM[4] = srcU[4] = e2;

            // --- modulation routing ---
            Mods M;
            M.noise = noiseLevel;
            M.p1 = pos1;
            M.p2 = pos2;
            M.p3 = pos3;
            applyMod (M, t1, a1 * lfoScale, lfo, lfoU);
            applyMod (M, t2, a2 * lfoScale, lfo, lfoU);
            applyMod (M, mt, ma, me, me);
            applyMod (M, mwRoute, mwA, wheel, wheel);
            for (int s = 0; s < ParamRefs::numMatrix; ++s)
                if (mxS[s] > 0 && mxS[s] < 10)
                    applyMod (M, mxD[s], mxA[s], srcM[mxS[s]], srcU[mxS[s]]);

            M.p1 = juce::jlimit (0.0f, 1.0f, M.p1);
            M.p2 = juce::jlimit (0.0f, 1.0f, M.p2);
            M.p3 = juce::jlimit (0.0f, 1.0f, M.p3);
            M.noise = juce::jlimit (0.0f, 1.0f, M.noise);
            lastP1 = M.p1;
            lastP2 = M.p2;
            lastP3 = M.p3;

            // --- pitch (glide, tuning, bend, modulation) ---
            if (glideOct != 0.0f)
            {
                glideOct *= glideCoef;
                if (std::abs (glideOct) < 1.0e-4f)
                    glideOct = 0.0f;
            }
            const float baseHz = baseFreq * tuneRatio * bendMul * (glideOct != 0.0f ? std::exp2 (glideOct) : 1.0f);
            const float freq1 = baseHz * (M.pitch1 != 0.0f ? std::exp2 (M.pitch1) : 1.0f);
            const float freq2 = baseHz * osc2Ratio * (M.pitch2 != 0.0f ? std::exp2 (M.pitch2) : 1.0f);
            const float freq3 = baseHz * osc3Ratio * (M.pitch3 != 0.0f ? std::exp2 (M.pitch3) : 1.0f);
            const float cents = juce::jmax (0.0f, uniDet + M.uniCents);

            // --- oscillators (each one is a stack of 'uni' detuned copies, spread across the stereo field) ---
            float oscL = 0.0f, oscR = 0.0f;
            for (int u = 0; u < uni; ++u)
            {
                const float dr = uni > 1 ? std::exp2 (sp[u] * cents / 1200.0f) : 1.0f;
                const float f1 = juce::jmin (freq1 * dr, maxFreq);
                const float f2h = juce::jmin (freq2 * dr, maxFreq);
                const float o1 = renderOsc (waveE1, src1, st1[u], f1, f1 / sr, M.p1, root1Hz, sr, phase1);
                const float o2 = renderOsc (waveE2, src2, st2[u], f2h, f2h / sr, M.p2, root2Hz, sr, phase2);
                float s = (1.0f - mix) * o1 * M.lvl1 + mix * o2 * M.lvl2;
                if (level3 > 0.0f)                           // oscillator 3 is added on top of the 1/2 blend
                {
                    const float f3 = juce::jmin (freq3 * dr, maxFreq);
                    s += level3 * M.lvl3 * renderOsc (waveE3, src3, st3[u], f3, f3 / sr, M.p3, root3Hz, sr, phase3);
                }
                oscL += s * gl[u];
                oscR += s * gr[u];
            }
            oscL *= uniNorm;
            oscR *= uniNorm;

            if (M.noise > 0.0f)
            {
                const float nz = nextNoise (noiseType) * M.noise;   // noise goes through the filters and envelope too
                oscL += nz;
                oscR += nz;
            }

            // --- filter 1 (LP 12 / LP 24 / HP / BP / notch), then optional filter 2 ---
            const float fc = juce::jlimit (20.0f, maxFc, cutoff * keyRatio * (M.cutOct != 0.0f ? std::exp2 (M.cutOct) : 1.0f));
            const float q  = juce::jlimit (0.5f, 12.0f, res * (M.resOct != 0.0f ? std::exp2 (M.resOct) : 1.0f));
            c1a.set (fc, q, sr);
            if (fType == 1)
                c1b.set (fc, 0.7071f, sr);

            float L = f1a[0].run (c1a, oscL, mode1);
            float R = f1a[1].run (c1a, oscR, mode1);
            if (fType == 1)
            {
                L = f1b[0].run (c1b, L, 0);
                R = f1b[1].run (c1b, R, 0);
            }
            if (f2Type > 0)
            {
                const float fc2 = juce::jlimit (20.0f, maxFc, f2Cut * (M.cut2Oct != 0.0f ? std::exp2 (M.cut2Oct) : 1.0f));
                c2.set (fc2, juce::jlimit (0.5f, 12.0f, f2Q), sr);
                L = f2[0].run (c2, L, mode2);
                R = f2[1].run (c2, R, mode2);
            }

            // --- amplitude and pan ---
            const float amp = ae * level * M.amp * 0.3f;
            const float pan = juce::jlimit (-1.0f, 1.0f, M.pan);
            L *= amp * (pan > 0.0f ? 1.0f - pan : 1.0f);
            R *= amp * (pan < 0.0f ? 1.0f + pan : 1.0f);

            if (! std::isfinite (L) || ! std::isfinite (R))      // never pass on a broken sample: silence this voice
            {
                for (auto& s : f1a) s.reset();
                for (auto& s : f1b) s.reset();
                for (auto& s : f2)  s.reset();
                ampEnv.reset();
                modEnv.reset();
                env2.reset();
                clearCurrentNote();
                break;
            }

            if (stereoOut)
            {
                out.addSample (0, start + i, L);
                out.addSample (1, start + i, R);
            }
            else
            {
                out.addSample (0, start + i, 0.5f * (L + R));
            }

            if (! ampEnv.isActive())
            {
                clearCurrentNote();
                break;
            }
        }

        // share live values with the GUI (last voice to render wins)
        viz.pos1.store (lastP1);
        viz.pos2.store (lastP2);
        viz.pos3.store (lastP3);
        viz.lfoPhase.store (lfoPhase);
        viz.lfoValue.store (lastLfo);
        viz.ampStage.store (ampEnv.getStage());
        viz.ampLevel.store (ampEnv.getLevel());
        viz.ampProgress.store (ampEnv.getProgress());
        viz.modStage.store (modEnv.getStage());
        viz.modLevel.store (modEnv.getLevel());
        viz.modProgress.store (modEnv.getProgress());
        viz.lfo2Phase.store (lfo2Phase);
        viz.lfo2Value.store (lastLfo2);
        viz.e2Stage.store (env2.getStage());
        viz.e2Level.store (env2.getLevel());
        viz.e2Progress.store (env2.getProgress());
    }

private:
    const ParamRefs& params;
    const Sources& sources;
    const LfoPtr& lfoTable;
    VizState& viz;

    Envelope ampEnv, modEnv, env2;
    juce::Random rng;
    float pk[7] = {};
    float brown = 0.0f;
    OscState st1[kMaxUnison], st2[kMaxUnison], st3[kMaxUnison];
    float baseFreq = 440.0f, level = 0.0f, vel = 0.0f;
    float lfoPhase = 0.0f, held = 0.0f, lfo2Phase = 0.0f, held2 = 0.0f;
    float glideOct = 0.0f;
    int   noteNumber = 60;
    SvfCoef c1a, c1b, c2;
    Svf f1a[2], f1b[2], f2[2];
};

//==============================================================================
// Synthesiser with mono / legato modes, glide support and per-note (MPE) controllers.
class ModSynthesiser : public juce::Synthesiser
{
public:
    ModSynthesiser (const ParamRefs& p, VizState& v) : params (p), viz (v) {}

    void noteOn (int ch, int note, float vel) override
    {
        const int mode = (int) params.voiceMode->load();

        if (mode == 0)
        {
            stack.clear();
            juce::Synthesiser::noteOn (ch, note, vel);

            const juce::ScopedLock sl (lock);
            for (auto* v : voices)
                if (v->isKeyDown() && v->getCurrentlyPlayingNote() == note)
                    if (auto* sv = dynamic_cast<SynthVoice*> (v))
                    {
                        sv->midiChannel = ch;                       // MPE: this note's channel
                        sv->mpeBend  = chBend[ch & 15];
                        sv->pressure = chPressure[ch & 15];
                        sv->slide    = chSlide[ch & 15];
                    }
            return;
        }

        const juce::ScopedLock sl (lock);
        const bool wasHeld = ! stack.isEmpty();
        stack.removeFirstMatchingValue (note);
        stack.add (note);
        lastVelocity = vel;

        auto* v = dynamic_cast<SynthVoice*> (voices[0]);
        if (v == nullptr || sounds.isEmpty())
            return;

        if (mode == 2 && wasHeld && v->isVoiceActive())
        {
            v->legatoNote (note);                                   // legato: slide, no retrigger
        }
        else
        {
            startVoice (v, sounds.getFirst().get(), ch, note, vel);
            v->midiChannel = ch;
        }
    }

    void noteOff (int ch, int note, float vel, bool allowTailOff) override
    {
        const int mode = (int) params.voiceMode->load();

        if (mode == 0)
        {
            stack.clear();
            juce::Synthesiser::noteOff (ch, note, vel, allowTailOff);
            return;
        }

        const juce::ScopedLock sl (lock);
        stack.removeFirstMatchingValue (note);
        auto* v = dynamic_cast<SynthVoice*> (voices[0]);
        if (v == nullptr)
            return;

        if (! stack.isEmpty())
        {
            const int back = stack.getLast();                       // fall back to the previous held key
            if (v->isVoiceActive())
                v->legatoNote (back);
            else if (! sounds.isEmpty())
                startVoice (v, sounds.getFirst().get(), ch, back, lastVelocity);
        }
        else if (v->isVoiceActive())
        {
            stopVoice (v, vel, allowTailOff);
        }
    }

    void allNotesOff (int ch, bool allowTailOff) override
    {
        stack.clear();
        juce::Synthesiser::allNotesOff (ch, allowTailOff);
    }

    void handlePitchWheel (int ch, int value) override
    {
        const float b = juce::jlimit (-1.0f, 1.0f, (float) (value - 8192) / 8192.0f);
        chBend[ch & 15] = b;
        if (params.mpe->load() > 0.5f && ch != 1)
            forVoicesOnChannel (ch, [b] (SynthVoice& v) { v.mpeBend = b; });
        else
            viz.pitchBend.store (b);
    }

    void handleChannelPressure (int ch, int value) override
    {
        const float p = (float) value / 127.0f;
        chPressure[ch & 15] = p;
        if (params.mpe->load() > 0.5f && ch != 1)
            forVoicesOnChannel (ch, [p] (SynthVoice& v) { v.pressure = p; });
        else
            viz.aftertouch.store (p);
    }

    void handleAftertouch (int, int note, int value) override
    {
        const float p = (float) value / 127.0f;
        const juce::ScopedLock sl (lock);
        for (auto* v : voices)
            if (v->getCurrentlyPlayingNote() == note)
                if (auto* sv = dynamic_cast<SynthVoice*> (v))
                    sv->pressure = p;
    }

    void handleController (int ch, int cc, int value) override
    {
        if (cc == 1)
        {
            viz.modWheel.store ((float) value / 127.0f);
        }
        else if (cc == 74 && params.mpe->load() > 0.5f && ch != 1)
        {
            const float s = (float) value / 127.0f;
            chSlide[ch & 15] = s;
            forVoicesOnChannel (ch, [s] (SynthVoice& v) { v.slide = s; });
        }
        else
        {
            juce::Synthesiser::handleController (ch, cc, value);    // sustain pedal etc.
        }
    }

private:
    template <typename F>
    void forVoicesOnChannel (int ch, F&& fn)
    {
        const juce::ScopedLock sl (lock);
        for (auto* v : voices)
            if (auto* sv = dynamic_cast<SynthVoice*> (v))
                if (sv->midiChannel == ch && v->isVoiceActive())
                    fn (*sv);
    }

    const ParamRefs& params;
    VizState& viz;
    juce::Array<int> stack;
    float lastVelocity = 0.8f;
    float chBend[16] = {}, chPressure[16] = {}, chSlide[16] = {};
};
} // namespace

//==============================================================================
ModSynthAudioProcessor::ModSynthAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    params.bind (apvts);
    formatManager.registerBasicFormats();
    (void) Builtin::tables();                 // build the built-in wavetables now, never on the audio thread

    synth = std::make_unique<ModSynthesiser> (params, viz);
    for (int i = 0; i < 8; ++i)
        synth->addVoice (new SynthVoice (params, audioSources, audioLfo, viz));
    synth->addSound (new SynthSound());

    for (int i = 0; i < 6; ++i)
        fxOrder[(size_t) i].store (i);
}

juce::AudioProcessorValueTreeState::ParameterLayout ModSynthAudioProcessor::createLayout()
{
    using namespace juce;
    using FA = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct  = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto amt  = [] (float v, int) { return String (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + " %"; };
    auto secs = [] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms"
                                                    : String (v, 2) + " s"; };
    auto noteName = [] (int v, int) { return MidiMessage::getMidiNoteName (v, true, true, 3); };

    const StringArray waves   = Builtin::waveChoices();      // the 7 sources + the built-in wavetables
    const StringArray shapes  { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Custom" };
    const StringArray baseTargets { "Off", "Osc1 Pitch", "Osc2 Pitch", "Osc1 WT Pos", "Osc2 WT Pos",
                                "Osc1 Level", "Osc2 Level", "Cutoff", "Resonance", "Amp", "Noise Level",
                                "Filter2 Cutoff", "Unison Detune", "Pitch (all)", "Pan" };
    const StringArray osc3Targets { "Osc3 Pitch", "Osc3 WT Pos", "Osc3 Level" };
    StringArray targets = baseTargets;
    targets.addArray (osc3Targets);              // 15-17, after the v8 targets so old presets keep their numbers
    const StringArray matrixSources { "None", "LFO 1", "LFO 2", "Mod Env", "Env 2", "Velocity", "Key",
                                      "Mod Wheel", "Aftertouch", "Slide" };

    // Oscillator 1
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "wave", 1 }, "Osc1 Source", waves, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pos1", 1 }, "Osc1 Position",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "root1", 1 }, "Osc1 Root Note", 0, 127, 60,
                 AudioParameterIntAttributes().withStringFromValueFunction (noteName)));

    // Oscillator 2
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "wave2", 1 }, "Osc2 Source", waves, 2));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pos2", 1 }, "Osc2 Position",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "root2", 1 }, "Osc2 Root Note", 0, 127, 60,
                 AudioParameterIntAttributes().withStringFromValueFunction (noteName)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "octave2", 1 }, "Osc2 Octave", -2, 2, 0,
                 AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                 { return String (v > 0 ? "+" : "") + String (v) + " oct"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "detune", 1 }, "Osc2 Detune",
                 NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 7.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return String (v > 0.0f ? "+" : "") + String (v, 1) + " ct"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Osc Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (pct)));

    // Oscillator phase (shifts the waveform, so the sum of the two oscillators changes shape)
    auto deg = [] (float v, int) { return String (roundToInt (v * 360.0f)) + " deg"; };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phase1", 1 }, "Osc1 Phase",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (deg)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phase2", 1 }, "Osc2 Phase",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (deg)));

    // Oscillator 3 (added on top of the osc 1 / osc 2 blend; silent until its level is raised)
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "wave3", 1 }, "Osc3 Source", waves, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pos3", 1 }, "Osc3 Position",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "root3", 1 }, "Osc3 Root Note", 0, 127, 60,
                 AudioParameterIntAttributes().withStringFromValueFunction (noteName)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "octave3", 1 }, "Osc3 Octave", -2, 2, -1,
                 AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                 { return String (v > 0 ? "+" : "") + String (v) + " oct"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "detune3", 1 }, "Osc3 Detune",
                 NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return String (v > 0.0f ? "+" : "") + String (v, 1) + " ct"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phase3", 1 }, "Osc3 Phase",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (deg)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "level3", 1 }, "Osc3 Level",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));

    // Noise (added to the oscillator mix)
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "noiseType", 1 }, "Noise Type",
                 StringArray { "White", "Pink", "Brown" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "noiseLevel", 1 }, "Noise Level",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));

    // Filter
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", 1 }, "Cutoff",
                 NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 1200.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "resonance", 1 }, "Resonance",
                 NormalisableRange<float> (0.5f, 10.0f, 0.0f, 0.5f), 1.5f,
                 FA().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); })));

    // LFO: shape, rate and two routing slots (each with its own target and bipolar amount)
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfoShape", 1 }, "LFO Shape", shapes, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lfoRate", 1 }, "LFO Rate",
                 NormalisableRange<float> (0.05f, 20.0f, 0.0f, 0.4f), 2.0f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfoSync", 1 }, "LFO Sync", Sync::names(), 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfoTarget1", 1 }, "LFO Route A", targets, 7));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lfoAmt1", 1 }, "LFO Amount A",
                 NormalisableRange<float> (-1.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (amt)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfoTarget2", 1 }, "LFO Route B", targets, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lfoAmt2", 1 }, "LFO Amount B",
                 NormalisableRange<float> (-1.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (amt)));

    // Amp envelope
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.01f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Decay",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.1f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sustain", 1 }, "Sustain",
                 NormalisableRange<float> (0.0f, 1.0f), 0.8f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release",
                 NormalisableRange<float> (0.01f, 5.0f, 0.0f, 0.4f), 0.4f, FA().withStringFromValueFunction (secs)));

    // Mod envelope (routable)
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mAttack", 1 }, "Mod Attack",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.01f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mDecay", 1 }, "Mod Decay",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.4f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mSustain", 1 }, "Mod Sustain",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mRelease", 1 }, "Mod Release",
                 NormalisableRange<float> (0.01f, 5.0f, 0.0f, 0.4f), 0.3f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mTarget", 1 }, "Mod Env Target", targets, 7));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mAmt", 1 }, "Mod Env Amount",
                 NormalisableRange<float> (-1.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (amt)));

    // Mod wheel + pitch wheel + tempo for hosts that do not send one (the standalone app)
    StringArray wheelTargets = baseTargets;
    wheelTargets.add ("LFO Depth");              // index 15
    wheelTargets.addArray (osc3Targets);         // 16-18
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mwTarget", 1 }, "Mod Wheel Target", wheelTargets, 7));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mwAmt", 1 }, "Mod Wheel Amount",
                 NormalisableRange<float> (-1.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (amt)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "bendRange", 1 }, "Pitch Bend Range", 1, 12, 2,
                 AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + " st"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "Tempo (no host)",
                 NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; })));

    // Effects: distortion -> delay -> reverb
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dsType", 1 }, "Dist Type",
                 StringArray { "Soft", "Hard", "Fold" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dsDrive", 1 }, "Dist Drive",
                 NormalisableRange<float> (0.0f, 1.0f), 0.3f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dsMix", 1 }, "Dist Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dlSync", 1 }, "Delay Sync", Sync::names(), 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dlTime", 1 }, "Delay Time",
                 NormalisableRange<float> (20.0f, 1500.0f, 0.0f, 0.5f), 350.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dlFeedback", 1 }, "Delay Feedback",
                 NormalisableRange<float> (0.0f, 0.92f), 0.35f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dlMix", 1 }, "Delay Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rvSize", 1 }, "Reverb Size",
                 NormalisableRange<float> (0.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rvDamp", 1 }, "Reverb Damping",
                 NormalisableRange<float> (0.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rvMix", 1 }, "Reverb Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));

    // ---- v8: voice, unison, glide, tuning, MPE ----
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "uniVoices", 1 }, "Unison Voices", 1, 7, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "uniDetune", 1 }, "Unison Detune",
                 NormalisableRange<float> (0.0f, 100.0f, 0.1f), 18.0f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ct"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "uniSpread", 1 }, "Unison Spread",
                 NormalisableRange<float> (0.0f, 1.0f), 0.7f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "voiceMode", 1 }, "Voice Mode",
                 StringArray { "Poly", "Mono", "Legato" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, "Glide",
                 NormalisableRange<float> (0.0f, 2000.0f, 0.0f, 0.4f), 0.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return v < 1.0f ? String ("Off") : (v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Master Tune",
                 NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v > 0.0f ? "+" : "") + String (v, 1) + " ct"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "mpe", 1 }, "MPE Mode", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "mpeRange", 1 }, "MPE Bend Range", 1, 96, 48,
                 AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + " st"; })));

    // ---- filters ----
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "fType", 1 }, "Filter Type",
                 StringArray { "LP 12", "LP 24", "HP 12", "BP", "Notch" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "keyTrack", 1 }, "Filter Key Track",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "f2Type", 1 }, "Filter 2 Type",
                 StringArray { "Off", "LP 12", "HP 12", "BP", "Notch" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "f2Cutoff", 1 }, "Filter 2 Cutoff",
                 NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 8000.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "f2Res", 1 }, "Filter 2 Resonance",
                 NormalisableRange<float> (0.5f, 10.0f, 0.0f, 0.5f), 0.8f,
                 FA().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); })));

    // ---- LFO 2 and envelope 2 ----
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfo2Shape", 1 }, "LFO 2 Shape",
                 StringArray { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lfo2Rate", 1 }, "LFO 2 Rate",
                 NormalisableRange<float> (0.05f, 20.0f, 0.0f, 0.4f), 0.5f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfo2Sync", 1 }, "LFO 2 Sync", Sync::names(), 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "e2Attack", 1 }, "Env 2 Attack",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.01f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "e2Decay", 1 }, "Env 2 Decay",
                 NormalisableRange<float> (0.001f, 3.0f, 0.0f, 0.4f), 0.4f, FA().withStringFromValueFunction (secs)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "e2Sustain", 1 }, "Env 2 Sustain",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "e2Release", 1 }, "Env 2 Release",
                 NormalisableRange<float> (0.01f, 5.0f, 0.0f, 0.4f), 0.3f, FA().withStringFromValueFunction (secs)));

    // ---- modulation matrix (6 slots: source -> target, bipolar amount) ----
    for (int i = 1; i <= 6; ++i)
    {
        const auto n = String (i);
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mx" + n + "Src", 1 }, "Matrix " + n + " Source", matrixSources, 0));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mx" + n + "Dst", 1 }, "Matrix " + n + " Target", targets, 0));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mx" + n + "Amt", 1 }, "Matrix " + n + " Amount",
                     NormalisableRange<float> (-1.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (amt)));
    }

    // ---- arpeggiator / sequencer ----
    {
        StringArray modes, rates;
        for (auto* m : ArpInfo::modeNames) modes.add (m);
        for (auto* r : ArpInfo::rateNames) rates.add (r);
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "arpMode", 1 }, "Arp Mode", modes, 0));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "arpRate", 1 }, "Arp Rate", rates, 2));
    }
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "arpGate", 1 }, "Arp Gate",
                 NormalisableRange<float> (0.05f, 1.0f), 0.6f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "arpOct", 1 }, "Arp Octaves", 1, 4, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "arpSwing", 1 }, "Arp Swing",
                 NormalisableRange<float> (0.0f, 0.5f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "arpLatch", 1 }, "Arp Latch", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seqLen", 1 }, "Seq Length", 1, 16, 16));
    for (int i = 1; i <= 16; ++i)
    {
        const auto n = String (i);
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "seqOn" + n, 1 }, "Seq Step " + n + " On", true));
        p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seqPitch" + n, 1 }, "Seq Step " + n + " Pitch", -24, 24, 0,
                     AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                     { return String (v > 0 ? "+" : "") + String (v) + " st"; })));
    }

    // ---- chorus, phaser, EQ ----
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chRate", 1 }, "Chorus Rate",
                 NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.5f), 0.6f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chDepth", 1 }, "Chorus Depth",
                 NormalisableRange<float> (0.0f, 1.0f), 0.5f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chMix", 1 }, "Chorus Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phRate", 1 }, "Phaser Rate",
                 NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.5f), 0.4f,
                 FA().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phDepth", 1 }, "Phaser Depth",
                 NormalisableRange<float> (0.0f, 1.0f), 0.7f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phFeedback", 1 }, "Phaser Feedback",
                 NormalisableRange<float> (0.0f, 0.9f), 0.4f, FA().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phMix", 1 }, "Phaser Mix",
                 NormalisableRange<float> (0.0f, 1.0f), 0.0f, FA().withStringFromValueFunction (pct)));
    auto dB = [] (float v, int) { return String (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "eqLow", 1 }, "EQ Low",
                 NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, FA().withStringFromValueFunction (dB)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "eqMid", 1 }, "EQ Mid",
                 NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, FA().withStringFromValueFunction (dB)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "eqMidFreq", 1 }, "EQ Mid Freq",
                 NormalisableRange<float> (200.0f, 8000.0f, 0.0f, 0.4f), 1000.0f,
                 FA().withStringFromValueFunction ([] (float v, int)
                 { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "eqHigh", 1 }, "EQ High",
                 NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, FA().withStringFromValueFunction (dB)));

    // effect on/off switches (the order is stored in the state, see setFxOrder)
    for (int i = 0; i < 6; ++i)
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { FxInfo::onIds[i], 1 },
                     String (FxInfo::names[i]) + " On", true));

    // Master
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Master Gain",
                 NormalisableRange<float> (0.0f, 1.0f), 0.8f, FA().withStringFromValueFunction (pct)));

    return { p.begin(), p.end() };
}

//==============================================================================
bool ModSynthAudioProcessor::decodeFile (const juce::File& file, std::vector<float>& mono, double& sampleRate)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return false;

    // cap at 60 seconds to keep memory and load time sensible
    const juce::int64 maxSamples = (juce::int64) (reader->sampleRate * 60.0);
    const int n = (int) juce::jmin (reader->lengthInSamples, maxSamples);
    if (n < 8)
        return false;

    const int numCh = (int) juce::jmax (1u, reader->numChannels);
    juce::AudioBuffer<float> buf (numCh, n);
    reader->read (&buf, 0, n, 0, true, true);

    mono.assign ((size_t) n, 0.0f);
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* r = buf.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            mono[(size_t) i] += r[i];
    }
    for (auto& v : mono) v /= (float) numCh;

    sampleRate = reader->sampleRate;
    return true;
}

void ModSynthAudioProcessor::retire (std::shared_ptr<const void> old)
{
    if (old == nullptr)
        return;
    graveyard.push_back (std::move (old));          // never free a table on the audio thread
    if (graveyard.size() > 6)
        graveyard.erase (graveyard.begin());
}

bool ModSynthAudioProcessor::loadSource (int osc, const juce::File& file)
{
    if (osc < 0 || osc > 2)
        return false;

    std::vector<float> mono;
    double sr = 44100.0;
    if (! decodeFile (file, mono, sr))
        return false;

    auto src = makeOscSource (file.getFileNameWithoutExtension(), std::move (mono), sr);
    if (src == nullptr)
        return false;

    std::shared_ptr<const OscSource> old;
    {
        const juce::SpinLock::ScopedLockType lock (sourceLock);
        old = published[(size_t) osc];
        published[(size_t) osc] = src;
    }
    retire (old);

    apvts.state.setProperty ("srcPath" + juce::String (osc), file.getFullPathName(), nullptr);
    return true;
}

bool ModSynthAudioProcessor::loadLfo (const juce::File& file)
{
    std::vector<float> mono;
    double sr = 44100.0;
    if (! decodeFile (file, mono, sr))
        return false;

    auto tbl = makeLfoTable (file.getFileNameWithoutExtension(), mono);
    if (tbl == nullptr)
        return false;

    std::shared_ptr<const LfoTable> old;
    {
        const juce::SpinLock::ScopedLockType lock (sourceLock);
        old = publishedLfo;
        publishedLfo = tbl;
    }
    retire (old);

    apvts.state.setProperty ("lfoPath", file.getFullPathName(), nullptr);
    return true;
}

std::shared_ptr<const OscSource> ModSynthAudioProcessor::getSource (int osc) const
{
    const juce::SpinLock::ScopedLockType lock (sourceLock);
    return published[(size_t) juce::jlimit (0, 2, osc)];
}

std::shared_ptr<const LfoTable> ModSynthAudioProcessor::getLfo() const
{
    const juce::SpinLock::ScopedLockType lock (sourceLock);
    return publishedLfo;
}

void ModSynthAudioProcessor::reloadSourcesFromState()
{
    for (int i = 0; i < 3; ++i)
    {
        const juce::String path = apvts.state.getProperty ("srcPath" + juce::String (i)).toString();
        if (path.isNotEmpty())
        {
            juce::File f (path);
            if (f.existsAsFile())
                loadSource (i, f);
        }
    }

    const juce::String lfoPath = apvts.state.getProperty ("lfoPath").toString();
    if (lfoPath.isNotEmpty())
    {
        juce::File f (lfoPath);
        if (f.existsAsFile())
            loadLfo (f);
    }
}

//==============================================================================
void ModSynthAudioProcessor::prepareToPlay (double sampleRate, int)
{
    synth->setCurrentPlaybackSampleRate (sampleRate);
    arp.prepare (sampleRate);
    chorus.prepare (sampleRate);
    phaser.reset();
    eq.prepare (sampleRate);
    delayStale = true;
    reverbStale = true;

    fxSampleRate = sampleRate;
    reverb.setSampleRate (sampleRate);
    reverb.reset();

    const int delaySize = (int) (sampleRate * 6.0) + 4;               // up to 6 s of delay
    for (auto& b : delayBuf)
        b.assign ((size_t) delaySize, 0.0f);
    delayWrite = 0;
    delayLp = { 0.0f, 0.0f };

    sDrive.reset (sampleRate, 0.03);          sDrive.setCurrentAndTargetValue (params.dsDrive->load());
    sDistMix.reset (sampleRate, 0.03);        sDistMix.setCurrentAndTargetValue (params.dsMix->load());
    sDelaySamples.reset (sampleRate, 0.15);   sDelaySamples.setCurrentAndTargetValue (0.35f * (float) sampleRate);
    sDelayFb.reset (sampleRate, 0.03);        sDelayFb.setCurrentAndTargetValue (params.dlFeedback->load());
    sDelayMix.reset (sampleRate, 0.03);       sDelayMix.setCurrentAndTargetValue (params.dlMix->load());
}

bool ModSynthAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ModSynthAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    {
        // pick up newly loaded tables; if the GUI thread holds the lock this block, keep the old ones
        const juce::SpinLock::ScopedTryLockType lock (sourceLock);
        if (lock.isLocked())
        {
            audioSources = published;
            audioLfo = publishedLfo;
        }
    }

    const int numSamples = buffer.getNumSamples();

    // tempo: host tempo if there is one, otherwise the Tempo knob
    float bpm = params.tempo->load();
    bool hostHasTempo = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm(); b && std::isfinite (*b) && *b >= 1.0 && *b <= 999.0)
            {
                bpm = (float) *b;
                hostHasTempo = true;
            }
    viz.bpm.store (bpm);
    viz.hostTempo.store (hostHasTempo);

    // on-screen keyboard -> MIDI, then arpeggiator / sequencer
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    ArpSettings as;
    as.mode    = (int) params.arpMode->load();
    as.beats   = ArpInfo::rateBeats[juce::jlimit (0, 8, (int) params.arpRate->load())];
    as.gate    = params.arpGate->load();
    as.octaves = (int) params.arpOct->load();
    as.swing   = params.arpSwing->load();
    as.latch   = params.arpLatch->load() > 0.5f;
    as.seqLen  = (int) params.seqLen->load();
    for (size_t i = 0; i < 16; ++i)
    {
        as.seqPitch[i] = juce::roundToInt (params.seqPitch[i]->load());
        as.seqOn[i]    = params.seqOn[i]->load() > 0.5f;
    }
    arp.process (midi, numSamples, as, bpm);

    // synth (wheels, pressure, MPE and CC1 are handled inside the synthesiser, in sample order)
    buffer.clear();
    synth->renderNextBlock (buffer, midi, 0, numSamples);
    processFx (buffer, bpm);
    buffer.applyGain (params.gain->load());

    // last line of defence: an invalid sample would otherwise live on in the delay, reverb and filters
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const float* d = buffer.getReadPointer (c);
        for (int i = 0; i < numSamples; ++i)
            if (! std::isfinite (d[i]))
            {
                buffer.clear();
                clearFx();
                c = buffer.getNumChannels();
                break;
            }
    }

    // feed the analyzer
    {
        const float* l = buffer.getReadPointer (0);
        const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : l;
        int w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            scopeRing[(size_t) ((w + i) & (scopeSize - 1))] = 0.5f * (l[i] + r[i]);
        }
        scopeWrite.store ((w + numSamples) & (scopeSize - 1), std::memory_order_release);
    }

    bool anyActive = false;
    for (int i = 0; i < synth->getNumVoices(); ++i)
        if (synth->getVoice (i)->isVoiceActive())
            anyActive = true;
    viz.active.store (anyActive);
}

void ModSynthAudioProcessor::copyScope (float* dest, int numSamples) const
{
    numSamples = juce::jlimit (1, scopeSize, numSamples);
    const int w = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < numSamples; ++i)
        dest[i] = scopeRing[(size_t) ((w - numSamples + i + scopeSize) & (scopeSize - 1))];
}

//==============================================================================
// Effects chain: runs the six effects in the order stored in fxOrder
void ModSynthAudioProcessor::processFx (juce::AudioBuffer<float>& buffer, float bpm)
{
    const int  n      = buffer.getNumSamples();
    const bool stereo = buffer.getNumChannels() > 1;
    float* L = buffer.getWritePointer (0);
    float* R = stereo ? buffer.getWritePointer (1) : L;

    for (int slot = 0; slot < 6; ++slot)
    {
        const int fx = fxOrder[(size_t) slot].load();
        if (fx < 0 || fx > 5)
            continue;

        if (params.fxOn[(size_t) fx]->load() < 0.5f)
        {
            if (fx == 4) delayStale = true;
            if (fx == 5) reverbStale = true;
            continue;
        }

        switch (fx)
        {
            case 0: fxDistortion (L, R, n, stereo); break;
            case 1:
                if (params.chMix->load() > 0.001f)
                    chorus.process (L, R, n, stereo, params.chRate->load(), params.chDepth->load(), params.chMix->load(), fxSampleRate);
                break;
            case 2:
                if (params.phMix->load() > 0.001f)
                    phaser.process (L, R, n, stereo, params.phRate->load(), params.phDepth->load(),
                                    params.phFeedback->load(), params.phMix->load(), fxSampleRate);
                break;
            case 3:
            {
                const float lo = params.eqLow->load(), mi = params.eqMid->load(), hi = params.eqHigh->load();
                eq.update (lo, mi, params.eqMidFreq->load(), hi);
                if (std::abs (lo) > 0.05f || std::abs (mi) > 0.05f || std::abs (hi) > 0.05f)
                    eq.process (L, R, n, stereo);
                break;
            }
            case 4: fxDelay (L, R, n, stereo, bpm); break;
            default: fxReverb (L, R, n, stereo); break;
        }
    }
}

void ModSynthAudioProcessor::fxDistortion (float* L, float* R, int n, bool stereo)
{
    const int dsType = juce::jlimit (0, 2, (int) params.dsType->load());
    sDrive.setTargetValue (params.dsDrive->load());
    sDistMix.setTargetValue (params.dsMix->load());

    for (int i = 0; i < n; ++i)
    {
        const float drive = sDrive.getNextValue();
        const float mixv  = sDistMix.getNextValue();
        if (mixv < 0.0005f)
            continue;

        const float g = Fx::driveGain (drive) * Fx::preGain;
        L[i] = L[i] * (1.0f - mixv) + Fx::shape (dsType, L[i] * g) * Fx::wetScale * mixv;
        if (stereo)
            R[i] = R[i] * (1.0f - mixv) + Fx::shape (dsType, R[i] * g) * Fx::wetScale * mixv;
    }
}

// Empties every effect's memory (used when something invalid reached the output).
void ModSynthAudioProcessor::clearFx()
{
    chorus.clear();
    phaser.reset();
    eq.clear();
    for (auto& b : delayBuf) std::fill (b.begin(), b.end(), 0.0f);
    delayLp = { 0.0f, 0.0f };
    reverb.reset();
}

// ping-pong delay (free time in ms, or tempo-synced)
void ModSynthAudioProcessor::fxDelay (float* L, float* R, int n, bool stereo, float bpm)
{
    const int size = (int) delayBuf[0].size();
    if (size <= 8)
        return;

    if (delayStale)
    {
        for (auto& b : delayBuf) std::fill (b.begin(), b.end(), 0.0f);
        delayLp = { 0.0f, 0.0f };
        delayStale = false;
    }

    const int syncIdx = (int) params.dlSync->load();
    float delaySamples = syncIdx > 0
        ? Sync::beats (syncIdx) * 60.0f / juce::jmax (20.0f, bpm) * (float) fxSampleRate
        : params.dlTime->load() * 0.001f * (float) fxSampleRate;
    delaySamples = juce::jlimit (1.0f, (float) (size - 4), delaySamples);

    sDelaySamples.setTargetValue (delaySamples);
    sDelayFb.setTargetValue (params.dlFeedback->load());
    sDelayMix.setTargetValue (params.dlMix->load());

    const float lpC = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 5000.0f / (float) fxSampleRate);
    float* b0 = delayBuf[0].data();
    float* b1 = delayBuf[1].data();

    for (int i = 0; i < n; ++i)
    {
        const float ds = sDelaySamples.getNextValue();
        const float fb = sDelayFb.getNextValue();
        const float dm = sDelayMix.getNextValue();

        float rp = (float) delayWrite - ds;
        if (rp < 0.0f)
            rp += (float) size;
        const int   i0 = (int) rp;
        const float fr = rp - (float) i0;
        const int   i1 = (i0 + 1) % size;

        const float outL = b0[i0] + fr * (b0[i1] - b0[i0]);
        const float outR = b1[i0] + fr * (b1[i1] - b1[i0]);
        const float in   = stereo ? 0.5f * (L[i] + R[i]) : L[i];

        delayLp[0] += lpC * (outR * fb - delayLp[0]);        // damped feedback, left <- right
        b0[delayWrite] = in + delayLp[0];
        b1[delayWrite] = outL;                                // right <- left: ping-pong
        delayWrite = (delayWrite + 1) % size;

        L[i] += outL * dm;
        if (stereo)
            R[i] += outR * dm;
    }
}

void ModSynthAudioProcessor::fxReverb (float* L, float* R, int n, bool stereo)
{
    const float rm = params.rvMix->load();
    if (rm < 0.001f)
    {
        reverbStale = true;
        return;
    }
    if (reverbStale)
    {
        reverb.reset();
        reverbStale = false;
    }

    juce::Reverb::Parameters rp;
    rp.roomSize   = params.rvSize->load();
    rp.damping    = params.rvDamp->load();
    rp.wetLevel   = 0.5f * rm;
    rp.dryLevel   = 0.5f * (1.0f - 0.5f * rm);
    rp.width      = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);

    if (stereo) reverb.processStereo (L, R, n);
    else        reverb.processMono (L, n);
}

//==============================================================================
std::array<int, 6> ModSynthAudioProcessor::getFxOrder() const
{
    std::array<int, 6> o {};
    for (size_t i = 0; i < 6; ++i)
        o[i] = fxOrder[i].load();
    return o;
}

void ModSynthAudioProcessor::setFxOrder (const std::array<int, 6>& o)
{
    std::array<bool, 6> seen {};
    for (int v : o)
    {
        if (v < 0 || v > 5 || seen[(size_t) v])
            return;                                       // not a permutation: ignore
        seen[(size_t) v] = true;
    }

    juce::String text;
    for (size_t i = 0; i < 6; ++i)
    {
        fxOrder[i].store (o[i]);
        text << juce::String (o[i]);
    }
    apvts.state.setProperty ("fxOrder", text, nullptr);
}

void ModSynthAudioProcessor::applyFxOrderFromState()
{
    const auto text = apvts.state.getProperty ("fxOrder", "012345").toString();
    std::array<int, 6> o { 0, 1, 2, 3, 4, 5 };
    if (text.length() == 6)
        for (int i = 0; i < 6; ++i)
            o[(size_t) i] = text[i] - '0';
    setFxOrder (o);
}

//==============================================================================
void ModSynthAudioProcessor::resetToDefaults()
{
    // hardware-related settings are not part of a sound
    static const juce::StringArray keep { "tempo", "mpe", "mpeRange", "bendRange" };

    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! keep.contains (r->getParameterID()))
                r->setValueNotifyingHost (r->getDefaultValue());

    setFxOrder ({ 0, 1, 2, 3, 4, 5 });
}

void ModSynthAudioProcessor::loadPreset (int index)
{
    const auto& list = presetList();
    if (index < 0 || index >= (int) list.size())
        return;

    resetToDefaults();

    for (const auto& kv : list[(size_t) index].values)
        if (auto* r = apvts.getParameter (kv.first))
            r->setValueNotifyingHost (r->convertTo0to1 (kv.second));

    currentPreset = index;
    apvts.state.setProperty ("preset", index, nullptr);
}

int ModSynthAudioProcessor::getNumPrograms()    { return (int) presetList().size(); }
int ModSynthAudioProcessor::getCurrentProgram() { return currentPreset; }

// Hosts sometimes call this after restoring state; only act when the program really changes,
// so a restored project keeps its own tweaks.
void ModSynthAudioProcessor::setCurrentProgram (int index)
{
    if (index != currentPreset)
        loadPreset (index);
}

const juce::String ModSynthAudioProcessor::getProgramName (int index)
{
    const auto& list = presetList();
    return (index >= 0 && index < (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
}

//==============================================================================
// Dice / mutate: every entry is {parameter, lowest, highest} in real units, kept in a musical range.
void ModSynthAudioProcessor::randomize (bool mutate, float amount)
{
    struct R { const char* id; float lo, hi; };
    static const R table[] = {
        { "wave", 0, 3 }, { "wave2", 0, 3 }, { "pos1", 0, 1 }, { "pos2", 0, 1 },      // wave / wave2 are picked specially below
        { "wave3", 0, 3 }, { "pos3", 0, 1 }, { "octave3", -2, 1 }, { "detune3", -15, 15 }, { "phase3", 0, 1 }, { "level3", 0, 0.6f },
        { "octave2", -1, 1 }, { "detune", -20, 20 }, { "mix", 0.2f, 0.8f },
        { "phase1", 0, 1 }, { "phase2", 0, 1 }, { "noiseType", 0, 2 }, { "noiseLevel", 0, 0.3f },
        { "cutoff", 250, 12000 }, { "resonance", 0.6f, 6 }, { "fType", 0, 4 }, { "keyTrack", 0, 1 },
        { "f2Type", 0, 4 }, { "f2Cutoff", 400, 12000 }, { "f2Res", 0.6f, 4 },
        { "lfoShape", 0, 5 }, { "lfoRate", 0.1f, 12 }, { "lfoTarget1", 1, 10 }, { "lfoAmt1", -0.8f, 0.8f },
        { "lfoTarget2", 0, 10 }, { "lfoAmt2", -0.6f, 0.6f },
        { "attack", 0.001f, 1.2f }, { "decay", 0.05f, 1.5f }, { "sustain", 0.2f, 1 }, { "release", 0.05f, 2.5f },
        { "mTarget", 0, 10 }, { "mAmt", -0.8f, 0.8f }, { "mAttack", 0.001f, 0.8f }, { "mDecay", 0.05f, 1.5f },
        { "mSustain", 0, 0.7f }, { "mRelease", 0.05f, 1.5f },
        { "uniVoices", 1, 5 }, { "uniDetune", 5, 40 }, { "uniSpread", 0.2f, 1 },
        { "dsType", 0, 2 }, { "dsDrive", 0.1f, 0.8f }, { "dsMix", 0, 0.5f },
        { "chMix", 0, 0.6f }, { "chRate", 0.2f, 2 }, { "chDepth", 0.2f, 0.9f },
        { "phMix", 0, 0.6f }, { "phRate", 0.1f, 1.5f }, { "phDepth", 0.3f, 1 }, { "phFeedback", 0, 0.7f },
        { "dlMix", 0, 0.4f }, { "dlFeedback", 0.2f, 0.6f },
        { "rvMix", 0, 0.45f }, { "rvSize", 0.3f, 0.9f }, { "rvDamp", 0.2f, 0.8f },
    };

    auto gauss = [this] { float t = 0.0f; for (int i = 0; i < 4; ++i) t += uiRandom.nextFloat(); return t - 2.0f; };

    for (const auto& r : table)
    {
        auto* prm = apvts.getParameter (r.id);
        if (prm == nullptr)
            continue;

        const float lo = prm->convertTo0to1 (r.lo);
        const float hi = prm->convertTo0to1 (r.hi);
        float v = lo + uiRandom.nextFloat() * (hi - lo);

        // oscillator sources: mostly one of the built-in wavetables (choice 7+), otherwise a basic shape
        if (juce::String (r.id).startsWith ("wave"))
        {
            const int pick = uiRandom.nextFloat() < 0.7f ? Builtin::firstIndex + uiRandom.nextInt (Builtin::count)
                                                         : uiRandom.nextInt (4);
            v = prm->convertTo0to1 ((float) pick);
        }

        if (mutate)
        {
            const bool discrete = dynamic_cast<juce::AudioParameterChoice*> (prm) != nullptr
                               || dynamic_cast<juce::AudioParameterInt*> (prm) != nullptr;
            if (discrete)
            {
                if (uiRandom.nextFloat() >= amount * 0.4f)
                    continue;                                   // mostly leave switches alone
            }
            else
            {
                v = juce::jlimit (lo, hi, prm->getValue() + gauss() * amount * (hi - lo) * 1.5f);
            }
        }
        prm->setValueNotifyingHost (v);
    }

    // A fresh roll that landed on a built-in table: usually give its Position some movement (LFO 1 route B),
    // so the table actually morphs instead of sitting on one frame.
    if (! mutate && uiRandom.nextFloat() < 0.7f)
    {
        const bool t1 = apvts.getRawParameterValue ("wave")->load()  >= (float) Builtin::firstIndex;
        const bool t2 = apvts.getRawParameterValue ("wave2")->load() >= (float) Builtin::firstIndex;
        if (t1 || t2)
        {
            const int target = (t1 && t2) ? 3 + uiRandom.nextInt (2) : (t1 ? 3 : 4);    // 3 = Osc1 WT Pos, 4 = Osc2 WT Pos
            const float amt  = (0.3f + 0.6f * uiRandom.nextFloat()) * (uiRandom.nextBool() ? 1.0f : -1.0f);
            if (auto* pt = apvts.getParameter ("lfoTarget2")) pt->setValueNotifyingHost (pt->convertTo0to1 ((float) target));
            if (auto* pa = apvts.getParameter ("lfoAmt2"))    pa->setValueNotifyingHost (pa->convertTo0to1 (amt));
        }
    }
}

//==============================================================================
std::unique_ptr<juce::XmlElement> ModSynthAudioProcessor::saveStateXml()
{
    return apvts.copyState().createXml();
}

bool ModSynthAudioProcessor::loadStateXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName (apvts.state.getType()))
        return false;

    apvts.replaceState (juce::ValueTree::fromXml (xml));
    applyFxOrderFromState();
    currentPreset = juce::jlimit (0, juce::jmax (0, getNumPrograms() - 1),
                                  (int) apvts.state.getProperty ("preset", 0));
    reloadSourcesFromState();
    return true;
}

juce::AudioProcessorEditor* ModSynthAudioProcessor::createEditor()
{
    return new ModSynthAudioProcessorEditor (*this);
}

void ModSynthAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = saveStateXml())
        copyXmlToBinary (*xml, destData);
}

void ModSynthAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        loadStateXml (*xml);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ModSynthAudioProcessor();
}
