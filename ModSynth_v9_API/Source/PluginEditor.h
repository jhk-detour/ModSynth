#pragma once
#include "PluginProcessor.h"
#include "AiPreset.h"
#include "LessonOverlay.h"
#include "UiFont.h"
#include "UserPresets.h"
#include "Svf.h"
#include "FxDsp.h"
#include <juce_dsp/juce_dsp.h>

namespace Theme
{
inline const juce::Colour bg     { 0xff12141a };
inline const juce::Colour panel  { 0xff1b1e26 };
inline const juce::Colour scope  { 0xff0d0f14 };
inline const juce::Colour grid   { 0xff2a2e3a };
inline const juce::Colour text   { 0xffffffff };
inline const juce::Colour dim    { 0xffe4e8f0 };
inline const juce::Colour hint   { 0xffb8bfcc };
inline const juce::Colour osc1   { 0xff4fc3f7 };
inline const juce::Colour osc2   { 0xffff8a65 };
inline const juce::Colour osc3   { 0xffd4e157 };
inline const juce::Colour lfo    { 0xffb388ff };
inline const juce::Colour lfo2   { 0xfff48fb1 };
inline const juce::Colour filter { 0xff81c784 };
inline const juce::Colour env    { 0xffffd54f };
inline const juce::Colour mod    { 0xff4dd0e1 };
inline const juce::Colour noise  { 0xff9e9e9e };
}

//==============================================================================
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

//==============================================================================
// Serum-style wavetable view: all frames stacked in perspective (frame 1 in front), the frame
// currently being played highlighted, and a position bar on the right. Follows the live,
// modulated position while notes are playing. Basic shapes and samples are drawn too.
class WaveView : public juce::Component, private juce::Timer
{
public:
    WaveView (ModSynthAudioProcessor& p, int oscIndex) : proc (p), index (oscIndex) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ModSynthAudioProcessor& proc;
    int index;
};

// LFO view: the selected shape, both routing slots at their amounts, a moving playhead
// and a read-out of what each slot is doing to its target.
class LfoScope : public juce::Component, private juce::Timer
{
public:
    // which = 1 for LFO 1 (two routes of its own), 2 for LFO 2 (shows the matrix slots that use it)
    explicit LfoScope (ModSynthAudioProcessor& p, int which = 1);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    ModSynthAudioProcessor& proc;
    int which;
    double phase = 0.0, lastTime = 0.0;
};

// ADSR graph drawn from the knob values, with a live dot while a note plays.
// kind: 0 amp envelope, 1 mod envelope, 2 Env 2 (routed through the matrix)
class EnvScope : public juce::Component, private juce::Timer
{
public:
    enum Kind { Amp = 0, Mod = 1, Env2 = 2 };
    EnvScope (ModSynthAudioProcessor& p, Kind k) : proc (p), kind (k) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ModSynthAudioProcessor& proc;
    Kind kind;
};

