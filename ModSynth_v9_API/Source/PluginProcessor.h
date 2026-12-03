#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "OscSource.h"
#include "Arp.h"
#include "FxDsp.h"

// Cached pointers to the raw parameter values (avoids string lookups on the audio thread).
struct ParamRefs
{
    std::atomic<float> *wave1 = nullptr, *pos1 = nullptr, *root1 = nullptr;
    std::atomic<float> *wave2 = nullptr, *pos2 = nullptr, *root2 = nullptr;
    std::atomic<float> *octave2 = nullptr, *detune = nullptr, *mix = nullptr;
    std::atomic<float> *wave3 = nullptr, *pos3 = nullptr, *root3 = nullptr, *octave3 = nullptr,
                       *detune3 = nullptr, *phase3 = nullptr, *level3 = nullptr;
    std::atomic<float> *cutoff = nullptr, *resonance = nullptr, *gain = nullptr;
    std::atomic<float> *lfoShape = nullptr, *lfoRate = nullptr;
    std::atomic<float> *lfoTarget1 = nullptr, *lfoAmt1 = nullptr, *lfoTarget2 = nullptr, *lfoAmt2 = nullptr;
    std::atomic<float> *attack = nullptr, *decay = nullptr, *sustain = nullptr, *release = nullptr;
    std::atomic<float> *mAttack = nullptr, *mDecay = nullptr, *mSustain = nullptr, *mRelease = nullptr;
    std::atomic<float> *mTarget = nullptr, *mAmt = nullptr;
    std::atomic<float> *noiseLevel = nullptr, *noiseType = nullptr;
    std::atomic<float> *phase1 = nullptr, *phase2 = nullptr;
    std::atomic<float> *lfoSync = nullptr, *mwTarget = nullptr, *mwAmt = nullptr, *bendRange = nullptr, *tempo = nullptr;
    std::atomic<float> *dsType = nullptr, *dsDrive = nullptr, *dsMix = nullptr;
    std::atomic<float> *dlSync = nullptr, *dlTime = nullptr, *dlFeedback = nullptr, *dlMix = nullptr;
    std::atomic<float> *rvSize = nullptr, *rvDamp = nullptr, *rvMix = nullptr;
    // v8
    std::atomic<float>* uniVoices = nullptr;
    std::atomic<float>* uniDetune = nullptr;
    std::atomic<float>* uniSpread = nullptr;
    std::atomic<float>* voiceMode = nullptr;
    std::atomic<float>* glide = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* mpe = nullptr;
    std::atomic<float>* mpeRange = nullptr;
    std::atomic<float>* fType = nullptr;
    std::atomic<float>* keyTrack = nullptr;
    std::atomic<float>* f2Type = nullptr;
    std::atomic<float>* f2Cutoff = nullptr;
    std::atomic<float>* f2Res = nullptr;
    std::atomic<float>* lfo2Shape = nullptr;
    std::atomic<float>* lfo2Rate = nullptr;
    std::atomic<float>* lfo2Sync = nullptr;
    std::atomic<float>* e2Attack = nullptr;
    std::atomic<float>* e2Decay = nullptr;
    std::atomic<float>* e2Sustain = nullptr;
    std::atomic<float>* e2Release = nullptr;
    std::atomic<float>* arpMode = nullptr;
    std::atomic<float>* arpRate = nullptr;
    std::atomic<float>* arpGate = nullptr;
    std::atomic<float>* arpOct = nullptr;
    std::atomic<float>* arpSwing = nullptr;
    std::atomic<float>* arpLatch = nullptr;
    std::atomic<float>* seqLen = nullptr;
    std::atomic<float>* chRate = nullptr;
    std::atomic<float>* chDepth = nullptr;
    std::atomic<float>* chMix = nullptr;
    std::atomic<float>* phRate = nullptr;
    std::atomic<float>* phDepth = nullptr;
    std::atomic<float>* phFeedback = nullptr;
    std::atomic<float>* phMix = nullptr;
    std::atomic<float>* eqLow = nullptr;
    std::atomic<float>* eqMid = nullptr;
    std::atomic<float>* eqMidFreq = nullptr;
    std::atomic<float>* eqHigh = nullptr;
    static constexpr int numMatrix = 6;
    std::array<std::atomic<float>*, numMatrix> mxSrc {}, mxDst {}, mxAmt {};
    std::array<std::atomic<float>*, 16> seqPitch {}, seqOn {};
    std::array<std::atomic<float>*, 6> fxOn {};

