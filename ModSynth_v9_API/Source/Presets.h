#pragma once
#include <utility>
#include <vector>

// Factory presets. Each one lists only the parameters it changes: loading a preset first resets
// every parameter (except Tempo) to its default, then applies these values.
// Values are in real units; choice parameters use the list index:
//   wave / wave2 : 0 Sine, 1 Saw, 2 Square, 3 Triangle, (4-6 are file based: not used here), built-in wavetables:
//                  7 Saw Sweep, 8 Resonant Peak, 9 Pulse Width, 10 Square-Saw, 11 Vowels, 12 Organ, 13 Reed, 14 Glass Bell,
//                  15 FM Electric, 16 FM Metal, 17 Hard Sync, 18 Wavefold, 19 Digital Grit, 20 Moving Partial, 21 Comb, 22 Crushed
//   wave3 / octave3 / detune3 / pos3 / level3 : oscillator 3, added on top of the osc 1 / 2 blend. Every sound
//                  except Init uses it; gain is set so each one stays about as loud as it was without it.
//   lfoShape     : 0 Sine, 1 Triangle, 2 Saw Up, 3 Saw Down, 4 Square, 5 Random
//   targets      : 0 Off, 1 Osc1 Pitch, 2 Osc2 Pitch, 3 Osc1 WT Pos, 4 Osc2 WT Pos, 5 Osc1 Level,
//                  6 Osc2 Level, 7 Cutoff, 8 Resonance, 9 Amp, 10 Noise Level, 11 Filter2 Cutoff,
//                  12 Unison Detune, 13 Pitch (all), 14 Pan, 15 Osc3 Pitch, 16 Osc3 WT Pos, 17 Osc3 Level
//                  (mod wheel list: 15 LFO Depth, 16-18 the Osc3 targets)
//   matrix src   : 0 None, 1 LFO 1, 2 LFO 2, 3 Mod Env, 4 Env 2, 5 Velocity, 6 Key, 7 Mod Wheel, 8 Aftertouch, 9 Slide
//   fType        : 0 LP 12, 1 LP 24, 2 HP 12, 3 BP, 4 Notch      f2Type: 0 Off, 1 LP 12, 2 HP 12, 3 BP, 4 Notch
//   voiceMode    : 0 Poly, 1 Mono, 2 Legato      arpMode: 0 Off, 1 Up, 2 Down, 3 Up/Down, 4 Random, 5 As Played, 6 Sequencer
//   arpRate      : 0 1/4, 1 1/8, 2 1/16, 3 1/32, 4 1/4 T, 5 1/8 T, 6 1/16 T, 7 1/8 ., 8 1/16 .
//   sync         : 0 Free, 1 2 bars, 2 1 bar, 3 1/2, 4 1/4, 5 1/8, 6 1/16, 7 1/32,
//                  8 1/4 T, 9 1/8 T, 10 1/16 T, 11 1/4 ., 12 1/8 ., 13 1/16 .
//   dsType       : 0 Soft, 1 Hard, 2 Fold
//   noiseType    : 0 White, 1 Pink, 2 Brown
struct PresetDef
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

#define PV(id, v) { id, (float) (v) }