//==============================================================================
// Combined output of the three oscillators plus noise (before the filter): osc 1, osc 2, their mix,
// and the mix with noise riding on top.
class MixView : public juce::Component, private juce::Timer
{
public:
    explicit MixView (ModSynthAudioProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ModSynthAudioProcessor& proc;
};

// Low-pass response curve for the current cutoff and resonance.
class FilterView : public juce::Component, private juce::Timer
{
public:
    explicit FilterView (ModSynthAudioProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ModSynthAudioProcessor& proc;
};

//==============================================================================
class KnobComp : public juce::Component
{
public:
    KnobComp (juce::AudioProcessorValueTreeState&, const juce::String& id,
              const juce::String& name, juce::Colour accent);
    void resized() override;
private:
    juce::Slider slider;
    juce::Label label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class ChoiceComp : public juce::Component
{
public:
    ChoiceComp (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name);
    void resized() override;
private:
    juce::Label label;
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

// Dropdown + Load button + file name for an oscillator source or the LFO shape.
// Audio files can also be dragged onto it.
class SourceComp : public juce::Component,
                   public juce::FileDragAndDropTarget,
                   private juce::Timer
{
public:
    enum class Kind { Oscillator, LfoShape };

    SourceComp (ModSynthAudioProcessor&, Kind, int oscIndex, const juce::String& waveId, const juce::String& titleText);
    void resized() override;
    void paint (juce::Graphics&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true;  repaint(); }
    void fileDragExit (const juce::StringArray&) override            { dragging = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void refreshText() { timerCallback(); }       // file name / hint, in the current language

private:
    void timerCallback() override;
    void chooseFile();
    void loadFile (const juce::File&);

    ModSynthAudioProcessor& proc;
    Kind kind;
    int index;
    juce::String waveId;
    bool dragging = false;

    juce::Label title, fileLabel;
    juce::ComboBox box;
    juce::TextButton loadButton { "Load..." };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String shownName;
};

//==============================================================================
// Small graph for each effect: distortion curve, chorus LFOs, phaser sweep, EQ response,
// delay taps (ping-pong), reverb tail.
class FxView : public juce::Component, private juce::Timer
{
public:
    enum class Kind { Distortion, Chorus, Phaser, Eq, Delay, Reverb };
    FxView (ModSynthAudioProcessor& p, Kind k) : proc (p), kind (k) { startTimerHz (20); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ModSynthAudioProcessor& proc;
    Kind kind;
};

// Vertical wheel. Pitch wheel springs back to the centre when released; the mod wheel stays put.
// Follows the value when it is changed from elsewhere (e.g. a MIDI controller).
class WheelComp : public juce::Component, private juce::Timer
{
public:
    WheelComp (std::atomic<float>& value, bool bipolar, const juce::String& name, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { dragging = true; setFromMouse (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFromMouse (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { value.store (0.0f); }
private:
    void timerCallback() override { repaint(); }
    void setFromMouse (const juce::MouseEvent&);
    juce::Rectangle<float> track() const;

    std::atomic<float>& value;
    bool bipolar;
    juce::String name;
    juce::Colour accent;
    bool dragging = false;
};

//==============================================================================
// On/off button bound to a bool parameter.
class ToggleComp : public juce::Component
{
public:
    ToggleComp (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& text, juce::Colour accent);
    void resized() override;
private:
    juce::TextButton button;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

// Six modulation slots: source -> target with a bipolar amount.
class MatrixPanel : public juce::Component
{
public:
    explicit MatrixPanel (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    struct Row
    {
        juce::ComboBox src, dst;
        juce::Slider amount { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aSrc, aDst;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aAmt;
    };
    std::vector<std::unique_ptr<Row>> rows;
};

// 16-step pattern editor for the sequencer mode: drag a bar to set the pitch, click the dot to mute a step.
class SeqView : public juce::Component, private juce::Timer
{
public:
    explicit SeqView (ModSynthAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Rectangle<int> stepBounds (int step, bool dot) const;      // for lesson highlights
private:
    void timerCallback() override { repaint(); }
    int  stepAt (float x) const;
    void setPitchFromY (int step, float y);
    juce::Rectangle<float> barArea() const;

    ModSynthAudioProcessor& proc;
    int dragStep = -1;
};

// Drag-to-reorder effects strip; click a block to switch the effect on or off.
class FxChainBar : public juce::Component, private juce::Timer
{
public:
    explicit FxChainBar (ModSynthAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Rectangle<int> blockBounds (int fx) const;                 // for lesson highlights
private:
    void timerCallback() override { if (dragSlot < 0) repaint(); }
    int slotAt (float x) const;

    ModSynthAudioProcessor& proc;
    int dragSlot = -1;
    float dragX = 0.0f, startX = 0.0f;
    bool moved = false;
};

// Output spectrum (click to switch to the waveform).
class AnalyzerView : public juce::Component, private juce::Timer
{
public:
    explicit AnalyzerView (ModSynthAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { scopeMode = ! scopeMode; repaint(); }
private:
    void timerCallback() override;
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;

    ModSynthAudioProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, fftSize / 2> smooth {};
    std::array<float, 1024> wave {};
    bool scopeMode = false;
};

//==============================================================================
// Everything the plugin shows, laid out on a fixed canvas and split into four pages.
class ModSynthContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1280, kHeight = 1174;

    explicit ModSynthContent (ModSynthAudioProcessor&);
    ~ModSynthContent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Lessons. Public so they can be driven without a network connection (tests).
    bool startLesson (const juce::String& reply);
    void endLesson();
    LessonOverlay::Anchor findAnchor (const juce::String& paramId);
    LessonOverlay& getLesson() { return lesson; }
    void applyLanguage();                         // shows everything in the language Lang is set to
   #if ! MODSYNTH_AI_API
    juce::String makePrompt (const juce::String& request, bool suggestion);      // what the copy buttons put on the clipboard
    bool usePastedReply (const juce::String& text);                              // a sound or a lesson, told apart by content
   #endif
    void setPage (int page);
    int  getPage() const { return currentPage; }

private:
    struct Group

    {
        juce::String title;
        std::vector<juce::Component*> items;
        int weight;
        juce::Rectangle<int> bounds {};
        juce::Component* top = nullptr;       // optional graph / big component shown above (or instead of) the knobs
        int page = 0;
    };

    void layoutRow (juce::Rectangle<int> row, int first, int last);
    void timerCallback() override;
    void showLessonProgress();
    void forgetSound();
    void setGoalMark (const juce::String& paramId, bool on, float goal = 0.0f);
    void setBusy (bool);

    // presets
    struct PresetEntry { bool user; juce::String name; int factoryIndex; };
    void rebuildPresetList();
    void selectEntry (int entryIndex);
    void stepPreset (int delta);
    void showSaveDialog();
    juce::String currentKey() const;

    // AI
    void setStatus (const juce::String&, bool error = false);
    void captureUndo();
    void restoreUndo();
    bool applyReply (const juce::String& text, const juce::String& description);
    void copyPrompt (bool suggestion);
    void aiGenerate();
    void aiSuggest();
    bool readyToAsk (juce::String& text);
    void showKeyDialog();

    ModSynthAudioProcessor& proc;
    UiFont::Keeper fonts;                         // first, so it outlives everything that draws text
    KnobLookAndFeel lnf;
    WaveView view1, view2, view3;
    MixView mixView;
    FilterView filterView;
    LfoScope lfoScope, lfo2Scope;
    EnvScope ampScope, modScope, env2Scope;
    FxView distView, chorusView, phaserView, eqView, delayView, reverbView;
    AnalyzerView analyzer;
    SeqView seqView;
    FxChainBar fxChain;
    MatrixPanel matrix;

    SourceComp src1, src2, src3, lfoShape;
    KnobComp   pos1, root1, phase1, pos2, root2, phase2, octave2, detune;
    KnobComp   pos3, root3, phase3, octave3, detune3, level3;
    ChoiceComp fType;
    KnobComp   cutoff, resonance, keyTrack;
    ChoiceComp lfoTarget1, lfoTarget2, lfoSync;
    KnobComp   lfoRate, lfoAmt1, lfoAmt2;
    KnobComp   attack, decay, sustain, release;
    KnobComp   mAttack, mDecay, mSustain, mRelease;
    ChoiceComp mTarget;
    ChoiceComp noiseType;
    KnobComp   mAmt, mix, noiseLevel, gain;
    KnobComp   uniVoices, uniDetune, uniSpread;
    ChoiceComp voiceMode;
    KnobComp   glide, tune;
    ChoiceComp f2Type;
    KnobComp   f2Cutoff, f2Res;
    ChoiceComp lfo2Shape, lfo2Sync;
    KnobComp   lfo2Rate, e2Attack, e2Decay, e2Sustain, e2Release;
    ChoiceComp mwTarget;
    KnobComp   mwAmt, bendRange, mpeRange;
    ToggleComp mpe;
    ChoiceComp dsType, dlSync;
    KnobComp   dsDrive, dsMix, chRate, chDepth, chMix, phRate, phDepth, phFeedback, phMix;
    KnobComp   eqLow, eqMid, eqMidFreq, eqHigh;
    KnobComp   dlTime, dlFeedback, dlMix, rvSize, rvDamp, rvMix;
    ChoiceComp arpMode, arpRate;
    KnobComp   arpGate, arpOct, arpSwing, seqLen;
    ToggleComp arpLatch;

    // header: preset browser, dice, tempo
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" },
                     starButton { juce::String::fromUTF8 ("\xe2\x98\x85") }, favsButton { "Favs" },
                     diceButton { "Dice" }, mutateButton { "Mutate" };
    juce::Label tempoLabel;
    juce::Slider tempoSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::AudioProcessorValueTreeState::SliderAttachment tempoAttachment;

    juce::TextButton languageButton;
    int shownLanguage = 0;                        // Lang::generation() this window was last drawn for

    // AI bar
    juce::TextEditor promptBox;
    juce::TextButton newButton { "New sound" }, suggestButton { "Suggest a change" }, undoButton { "Undo" }, keyButton { "Key..." };
    juce::String soundDescription;                // what the current sound was made from
    juce::StringArray earlierRequests;            // suggestions made about it so far
    int lessonEpoch = 0;                          // changes whenever a new sound replaces the one a lesson was asked for
    juce::StringArray goalMarks;
   #if ! MODSYNTH_AI_API
    enum class Waiting { Nothing, Sound, Suggestion };
    Waiting waiting = Waiting::Nothing;           // which prompt was copied last
    juce::String waitingText, lastPrompt;
    int waitingEpoch = 0;
   #endif
    juce::Label status;

    // tabs
    std::array<juce::TextButton, 4> tabs;
    int currentPage = 0;

    // performance
    WheelComp pitchWheel, modWheel;
    juce::MidiKeyboardComponent keyboard;

    std::vector<Group> groups;
    LessonOverlay lesson;
    std::vector<PresetEntry> entries;
    juce::String selectedKey;
    int shownProgram = -1;
    bool favsOnly = false;

    juce::MemoryBlock undoState;
    bool undoAvailable = false;
    std::unique_ptr<juce::AlertWindow> saveDialog, keyDialog;
   #if MODSYNTH_AI_API
    AiPreset::AiClient client;
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSynthContent)
};

//==============================================================================
// The window the host sees: scales the fixed layout to whatever size the user drags it to.
class ModSynthAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ModSynthAudioProcessorEditor (ModSynthAudioProcessor&);
    void resized() override;

private:
    ModSynthContent content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSynthAudioProcessorEditor)
};