    void bind (juce::AudioProcessorValueTreeState& a)
    {
        auto g = [&a] (const char* id) { return a.getRawParameterValue (id); };
        wave1 = g ("wave");   pos1 = g ("pos1");   root1 = g ("root1");
        wave2 = g ("wave2");  pos2 = g ("pos2");   root2 = g ("root2");
        wave3 = g ("wave3");   pos3 = g ("pos3");   root3 = g ("root3");
        octave3 = g ("octave3"); detune3 = g ("detune3"); phase3 = g ("phase3"); level3 = g ("level3");
        octave2 = g ("octave2"); detune = g ("detune"); mix = g ("mix");
        cutoff = g ("cutoff"); resonance = g ("resonance"); gain = g ("gain");
        lfoShape = g ("lfoShape"); lfoRate = g ("lfoRate");
        lfoTarget1 = g ("lfoTarget1"); lfoAmt1 = g ("lfoAmt1");
        lfoTarget2 = g ("lfoTarget2"); lfoAmt2 = g ("lfoAmt2");
        attack = g ("attack"); decay = g ("decay"); sustain = g ("sustain"); release = g ("release");
        mAttack = g ("mAttack"); mDecay = g ("mDecay"); mSustain = g ("mSustain"); mRelease = g ("mRelease");
        mTarget = g ("mTarget"); mAmt = g ("mAmt");
        noiseLevel = g ("noiseLevel"); noiseType = g ("noiseType");
        phase1 = g ("phase1"); phase2 = g ("phase2");
        lfoSync = g ("lfoSync"); mwTarget = g ("mwTarget"); mwAmt = g ("mwAmt");
        bendRange = g ("bendRange"); tempo = g ("tempo");
        dsType = g ("dsType"); dsDrive = g ("dsDrive"); dsMix = g ("dsMix");
        dlSync = g ("dlSync"); dlTime = g ("dlTime"); dlFeedback = g ("dlFeedback"); dlMix = g ("dlMix");
        rvSize = g ("rvSize"); rvDamp = g ("rvDamp"); rvMix = g ("rvMix");
        uniVoices = g ("uniVoices");
        uniDetune = g ("uniDetune");
        uniSpread = g ("uniSpread");
        voiceMode = g ("voiceMode");
        glide = g ("glide");
        tune = g ("tune");
        mpe = g ("mpe");
        mpeRange = g ("mpeRange");
        fType = g ("fType");
        keyTrack = g ("keyTrack");
        f2Type = g ("f2Type");
        f2Cutoff = g ("f2Cutoff");
        f2Res = g ("f2Res");
        lfo2Shape = g ("lfo2Shape");
        lfo2Rate = g ("lfo2Rate");
        lfo2Sync = g ("lfo2Sync");
        e2Attack = g ("e2Attack");
        e2Decay = g ("e2Decay");
        e2Sustain = g ("e2Sustain");
        e2Release = g ("e2Release");
        arpMode = g ("arpMode");
        arpRate = g ("arpRate");
        arpGate = g ("arpGate");
        arpOct = g ("arpOct");
        arpSwing = g ("arpSwing");
        arpLatch = g ("arpLatch");
        seqLen = g ("seqLen");
        chRate = g ("chRate");
        chDepth = g ("chDepth");
        chMix = g ("chMix");
        phRate = g ("phRate");
        phDepth = g ("phDepth");
        phFeedback = g ("phFeedback");
        phMix = g ("phMix");
        eqLow = g ("eqLow");
        eqMid = g ("eqMid");
        eqMidFreq = g ("eqMidFreq");
        eqHigh = g ("eqHigh");
        for (int i = 0; i < numMatrix; ++i)
        {
            const auto n = juce::String (i + 1);
            mxSrc[(size_t) i] = a.getRawParameterValue ("mx" + n + "Src");
            mxDst[(size_t) i] = a.getRawParameterValue ("mx" + n + "Dst");
            mxAmt[(size_t) i] = a.getRawParameterValue ("mx" + n + "Amt");
        }
        for (int i = 0; i < 16; ++i)
        {
            const auto n = juce::String (i + 1);
            seqPitch[(size_t) i] = a.getRawParameterValue ("seqPitch" + n);
            seqOn[(size_t) i]    = a.getRawParameterValue ("seqOn" + n);
        }
        for (int i = 0; i < 6; ++i)
            fxOn[(size_t) i] = a.getRawParameterValue (FxInfo::onIds[i]);
    }
};