inline const std::vector<PresetDef>& presetList()
{
    static const std::vector<PresetDef> list = {

        { "Init", {
            PV ("mix", 0), PV ("cutoff", 9000), PV ("resonance", 0.8), PV ("lfoAmt1", 0) } },

        // ---------------------------------------------------------------- pads
        { "Pad - Warm", {
            PV ("wave", 1), PV ("wave2", 1), PV ("octave2", 0), PV ("detune", 13), PV ("mix", 0.5),
            PV ("cutoff", 1100), PV ("resonance", 0.9),
            PV ("lfoShape", 0), PV ("lfoRate", 0.25), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.22),
            PV ("lfoTarget2", 2), PV ("lfoAmt2", 0.005),
            PV ("attack", 1.1), PV ("decay", 1.5), PV ("sustain", 0.75), PV ("release", 2.2),
            PV ("rvSize", 0.8), PV ("rvDamp", 0.5), PV ("rvMix", 0.38),
            PV ("mwTarget", 7), PV ("mwAmt", 0.4),
            PV ("wave3", 3), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.35), PV ("gain", 0.71) } },

        { "Pad - Detuned Saws", {
            PV ("uniVoices", 4), PV ("uniDetune", 12),
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 16), PV ("mix", 0.5),
            PV ("cutoff", 5200), PV ("resonance", 0.9), PV ("lfoAmt1", 0),
            PV ("attack", 0.012), PV ("decay", 0.3), PV ("sustain", 0.85), PV ("release", 0.5),
            PV ("rvSize", 0.6), PV ("rvMix", 0.26),
            PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.12),
            PV ("wave3", 1), PV ("octave3", 1), PV ("detune3", -9), PV ("level3", 0.3) } },

        { "Pad - Strings", {
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 11), PV ("mix", 0.5),
            PV ("cutoff", 2400), PV ("resonance", 0.8),
            PV ("lfoShape", 0), PV ("lfoRate", 0.17), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.12),
            PV ("lfoTarget2", 2), PV ("lfoAmt2", 0.004),
            PV ("attack", 0.55), PV ("decay", 0.5), PV ("sustain", 0.9), PV ("release", 0.9),
            PV ("rvSize", 0.7), PV ("rvMix", 0.3),
            PV ("wave3", 1), PV ("octave3", 1), PV ("detune3", 6), PV ("level3", 0.22) } },

        { "Pad - Gated", {
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 10), PV ("mix", 0.5),
            PV ("cutoff", 3000), PV ("resonance", 1.0),
            PV ("lfoShape", 4), PV ("lfoSync", 6), PV ("lfoTarget1", 9), PV ("lfoAmt1", 0.9),
            PV ("attack", 0.005), PV ("decay", 0.1), PV ("sustain", 1.0), PV ("release", 0.12),
            PV ("dlSync", 12), PV ("dlFeedback", 0.4), PV ("dlMix", 0.22),
            PV ("rvSize", 0.5), PV ("rvMix", 0.18),
            PV ("mwTarget", 7), PV ("mwAmt", 0.3),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3), PV ("gain", 0.66) } },

        { "Pad - Ocean Noise", {
            PV ("wave", 0), PV ("wave2", 0), PV ("octave2", -1), PV ("detune", 0), PV ("mix", 0.5),
            PV ("noiseType", 1), PV ("noiseLevel", 0.75),
            PV ("cutoff", 700), PV ("resonance", 1.4),
            PV ("lfoShape", 1), PV ("lfoRate", 0.12), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.45),
            PV ("lfoTarget2", 9), PV ("lfoAmt2", 0.3),
            PV ("attack", 1.8), PV ("decay", 1.0), PV ("sustain", 0.85), PV ("release", 3.0),
            PV ("rvSize", 0.85), PV ("rvDamp", 0.6), PV ("rvMix", 0.45),
            PV ("wave3", 20), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.2), PV ("level3", 0.25),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6), PV ("gain", 0.69) } },

        // ---------------------------------------------------------------- brass / leads
        { "Brass - Section", {
            PV ("uniVoices", 3), PV ("uniDetune", 9),
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 6), PV ("mix", 0.5),
            PV ("cutoff", 650), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.06), PV ("decay", 0.35), PV ("sustain", 0.85), PV ("release", 0.22),
            PV ("mTarget", 7), PV ("mAmt", 0.55), PV ("mAttack", 0.09), PV ("mDecay", 0.35),
            PV ("mSustain", 0.5), PV ("mRelease", 0.2),
            PV ("mwTarget", 7), PV ("mwAmt", 0.35),
            PV ("rvSize", 0.4), PV ("rvMix", 0.12),
            PV ("wave3", 1), PV ("octave3", -1), PV ("detune3", -5), PV ("level3", 0.35), PV ("gain", 0.70) } },

        { "Lead - Soft", {
            PV ("wave", 2), PV ("wave2", 1), PV ("detune", 9), PV ("mix", 0.45),
            PV ("cutoff", 3200), PV ("resonance", 1.2),
            PV ("lfoShape", 0), PV ("lfoRate", 5.2), PV ("lfoTarget1", 1), PV ("lfoAmt1", 0.028),
            PV ("lfoTarget2", 2), PV ("lfoAmt2", 0.028),
            PV ("attack", 0.015), PV ("decay", 0.2), PV ("sustain", 0.75), PV ("release", 0.3),
            PV ("mwTarget", 15), PV ("mwAmt", 1.0),
            PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.18),
            PV ("rvSize", 0.45), PV ("rvMix", 0.18),
            PV ("wave3", 3), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3) } },

        { "Lead - Rave Stab", {
            PV ("uniVoices", 5), PV ("uniDetune", 22),
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 20), PV ("mix", 0.5),
            PV ("cutoff", 1500), PV ("resonance", 2.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.18), PV ("sustain", 0.15), PV ("release", 0.15),
            PV ("mTarget", 7), PV ("mAmt", 0.6), PV ("mAttack", 0.001), PV ("mDecay", 0.2),
            PV ("mSustain", 0), PV ("mRelease", 0.15),
            PV ("dsType", 0), PV ("dsDrive", 0.25), PV ("dsMix", 0.4),
            PV ("dlSync", 12), PV ("dlFeedback", 0.4), PV ("dlMix", 0.2),
            PV ("rvSize", 0.5), PV ("rvMix", 0.2),
            PV ("wave3", 1), PV ("octave3", 1), PV ("detune3", 12), PV ("level3", 0.3), PV ("gain", 0.75) } },

        // ---------------------------------------------------------------- plucks / keys
        { "Pluck - Synth", {
            PV ("wave", 1), PV ("wave2", 3), PV ("octave2", 1), PV ("detune", 8), PV ("mix", 0.4),
            PV ("cutoff", 1300), PV ("resonance", 1.4), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.45), PV ("sustain", 0), PV ("release", 0.35),
            PV ("mTarget", 7), PV ("mAmt", 0.55), PV ("mAttack", 0.001), PV ("mDecay", 0.3),
            PV ("mSustain", 0), PV ("mRelease", 0.2),
            PV ("dlSync", 5), PV ("dlFeedback", 0.35), PV ("dlMix", 0.22),
            PV ("rvSize", 0.45), PV ("rvMix", 0.18),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.35), PV ("gain", 0.72) } },

        { "Keys - Glass", {
            PV ("wave", 0), PV ("wave2", 3), PV ("octave2", 1), PV ("detune", 3), PV ("mix", 0.35),
            PV ("cutoff", 7000), PV ("resonance", 0.7), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 1.4), PV ("sustain", 0.1), PV ("release", 1.1),
            PV ("rvSize", 0.65), PV ("rvMix", 0.3),
            PV ("dlSync", 5), PV ("dlFeedback", 0.25), PV ("dlMix", 0.12),
            PV ("wave3", 14), PV ("octave3", 1), PV ("detune3", 0), PV ("pos3", 0.4), PV ("level3", 0.2),
            PV ("mx5Src", 5), PV ("mx5Dst", 16), PV ("mx5Amt", 0.5) } },

        { "Keys - Mellow", {
            PV ("wave", 3), PV ("wave2", 0), PV ("octave2", 1), PV ("detune", 0), PV ("mix", 0.3),
            PV ("cutoff", 1800), PV ("resonance", 0.9), PV ("lfoAmt1", 0),
            PV ("attack", 0.004), PV ("decay", 0.9), PV ("sustain", 0.25), PV ("release", 0.45),
            PV ("mTarget", 7), PV ("mAmt", 0.35), PV ("mAttack", 0.001), PV ("mDecay", 0.5),
            PV ("mSustain", 0), PV ("mRelease", 0.3),
            PV ("rvSize", 0.4), PV ("rvMix", 0.2),
            PV ("wave3", 15), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.15), PV ("level3", 0.25),
            PV ("mx5Src", 5), PV ("mx5Dst", 16), PV ("mx5Amt", 0.4), PV ("gain", 0.75) } },

        { "Keys - Bell", {
            PV ("wave", 0), PV ("wave2", 0), PV ("octave2", 1), PV ("detune", 22), PV ("mix", 0.4),
            PV ("cutoff", 9000), PV ("resonance", 0.7), PV ("lfoAmt1", 0),
            PV ("attack", 0.001), PV ("decay", 2.8), PV ("sustain", 0), PV ("release", 2.2),
            PV ("rvSize", 0.75), PV ("rvMix", 0.4),
            PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.15),
            PV ("wave3", 14), PV ("octave3", 2), PV ("detune3", 0), PV ("pos3", 0.3), PV ("level3", 0.18),
            PV ("mx5Src", 5), PV ("mx5Dst", 16), PV ("mx5Amt", 0.5) } },

        // ---------------------------------------------------------------- bass
        { "Bass - Sub", {
            PV ("wave", 0), PV ("wave2", 2), PV ("octave2", -1), PV ("detune", 0), PV ("mix", 0.25),
            PV ("cutoff", 420), PV ("resonance", 0.9), PV ("lfoAmt1", 0),
            PV ("attack", 0.004), PV ("decay", 0.25), PV ("sustain", 0.9), PV ("release", 0.12),
            PV ("dsType", 0), PV ("dsDrive", 0.2), PV ("dsMix", 0.35),
            PV ("mwTarget", 7), PV ("mwAmt", 0.3),
            PV ("wave3", 3), PV ("octave3", 0), PV ("detune3", 0), PV ("level3", 0.25) } },

        { "Bass - Acid", {
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 5), PV ("mix", 0.35),
            PV ("cutoff", 380), PV ("resonance", 6.5), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.22), PV ("sustain", 0.55), PV ("release", 0.1),
            PV ("mTarget", 7), PV ("mAmt", 0.85), PV ("mAttack", 0.001), PV ("mDecay", 0.22),
            PV ("mSustain", 0), PV ("mRelease", 0.1),
            PV ("dsType", 1), PV ("dsDrive", 0.35), PV ("dsMix", 0.5),
            PV ("dlSync", 12), PV ("dlFeedback", 0.35), PV ("dlMix", 0.15),
            PV ("gain", 0.7),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3) } },

        { "Bass - Wobble", {
            PV ("wave", 1), PV ("wave2", 2), PV ("octave2", -1), PV ("detune", 6), PV ("mix", 0.45),
            PV ("cutoff", 330), PV ("resonance", 4.5),
            PV ("lfoShape", 1), PV ("lfoSync", 5), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.75),
            PV ("attack", 0.003), PV ("decay", 0.1), PV ("sustain", 0.9), PV ("release", 0.15),
            PV ("dsType", 0), PV ("dsDrive", 0.35), PV ("dsMix", 0.6),
            PV ("mwTarget", 15), PV ("mwAmt", 0.6),
            PV ("gain", 0.7),
            PV ("wave3", 8), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.3), PV ("level3", 0.3),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },

        { "Bass - Dirty Mono", {
            PV ("voiceMode", 1), PV ("glide", 40),
            PV ("wave", 1), PV ("wave2", 2), PV ("octave2", -1), PV ("detune", 4), PV ("mix", 0.5),
            PV ("cutoff", 900), PV ("resonance", 2.2), PV ("lfoAmt1", 0),
            PV ("attack", 0.005), PV ("decay", 0.15), PV ("sustain", 0.8), PV ("release", 0.12),
            PV ("mTarget", 7), PV ("mAmt", 0.3), PV ("mDecay", 0.2), PV ("mSustain", 0),
            PV ("dsType", 1), PV ("dsDrive", 0.6), PV ("dsMix", 0.7),
            PV ("gain", 0.6),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.4) } },

        // ---------------------------------------------------------------- fx
        { "FX - Laser Zap", {
            PV ("wave", 2), PV ("mix", 0), PV ("cutoff", 5500), PV ("resonance", 2.5), PV ("lfoAmt1", 0),
            PV ("attack", 0.001), PV ("decay", 0.18), PV ("sustain", 0), PV ("release", 0.1),
            PV ("mTarget", 1), PV ("mAmt", 0.9), PV ("mAttack", 0.001), PV ("mDecay", 0.17),
            PV ("mSustain", 0), PV ("mRelease", 0.1),
            PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.2),
            PV ("rvSize", 0.4), PV ("rvMix", 0.1),
            PV ("wave3", 17), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.2), PV ("level3", 0.35),
            PV ("mx5Src", 3), PV ("mx5Dst", 15), PV ("mx5Amt", 0.9) } },

        // ---------------------------------------------------------------- v8: unison, filters, glide, arp, fx
        { "Pad - Supersaw", {
            PV ("wave", 1), PV ("wave2", 1), PV ("detune", 5), PV ("mix", 0.5),
            PV ("uniVoices", 7), PV ("uniDetune", 24), PV ("uniSpread", 0.9),
            PV ("fType", 1), PV ("cutoff", 2400), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.35), PV ("decay", 0.6), PV ("sustain", 0.8), PV ("release", 1.4),
            PV ("chMix", 0.35), PV ("chRate", 0.4), PV ("chDepth", 0.6),
            PV ("eqHigh", 2), PV ("rvSize", 0.75), PV ("rvMix", 0.3), PV ("gain", 0.62),
            PV ("wave3", 1), PV ("octave3", 1), PV ("detune3", -7), PV ("level3", 0.28) } },

        { "Lead - Legato Glide", {
            PV ("wave", 1), PV ("wave2", 2), PV ("detune", 7), PV ("mix", 0.4),
            PV ("uniVoices", 2), PV ("uniDetune", 8),
            PV ("voiceMode", 2), PV ("glide", 90),
            PV ("cutoff", 4200), PV ("resonance", 1.3),
            PV ("lfoShape", 0), PV ("lfoRate", 5.5), PV ("lfoTarget1", 1), PV ("lfoAmt1", 0.02),
            PV ("mwTarget", 15), PV ("mwAmt", 1.0),
            PV ("attack", 0.02), PV ("decay", 0.2), PV ("sustain", 0.8), PV ("release", 0.25),
            PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.2), PV ("rvMix", 0.15),
            PV ("wave3", 3), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3) } },

        { "Bass - Mono Glide", {
            PV ("wave", 1), PV ("wave2", 2), PV ("octave2", -1), PV ("detune", 5), PV ("mix", 0.5),
            PV ("voiceMode", 1), PV ("glide", 70),
            PV ("fType", 1), PV ("cutoff", 700), PV ("resonance", 2.4), PV ("keyTrack", 0.4), PV ("lfoAmt1", 0),
            PV ("attack", 0.003), PV ("decay", 0.12), PV ("sustain", 0.85), PV ("release", 0.1),
            PV ("mTarget", 7), PV ("mAmt", 0.35), PV ("mDecay", 0.2), PV ("mSustain", 0),
            PV ("dsType", 0), PV ("dsDrive", 0.3), PV ("dsMix", 0.35), PV ("gain", 0.58),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.4) } },

        { "Arp - Pluck Up", {
            PV ("arpMode", 1), PV ("arpRate", 2), PV ("arpGate", 0.5), PV ("arpOct", 2),
            PV ("wave", 1), PV ("wave2", 3), PV ("mix", 0.4),
            PV ("cutoff", 2200), PV ("resonance", 1.4), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.25), PV ("sustain", 0), PV ("release", 0.2),
            PV ("mTarget", 7), PV ("mAmt", 0.5), PV ("mDecay", 0.22), PV ("mSustain", 0),
            PV ("dlSync", 5), PV ("dlFeedback", 0.4), PV ("dlMix", 0.25),
            PV ("rvSize", 0.5), PV ("rvMix", 0.2),
            PV ("wave3", 14), PV ("octave3", 1), PV ("detune3", 0), PV ("pos3", 0.2), PV ("level3", 0.2),
            PV ("mx5Src", 3), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },

        { "Seq - Acid 16", {
            PV ("arpMode", 6), PV ("arpRate", 2), PV ("arpGate", 0.55),
            PV ("wave", 1), PV ("mix", 0),
            PV ("fType", 1), PV ("cutoff", 500), PV ("resonance", 5.5), PV ("lfoAmt1", 0),
            PV ("attack", 0.001), PV ("decay", 0.2), PV ("sustain", 0.3), PV ("release", 0.1),
            PV ("mTarget", 7), PV ("mAmt", 0.7), PV ("mDecay", 0.18), PV ("mSustain", 0),
            PV ("dsType", 1), PV ("dsDrive", 0.5), PV ("dsMix", 0.4), PV ("gain", 0.7),
            PV ("seqPitch3", 12), PV ("seqPitch6", 7), PV ("seqPitch8", 10), PV ("seqPitch11", 12),
            PV ("seqPitch13", 3), PV ("seqPitch15", 7),
            PV ("seqOn4", 0), PV ("seqOn9", 0), PV ("seqOn14", 0),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3) } },

        { "Pad - Phase Dream", {
            PV ("wave", 3), PV ("wave2", 0), PV ("detune", 9), PV ("mix", 0.5),
            PV ("cutoff", 1800), PV ("resonance", 1.0),
            PV ("lfoShape", 1), PV ("lfoRate", 0.15), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.3),
            PV ("attack", 1.2), PV ("decay", 0.8), PV ("sustain", 0.8), PV ("release", 2.4),
            PV ("phMix", 0.6), PV ("phRate", 0.25), PV ("phDepth", 0.8), PV ("phFeedback", 0.5),
            PV ("chMix", 0.3), PV ("rvSize", 0.8), PV ("rvMix", 0.35),
            PV ("wave3", 20), PV ("octave3", 1), PV ("detune3", 0), PV ("pos3", 0.1), PV ("level3", 0.22),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.8) } },

        { "Dark - Industrial Drone", {
            PV ("wave", 2), PV ("wave2", 1), PV ("octave2", -1), PV ("detune", 31), PV ("mix", 0.5),
            PV ("noiseType", 2), PV ("noiseLevel", 0.22),
            PV ("uniVoices", 3), PV ("uniDetune", 30),
            PV ("fType", 3), PV ("cutoff", 420), PV ("resonance", 5.0),
            PV ("f2Type", 4), PV ("f2Cutoff", 1500), PV ("f2Res", 3.0),
            PV ("lfoShape", 5), PV ("lfoRate", 6), PV ("lfoTarget1", 7), PV ("lfoAmt1", 0.35),
            PV ("lfo2Shape", 1), PV ("lfo2Rate", 0.13),
            PV ("mx1Src", 2), PV ("mx1Dst", 11), PV ("mx1Amt", 0.6),
            PV ("attack", 0.9), PV ("decay", 1.0), PV ("sustain", 0.9), PV ("release", 2.5),
            PV ("dsType", 2), PV ("dsDrive", 0.65), PV ("dsMix", 0.55),
            PV ("eqLow", 3), PV ("eqHigh", -4),
            PV ("dlSync", 3), PV ("dlFeedback", 0.55), PV ("dlMix", 0.3),
            PV ("rvSize", 0.9), PV ("rvDamp", 0.55), PV ("rvMix", 0.4), PV ("gain", 0.54),
            PV ("wave3", 16), PV ("octave3", -2), PV ("detune3", -17), PV ("pos3", 0.2), PV ("level3", 0.35),
            PV ("mx5Src", 2), PV ("mx5Dst", 16), PV ("mx5Amt", 0.7) } },

        { "Dark - Spooky Bells", {
            PV ("wave", 0), PV ("wave2", 0), PV ("octave2", 2), PV ("detune", 14.3), PV ("mix", 0.45),
            PV ("cutoff", 5200), PV ("resonance", 1.0),
            PV ("lfoShape", 0), PV ("lfoRate", 0.3), PV ("lfoTarget1", 2), PV ("lfoAmt1", 0.01),
            PV ("attack", 0.003), PV ("decay", 1.8), PV ("sustain", 0), PV ("release", 2.2),
            PV ("mx1Src", 5), PV ("mx1Dst", 7), PV ("mx1Amt", 0.5),
            PV ("chMix", 0.4), PV ("chRate", 0.3), PV ("chDepth", 0.8),
            PV ("dlSync", 4), PV ("dlFeedback", 0.55), PV ("dlMix", 0.3),
            PV ("rvSize", 0.9), PV ("rvDamp", 0.4), PV ("rvMix", 0.5),
            PV ("wave3", 14), PV ("octave3", 1), PV ("detune3", -11), PV ("pos3", 0.35), PV ("level3", 0.22),
            PV ("mx5Src", 5), PV ("mx5Dst", 16), PV ("mx5Amt", 0.4) } },

        // ---------------------------------------------------------------- v8.2: built-in wavetables
        // Position (pos1 / pos2) picks the frame; target 3 / 4 modulate it. Position modulation moves it from the
        // knob value toward 100% (positive amount) or toward 0% (negative amount).
        { "Pad - Choir Vowels", {
            PV ("wave", 11), PV ("wave2", 11), PV ("pos1", 0.15), PV ("pos2", 0.55), PV ("detune", 8), PV ("mix", 0.5),
            PV ("uniVoices", 3), PV ("uniDetune", 10), PV ("uniSpread", 0.8),
            PV ("cutoff", 6500), PV ("resonance", 0.8),
            PV ("lfoShape", 1), PV ("lfoRate", 0.11), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.7),
            PV ("lfoTarget2", 4), PV ("lfoAmt2", -0.5),
            PV ("attack", 1.0), PV ("decay", 1.0), PV ("sustain", 0.85), PV ("release", 2.0),
            PV ("chMix", 0.3), PV ("chRate", 0.3), PV ("eqHigh", -2),
            PV ("rvSize", 0.85), PV ("rvMix", 0.4),
            PV ("wave3", 11), PV ("octave3", -1), PV ("detune3", 0), PV ("pos3", 0.35), PV ("level3", 0.3),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.5), PV ("gain", 0.73) } },

        { "Pad - Glass Morph", {
            PV ("wave", 14), PV ("wave2", 20), PV ("pos1", 0.3), PV ("pos2", 0.0), PV ("detune", 6), PV ("mix", 0.35),
            PV ("cutoff", 5000), PV ("resonance", 0.9),
            PV ("lfoShape", 0), PV ("lfoRate", 0.2), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.8),
            PV ("lfo2Shape", 1), PV ("lfo2Rate", 0.07), PV ("mx1Src", 2), PV ("mx1Dst", 4), PV ("mx1Amt", 0.9),
            PV ("attack", 1.4), PV ("decay", 1.0), PV ("sustain", 0.8), PV ("release", 2.5),
            PV ("chMix", 0.35), PV ("chRate", 0.35), PV ("chDepth", 0.6),
            PV ("dlSync", 12), PV ("dlFeedback", 0.45), PV ("dlMix", 0.25),
            PV ("rvSize", 0.85), PV ("rvMix", 0.45),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3), PV ("gain", 0.65) } },

        { "Pad - Comb Drift", {
            PV ("wave", 21), PV ("wave2", 10), PV ("pos1", 0.1), PV ("pos2", 0.5), PV ("octave2", 0), PV ("detune", 11), PV ("mix", 0.4),
            PV ("uniVoices", 4), PV ("uniDetune", 16), PV ("uniSpread", 0.9),
            PV ("cutoff", 3500), PV ("resonance", 1.0),
            PV ("lfoShape", 1), PV ("lfoRate", 0.08), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.9),
            PV ("lfoTarget2", 0), PV ("lfoAmt2", 0),
            PV ("attack", 1.6), PV ("decay", 1.2), PV ("sustain", 0.8), PV ("release", 2.8),
            PV ("phMix", 0.35), PV ("phRate", 0.12), PV ("phDepth", 0.7),
            PV ("rvSize", 0.85), PV ("rvMix", 0.4),
            PV ("wave3", 20), PV ("octave3", 1), PV ("detune3", 0), PV ("pos3", 0), PV ("level3", 0.2),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.7), PV ("gain", 0.73) } },

        { "Pad - Reed Ensemble", {
            PV ("wave", 13), PV ("wave2", 13), PV ("pos1", 0.3), PV ("pos2", 0.6), PV ("detune", 9), PV ("mix", 0.5),
            PV ("uniVoices", 3), PV ("uniDetune", 12), PV ("uniSpread", 0.7),
            PV ("cutoff", 3800), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.4), PV ("decay", 0.5), PV ("sustain", 0.85), PV ("release", 0.8),
            PV ("mTarget", 3), PV ("mAmt", 0.5), PV ("mAttack", 0.5), PV ("mDecay", 0.8), PV ("mSustain", 0.5),
            PV ("mwTarget", 3), PV ("mwAmt", 0.6),
            PV ("chMix", 0.3), PV ("rvSize", 0.6), PV ("rvMix", 0.28),
            PV ("wave3", 13), PV ("octave3", -1), PV ("detune3", 0), PV ("pos3", 0.2), PV ("level3", 0.3),
            PV ("mx5Src", 3), PV ("mx5Dst", 16), PV ("mx5Amt", 0.4), PV ("gain", 0.70) } },

        { "Pad - Hollow to Full", {
            PV ("wave", 10), PV ("wave2", 10), PV ("pos1", 0.0), PV ("pos2", 1.0), PV ("detune", 9), PV ("mix", 0.5),
            PV ("uniVoices", 4), PV ("uniDetune", 14), PV ("uniSpread", 0.85),
            PV ("fType", 0), PV ("cutoff", 2600), PV ("resonance", 1.0),
            PV ("lfoShape", 0), PV ("lfoRate", 0.17), PV ("lfoTarget1", 3), PV ("lfoAmt1", 1.0),
            PV ("lfoTarget2", 4), PV ("lfoAmt2", -1.0),
            PV ("attack", 0.8), PV ("decay", 1.0), PV ("sustain", 0.8), PV ("release", 1.8),
            PV ("chMix", 0.35), PV ("rvSize", 0.8), PV ("rvMix", 0.35),
            PV ("wave3", 9), PV ("octave3", -1), PV ("detune3", 0), PV ("pos3", 0.3), PV ("level3", 0.3),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },

        { "Keys - Drawbar Organ", {
            PV ("wave", 12), PV ("wave2", 12), PV ("pos1", 0.66), PV ("pos2", 0.33), PV ("octave2", 0), PV ("detune", 0), PV ("mix", 0.3),
            PV ("cutoff", 9000), PV ("resonance", 0.7),
            PV ("lfoShape", 0), PV ("lfoRate", 6.0), PV ("lfoTarget1", 13), PV ("lfoAmt1", 0.003),
            PV ("mwTarget", 3), PV ("mwAmt", 0.6),
            PV ("attack", 0.005), PV ("decay", 0.1), PV ("sustain", 1.0), PV ("release", 0.08),
            PV ("dsType", 0), PV ("dsDrive", 0.35), PV ("dsMix", 0.25),
            PV ("chMix", 0.35), PV ("chRate", 6.0), PV ("chDepth", 0.3),
            PV ("rvSize", 0.3), PV ("rvMix", 0.15),
            PV ("wave3", 12), PV ("octave3", 1), PV ("detune3", 0), PV ("pos3", 1.0), PV ("level3", 0.18), PV ("gain", 0.76) } },

        { "Keys - FM Tines", {
            PV ("wave", 15), PV ("wave2", 0), PV ("pos1", 0.1), PV ("octave2", 1), PV ("detune", 0), PV ("mix", 0.2),
            PV ("cutoff", 9000), PV ("resonance", 0.8),
            PV ("lfoShape", 0), PV ("lfoRate", 4.5), PV ("lfoTarget1", 9), PV ("lfoAmt1", 0.12),
            PV ("attack", 0.003), PV ("decay", 1.2), PV ("sustain", 0.25), PV ("release", 0.6),
            PV ("mTarget", 3), PV ("mAmt", 0.9), PV ("mAttack", 0.001), PV ("mDecay", 0.6), PV ("mSustain", 0.1),
            PV ("mx1Src", 5), PV ("mx1Dst", 3), PV ("mx1Amt", 0.4),
            PV ("chMix", 0.3), PV ("chRate", 0.5), PV ("rvSize", 0.35), PV ("rvMix", 0.2),
            PV ("wave3", 16), PV ("octave3", 2), PV ("detune3", 0), PV ("pos3", 0.05), PV ("level3", 0.3),
            PV ("mx5Src", 3), PV ("mx5Dst", 17), PV ("mx5Amt", 1.0) } },

        { "Lead - Talking Wah", {
            PV ("wave", 11), PV ("wave2", 11), PV ("pos1", 0.0), PV ("pos2", 0.2), PV ("detune", 5), PV ("mix", 0.4),
            PV ("voiceMode", 1), PV ("glide", 25),
            PV ("cutoff", 7500), PV ("resonance", 0.9),
            PV ("lfoShape", 3), PV ("lfoSync", 5), PV ("lfoTarget1", 3), PV ("lfoAmt1", 1.0),
            PV ("lfoTarget2", 4), PV ("lfoAmt2", 0.8),
            PV ("attack", 0.01), PV ("decay", 0.2), PV ("sustain", 0.85), PV ("release", 0.2),
            PV ("dsType", 0), PV ("dsDrive", 0.3), PV ("dsMix", 0.2),
            PV ("dlSync", 12), PV ("dlFeedback", 0.35), PV ("dlMix", 0.2), PV ("rvMix", 0.12),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.25), PV ("gain", 0.56) } },

        { "Lead - Sync Sweep", {
            PV ("wave", 17), PV ("wave2", 17), PV ("pos1", 0.3), PV ("pos2", 0.5), PV ("detune", 6), PV ("mix", 0.4),
            PV ("voiceMode", 2), PV ("glide", 40),
            PV ("cutoff", 6500), PV ("resonance", 1.1),
            PV ("lfoShape", 0), PV ("lfoRate", 5.3), PV ("lfoTarget1", 13), PV ("lfoAmt1", 0.01),
            PV ("mwTarget", 3), PV ("mwAmt", 1.0),
            PV ("attack", 0.01), PV ("decay", 0.3), PV ("sustain", 0.8), PV ("release", 0.25),
            PV ("dlSync", 5), PV ("dlFeedback", 0.35), PV ("dlMix", 0.22), PV ("rvSize", 0.5), PV ("rvMix", 0.18),
            PV ("wave3", 1), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3), PV ("gain", 0.67) } },

        { "Lead - Wavefold Scream", {
            PV ("wave", 18), PV ("wave2", 2), PV ("pos1", 0.5), PV ("octave2", -1), PV ("detune", 4), PV ("mix", 0.2),
            PV ("voiceMode", 1), PV ("glide", 60),
            PV ("cutoff", 7000), PV ("resonance", 1.2),
            PV ("lfoShape", 0), PV ("lfoRate", 0.3), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.4),
            PV ("mx1Src", 8), PV ("mx1Dst", 3), PV ("mx1Amt", 0.6),
            PV ("mwTarget", 3), PV ("mwAmt", 0.7),
            PV ("attack", 0.02), PV ("decay", 0.3), PV ("sustain", 0.8), PV ("release", 0.3),
            PV ("dsType", 0), PV ("dsDrive", 0.4), PV ("dsMix", 0.2),
            PV ("dlSync", 12), PV ("dlFeedback", 0.35), PV ("dlMix", 0.2), PV ("rvMix", 0.15),
            PV ("wave3", 17), PV ("octave3", 0), PV ("detune3", 5), PV ("pos3", 0.3), PV ("level3", 0.2),
            PV ("mx5Src", 8), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },

        { "Lead - PWM Classic", {
            PV ("wave", 9), PV ("wave2", 9), PV ("pos1", 0.0), PV ("pos2", 0.35), PV ("detune", 5), PV ("mix", 0.4),
            PV ("uniVoices", 2), PV ("uniDetune", 10),
            PV ("cutoff", 4500), PV ("resonance", 1.0),
            PV ("lfoShape", 1), PV ("lfoRate", 0.4), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.7),
            PV ("lfoTarget2", 0), PV ("lfoAmt2", 0),
            PV ("attack", 0.01), PV ("decay", 0.25), PV ("sustain", 0.8), PV ("release", 0.3),
            PV ("chMix", 0.4), PV ("chRate", 0.5), PV ("dlSync", 5), PV ("dlFeedback", 0.3), PV ("dlMix", 0.15),
            PV ("rvMix", 0.15),
            PV ("wave3", 9), PV ("octave3", -1), PV ("detune3", -4), PV ("pos3", 0.5), PV ("level3", 0.28),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", -0.6) } },

        { "Lead - Reed Solo", {
            PV ("wave", 13), PV ("wave2", 13), PV ("pos1", 0.45), PV ("pos2", 0.2), PV ("detune", 4), PV ("mix", 0.3),
            PV ("voiceMode", 2), PV ("glide", 30),
            PV ("cutoff", 5500), PV ("resonance", 1.1),
            PV ("lfoShape", 0), PV ("lfoRate", 5.2), PV ("lfoTarget1", 13), PV ("lfoAmt1", 0.012),
            PV ("mwTarget", 15), PV ("mwAmt", 0.7),
            PV ("mx1Src", 8), PV ("mx1Dst", 3), PV ("mx1Amt", 0.5),
            PV ("attack", 0.06), PV ("decay", 0.3), PV ("sustain", 0.8), PV ("release", 0.25),
            PV ("rvSize", 0.3), PV ("rvMix", 0.2), PV ("dlSync", 12), PV ("dlFeedback", 0.3), PV ("dlMix", 0.15),
            PV ("wave3", 0), PV ("octave3", 1), PV ("detune3", 0), PV ("level3", 0.12), PV ("gain", 0.73) } },

        { "Bass - Resonant Growl", {
            PV ("wave", 8), PV ("wave2", 0), PV ("pos1", 0.2), PV ("octave2", -1), PV ("detune", 0), PV ("mix", 0.35),
            PV ("voiceMode", 1), PV ("glide", 30),
            PV ("fType", 1), PV ("cutoff", 2500), PV ("resonance", 1.2),
            PV ("lfoShape", 1), PV ("lfoSync", 5), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.8),
            PV ("attack", 0.003), PV ("decay", 0.2), PV ("sustain", 0.85), PV ("release", 0.12),
            PV ("dsType", 1), PV ("dsDrive", 0.5), PV ("dsMix", 0.4), PV ("eqLow", 2), PV ("gain", 0.65),
            PV ("wave3", 19), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.2), PV ("level3", 0.15),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },

        { "Bass - Fold Sub", {
            PV ("wave", 18), PV ("wave2", 0), PV ("pos1", 0.12), PV ("octave2", -1), PV ("detune", 0), PV ("mix", 0.5),
            PV ("voiceMode", 1), PV ("glide", 20),
            PV ("cutoff", 1800), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.4), PV ("sustain", 0.7), PV ("release", 0.15),
            PV ("mTarget", 3), PV ("mAmt", 0.5), PV ("mAttack", 0.001), PV ("mDecay", 0.25), PV ("mSustain", 0),
            PV ("dsType", 0), PV ("dsDrive", 0.3), PV ("dsMix", 0.15), PV ("eqLow", 2), PV ("gain", 0.7),
            PV ("wave3", 1), PV ("octave3", 0), PV ("detune3", 7), PV ("level3", 0.15) } },

        { "Bass - FM Grind", {
            PV ("wave", 16), PV ("wave2", 1), PV ("pos1", 0.25), PV ("octave2", -1), PV ("detune", 12), PV ("mix", 0.4),
            PV ("uniVoices", 2), PV ("uniDetune", 14), PV ("voiceMode", 1), PV ("glide", 25),
            PV ("fType", 1), PV ("cutoff", 1400), PV ("resonance", 2.0), PV ("lfoAmt1", 0),
            PV ("lfo2Shape", 1), PV ("lfo2Rate", 0.3), PV ("mx1Src", 2), PV ("mx1Dst", 3), PV ("mx1Amt", 0.5),
            PV ("attack", 0.003), PV ("decay", 0.25), PV ("sustain", 0.8), PV ("release", 0.12),
            PV ("dsType", 2), PV ("dsDrive", 0.4), PV ("dsMix", 0.3), PV ("gain", 0.54),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.4) } },

        { "Bass - Comb Wobble", {
            PV ("wave", 21), PV ("wave2", 0), PV ("pos1", 0.15), PV ("octave2", -1), PV ("detune", 0), PV ("mix", 0.4),
            PV ("voiceMode", 1), PV ("glide", 25),
            PV ("fType", 1), PV ("cutoff", 2000), PV ("resonance", 1.4),
            PV ("lfoShape", 1), PV ("lfoSync", 5), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.9),
            PV ("attack", 0.003), PV ("decay", 0.2), PV ("sustain", 0.85), PV ("release", 0.1),
            PV ("dsType", 0), PV ("dsDrive", 0.35), PV ("dsMix", 0.3), PV ("gain", 0.60),
            PV ("wave3", 22), PV ("octave3", 0), PV ("detune3", 0), PV ("pos3", 0.4), PV ("level3", 0.18),
            PV ("mx5Src", 1), PV ("mx5Dst", 16), PV ("mx5Amt", -0.6) } },

        { "Pluck - Glass Mallet", {
            PV ("wave", 14), PV ("wave2", 15), PV ("pos1", 0.2), PV ("pos2", 0.2), PV ("octave2", 1), PV ("detune", 4), PV ("mix", 0.3),
            PV ("cutoff", 9000), PV ("resonance", 0.8), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.5), PV ("sustain", 0), PV ("release", 0.5),
            PV ("mTarget", 3), PV ("mAmt", 0.8), PV ("mAttack", 0.001), PV ("mDecay", 0.4), PV ("mSustain", 0),
            PV ("chMix", 0.2), PV ("dlSync", 12), PV ("dlFeedback", 0.4), PV ("dlMix", 0.25),
            PV ("rvSize", 0.6), PV ("rvMix", 0.3),
            PV ("wave3", 0), PV ("octave3", 0), PV ("detune3", 0), PV ("level3", 0.3), PV ("gain", 0.69) } },

        { "Pluck - Bit Crush", {
            PV ("wave", 22), PV ("wave2", 22), PV ("pos1", 1.0), PV ("pos2", 0.3), PV ("octave2", 1), PV ("detune", 6), PV ("mix", 0.4),
            PV ("cutoff", 7000), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.001), PV ("decay", 0.22), PV ("sustain", 0), PV ("release", 0.2),
            PV ("mTarget", 3), PV ("mAmt", -0.8), PV ("mAttack", 0.001), PV ("mDecay", 0.2), PV ("mSustain", 0),
            PV ("dlSync", 6), PV ("dlFeedback", 0.3), PV ("dlMix", 0.2), PV ("rvSize", 0.3), PV ("rvMix", 0.15),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.22), PV ("gain", 0.70) } },

        { "Pluck - Sweep Stab", {
            PV ("wave", 7), PV ("wave2", 7), PV ("pos1", 0.1), PV ("pos2", 0.1), PV ("detune", 10), PV ("mix", 0.5),
            PV ("uniVoices", 3), PV ("uniDetune", 14),
            PV ("cutoff", 8000), PV ("resonance", 0.9), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.35), PV ("sustain", 0.1), PV ("release", 0.3),
            PV ("mTarget", 3), PV ("mAmt", 0.95), PV ("mAttack", 0.001), PV ("mDecay", 0.3), PV ("mSustain", 0.1),
            PV ("mx1Src", 3), PV ("mx1Dst", 4), PV ("mx1Amt", 0.95),
            PV ("dlSync", 12), PV ("dlFeedback", 0.35), PV ("dlMix", 0.25), PV ("rvSize", 0.4), PV ("rvMix", 0.2),
            PV ("wave3", 7), PV ("octave3", -1), PV ("detune3", 0), PV ("pos3", 0.1), PV ("level3", 0.3),
            PV ("mx5Src", 3), PV ("mx5Dst", 16), PV ("mx5Amt", 0.95), PV ("gain", 0.65) } },

        { "Arp - Hard Sync Run", {
            PV ("arpMode", 1), PV ("arpRate", 2), PV ("arpGate", 0.45), PV ("arpOct", 2),
            PV ("wave", 17), PV ("wave2", 17), PV ("pos1", 0.1), PV ("pos2", 0.5), PV ("detune", 7), PV ("mix", 0.3),
            PV ("cutoff", 4200), PV ("resonance", 1.2), PV ("lfoAmt1", 0),
            PV ("attack", 0.002), PV ("decay", 0.22), PV ("sustain", 0), PV ("release", 0.2),
            PV ("mTarget", 3), PV ("mAmt", 0.7), PV ("mAttack", 0.001), PV ("mDecay", 0.18), PV ("mSustain", 0),
            PV ("dlSync", 5), PV ("dlFeedback", 0.4), PV ("dlMix", 0.25), PV ("rvSize", 0.4), PV ("rvMix", 0.2),
            PV ("wave3", 2), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.25), PV ("gain", 0.68) } },

        { "Seq - Vowel Bounce", {
            PV ("arpMode", 6), PV ("arpRate", 2), PV ("arpGate", 0.6),
            PV ("seqPitch2", 3), PV ("seqPitch4", 7), PV ("seqPitch6", 10), PV ("seqPitch8", 12), PV ("seqPitch10", 7),
            PV ("seqPitch12", 5), PV ("seqPitch14", 3), PV ("seqOn5", 0), PV ("seqOn13", 0),
            PV ("wave", 11), PV ("wave2", 10), PV ("pos1", 0.0), PV ("pos2", 0.3), PV ("detune", 6), PV ("mix", 0.25),
            PV ("cutoff", 7000), PV ("resonance", 1.0),
            PV ("lfoShape", 2), PV ("lfoSync", 4), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.9),
            PV ("attack", 0.003), PV ("decay", 0.2), PV ("sustain", 0.5), PV ("release", 0.15),
            PV ("dlSync", 12), PV ("dlFeedback", 0.35), PV ("dlMix", 0.2), PV ("rvSize", 0.4), PV ("rvMix", 0.15),
            PV ("wave3", 0), PV ("octave3", -1), PV ("detune3", 0), PV ("level3", 0.3), PV ("gain", 0.64) } },

        { "FX - Digital Rain", {
            PV ("arpMode", 4), PV ("arpRate", 2), PV ("arpGate", 0.3), PV ("arpOct", 3),
            PV ("wave", 19), PV ("wave2", 19), PV ("pos1", 0.2), PV ("pos2", 0.6), PV ("octave2", 1), PV ("detune", 17), PV ("mix", 0.5),
            PV ("cutoff", 6000), PV ("resonance", 2.0),
            PV ("lfoShape", 5), PV ("lfoSync", 6), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.8),
            PV ("attack", 0.001), PV ("decay", 0.15), PV ("sustain", 0), PV ("release", 0.2),
            PV ("dlSync", 5), PV ("dlFeedback", 0.55), PV ("dlMix", 0.35), PV ("rvSize", 0.8), PV ("rvMix", 0.4),
            PV ("wave3", 14), PV ("octave3", 2), PV ("detune3", -13), PV ("pos3", 0.5), PV ("level3", 0.18) } },

        { "FX - Alien Choir", {
            PV ("wave", 20), PV ("wave2", 11), PV ("pos1", 0.1), PV ("pos2", 0.5), PV ("detune", 23), PV ("mix", 0.5),
            PV ("uniVoices", 5), PV ("uniDetune", 40), PV ("uniSpread", 1.0),
            PV ("cutoff", 5000), PV ("resonance", 1.0),
            PV ("lfoShape", 0), PV ("lfoRate", 0.09), PV ("lfoTarget1", 3), PV ("lfoAmt1", 0.9),
            PV ("lfo2Shape", 5), PV ("lfo2Rate", 0.6), PV ("mx1Src", 2), PV ("mx1Dst", 4), PV ("mx1Amt", 0.8),
            PV ("attack", 1.8), PV ("decay", 1.0), PV ("sustain", 0.85), PV ("release", 3.0),
            PV ("phMix", 0.4), PV ("phRate", 0.15), PV ("chMix", 0.3),
            PV ("rvSize", 0.95), PV ("rvMix", 0.5),
            PV ("wave3", 20), PV ("octave3", -1), PV ("detune3", 17), PV ("pos3", 0.4), PV ("level3", 0.3),
            PV ("mx5Src", 2), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6), PV ("gain", 0.66) } },

        { "Dark - Metal Gong", {
            PV ("wave", 16), PV ("wave2", 14), PV ("pos1", 0.1), PV ("pos2", 0.5), PV ("octave2", -1), PV ("detune", 19), PV ("mix", 0.4),
            PV ("cutoff", 6500), PV ("resonance", 1.0), PV ("lfoAmt1", 0),
            PV ("attack", 0.001), PV ("decay", 3.0), PV ("sustain", 0), PV ("release", 3.0),
            PV ("mTarget", 3), PV ("mAmt", 0.9), PV ("mAttack", 0.001), PV ("mDecay", 2.0), PV ("mSustain", 0),
            PV ("eqLow", 2), PV ("chMix", 0.25), PV ("chRate", 0.2),
            PV ("rvSize", 0.95), PV ("rvDamp", 0.4), PV ("rvMix", 0.5),
            PV ("wave3", 16), PV ("octave3", -2), PV ("detune3", -23), PV ("pos3", 0.3), PV ("level3", 0.35),
            PV ("mx5Src", 3), PV ("mx5Dst", 16), PV ("mx5Amt", 0.7), PV ("gain", 0.69) } },

        { "Dark - Grit Drone", {
            PV ("wave", 19), PV ("wave2", 10), PV ("pos1", 0.3), PV ("pos2", 0.2), PV ("octave2", -1), PV ("detune", 29), PV ("mix", 0.4),
            PV ("noiseType", 2), PV ("noiseLevel", 0.12), PV ("uniVoices", 3), PV ("uniDetune", 28),
            PV ("fType", 1), PV ("cutoff", 900), PV ("resonance", 3.0), PV ("lfoAmt1", 0),
            PV ("lfo2Shape", 5), PV ("lfo2Rate", 0.3), PV ("mx1Src", 2), PV ("mx1Dst", 3), PV ("mx1Amt", 0.7),
            PV ("attack", 1.2), PV ("decay", 1.0), PV ("sustain", 0.9), PV ("release", 2.5),
            PV ("dsType", 2), PV ("dsDrive", 0.5), PV ("dsMix", 0.4),
            PV ("dlSync", 3), PV ("dlFeedback", 0.5), PV ("dlMix", 0.3),
            PV ("rvSize", 0.9), PV ("rvMix", 0.45), PV ("gain", 0.6),
            PV ("wave3", 21), PV ("octave3", -2), PV ("detune3", 13), PV ("pos3", 0.3), PV ("level3", 0.35),
            PV ("mx5Src", 2), PV ("mx5Dst", 16), PV ("mx5Amt", 0.6) } },
    };
    return list;
}

#undef PV