// Live values written by the voices (audio thread) and read by the GUI to draw positions.
struct VizState
{
    std::atomic<bool>  active { false };
    std::atomic<float> pos1 { 0.0f }, pos2 { 0.0f }, pos3 { 0.0f };
    std::atomic<float> lfoPhase { 0.0f }, lfoValue { 0.0f };
    std::atomic<float> ampLevel { 0.0f }, ampProgress { 0.0f };
    std::atomic<float> modLevel { 0.0f }, modProgress { 0.0f };
    std::atomic<int>   ampStage { 0 }, modStage { 0 };
    std::atomic<float> lfo2Phase { 0.0f }, lfo2Value { 0.0f };        // LFO 2 (v8.1)
    std::atomic<float> e2Level { 0.0f }, e2Progress { 0.0f };         // Env 2 (v8.1)
    std::atomic<int>   e2Stage { 0 };
    std::atomic<float> bpm { 120.0f };                 // tempo in use (host tempo, or the Tempo knob)
    std::atomic<bool>  hostTempo { false };            // true when the host supplies a tempo
    std::atomic<float> pitchBend { 0.0f };             // -1..1, from the GUI wheel or MIDI
    std::atomic<float> modWheel { 0.0f };              // 0..1, from the GUI wheel or MIDI CC1
    std::atomic<float> aftertouch { 0.0f };            // 0..1, channel pressure
    std::atomic<float> lastNoteFreq { 0.0f };          // for glide
};

class ModSynthAudioProcessor : public juce::AudioProcessor
{
public:
    ModSynthAudioProcessor();
    ~ModSynthAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ModSynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Message thread: decode an audio file (wav/aiff/flac/ogg/mp3).
    bool loadSource (int osc, const juce::File& file);     // into oscillator 0, 1 or 2
    bool loadLfo (const juce::File& file);                 // as a custom LFO shape
    std::shared_ptr<const OscSource> getSource (int osc) const;
    std::shared_ptr<const LfoTable>  getLfo() const;

    juce::AudioProcessorValueTreeState apvts;
    VizState viz;
    juce::MidiKeyboardState keyboardState;          // on-screen keyboard <-> synth
    Arp arp;                                        // the GUI reads arp.currentStep

    // ---- presets (message thread) ----
    void loadPreset (int index);                    // factory preset: resets everything (except Tempo etc.), then applies it
    void resetToDefaults();
    void randomize (bool mutate, float amount);     // dice: fresh random sound / mutate: nudge the current one
    std::unique_ptr<juce::XmlElement> saveStateXml();
    bool loadStateXml (const juce::XmlElement&);    // used by user presets

    // ---- effect order ----
    std::array<int, 6> getFxOrder() const;
    void setFxOrder (const std::array<int, 6>&);

    // ---- output scope for the analyzer ----
    static constexpr int scopeSize = 8192;
    void copyScope (float* dest, int numSamples) const;      // newest numSamples samples (<= scopeSize)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    bool decodeFile (const juce::File&, std::vector<float>& mono, double& sampleRate);
    void retire (std::shared_ptr<const void> old);
    void reloadSourcesFromState();
    void applyFxOrderFromState();

    ParamRefs params;
    juce::AudioFormatManager formatManager;

    mutable juce::SpinLock sourceLock;
    std::array<std::shared_ptr<const OscSource>, 3> published;     // guarded by sourceLock
    std::shared_ptr<const LfoTable> publishedLfo;                  // guarded by sourceLock
    std::array<std::shared_ptr<const OscSource>, 3> audioSources;  // audio thread only
    std::shared_ptr<const LfoTable> audioLfo;                      // audio thread only
    std::vector<std::shared_ptr<const void>> graveyard;            // keeps old tables alive off the audio thread

    std::unique_ptr<juce::Synthesiser> synth;

    // --- effects chain (order set by fxOrder) ---
    void processFx (juce::AudioBuffer<float>&, float bpm);
    void fxDistortion (float* L, float* R, int n, bool stereo);
    void fxDelay (float* L, float* R, int n, bool stereo, float bpm);
    void fxReverb (float* L, float* R, int n, bool stereo);
    void clearFx();

    std::array<std::atomic<int>, 6> fxOrder;
    juce::Reverb reverb;
    ChorusFx chorus;
    PhaserFx phaser;
    EqFx eq;
    std::array<std::vector<float>, 2> delayBuf;
    int delayWrite = 0;
    std::array<float, 2> delayLp { 0.0f, 0.0f };
    juce::SmoothedValue<float> sDrive, sDistMix, sDelaySamples, sDelayFb, sDelayMix;
    double fxSampleRate = 44100.0;
    bool delayStale = false, reverbStale = false;
    int currentPreset = 0;
    juce::Random uiRandom;

    std::array<float, scopeSize> scopeRing {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSynthAudioProcessor)
};
