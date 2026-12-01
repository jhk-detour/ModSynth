#include "PluginEditor.h"
#include <complex>
#include "Oscillator.h"
#include "Sync.h"
#include "Fx.h"
#include "Presets.h"
#include "BuiltinTables.h"

namespace
{
juce::Font font (float size, bool bold = false) { return UiFont::get (size, bold); }

double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

const char* audioExtensions = "wav;aif;aiff;flac;ogg;mp3";

const char* const targetNames[] = { "Off", "Osc1 Pitch", "Osc2 Pitch", "Osc1 WT Pos", "Osc2 WT Pos",
                                    "Osc1 Level", "Osc2 Level", "Cutoff", "Resonance", "Amp", "Noise Level",
                                    "Filter2 Cutoff", "Unison Detune", "Pitch (all)", "Pan",
                                    "Osc3 Pitch", "Osc3 WT Pos", "Osc3 Level" };

const char* const lfoShapeNames[] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Custom" };

// Stable pseudo-random value for the n-th cycle of the Random LFO shape (display only).
float randomHeld (int k)
{
    float r = std::sin ((float) k * 12.9898f + 4.1f) * 43758.5453f;
    r -= std::floor (r);
    return r * 2.0f - 1.0f;
}

juce::String fmtTime (float v)
{
    return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
}

// Describes what a modulation slot is doing to its target right now (same maths as the voice).
// m: modulator (-1..1 for the LFO, 0..1 for an envelope), u: the same signal as 0..1.
juce::String describeMod (int target, float amount, float m, float u,
                          float cutoff, float res, float p1, float p2, float p3, float noise)
{
    if (target <= 0 || target > 17)
        return {};

    const juce::String name = Lang::t (targetNames[target]);

    switch (target)
    {
        case 1:
        case 2:
        case 15:
        {
            const float st = m * amount * 12.0f;
            return name + ": " + (st > 0.0f ? "+" : "") + juce::String (st, 1) + " st";
        }
        case 3:
        case 4:
        case 16:
        {
            const float p = target == 3 ? p1 : target == 4 ? p2 : p3;
            const float v = juce::jlimit (0.0f, 1.0f, p + amount * u * (amount >= 0.0f ? 1.0f - p : p));
            return name + ": " + juce::String (juce::roundToInt (v * 100.0f)) + " %";
        }
        case 7:
        {
            const float fc = juce::jlimit (20.0f, 20000.0f, cutoff * std::exp2 (m * amount * 4.0f));
            return name + ": " + (fc >= 1000.0f ? juce::String (fc / 1000.0f, 2) + " kHz"
                                                : juce::String (juce::roundToInt (fc)) + " Hz");
        }
        case 8:
        {
            const float q = juce::jlimit (0.5f, 12.0f, res * std::exp2 (m * amount * 2.0f));
            return name + ": Q " + juce::String (q, 2);
        }
        case 10:
        {
            const float v = juce::jlimit (0.0f, 1.0f, noise + amount * u);
            return name + ": " + juce::String (juce::roundToInt (v * 100.0f)) + " %";
        }
        case 11:
        {
            const float oct = m * amount * 4.0f;
            return name + ": " + (oct > 0.0f ? "+" : "") + juce::String (oct, 1) + " oct";
        }
        case 12:
        {
            const float ct = m * amount * 50.0f;
            return name + ": " + (ct > 0.0f ? "+" : "") + juce::String (juce::roundToInt (ct)) + " ct";
        }
        case 13:
        {
            const float st = m * amount * 12.0f;
            return name + ": " + (st > 0.0f ? "+" : "") + juce::String (st, 1) + " st";
        }
        case 14:
        {
            const float pn = juce::jlimit (-1.0f, 1.0f, m * amount);
            return name + ": " + (pn < -0.02f ? "L " : pn > 0.02f ? "R " : "C ") + juce::String (juce::roundToInt (std::abs (pn) * 100.0f)) + " %";
        }
        default:   // 5, 6, 9, 17: level / amp
        {
            const float f = 1.0f - std::abs (amount) * (amount >= 0.0f ? u : 1.0f - u);
            return name + ": " + juce::String (juce::roundToInt (f * 100.0f)) + " %";
        }
    }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> b)
{
    g.setColour (Theme::scope);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Theme::grid);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
}

// Serum-style stack: every frame is drawn as a line in perspective (frame 1 in front, last frame
// at the back), each one hiding the lines behind it. The frame at 'pos' is highlighted on top.
void drawWavetableStack (juce::Graphics& g, juce::Rectangle<float> area, const OscSource& s,
                         juce::Colour accent, float pos)
{
    constexpr int pts = 128;
    const float depthX = area.getWidth() * 0.16f;
    const float depthY = area.getHeight() * 0.42f;
    const float waveW  = area.getWidth() - depthX;
    const float ampH   = (area.getHeight() - depthY) * 0.5f;
    const int   show   = juce::jmin (s.numFrames, 40);

    auto originFor = [&] (float t)
    {
        return juce::Point<float> (area.getX() + t * depthX, area.getBottom() - ampH - t * depthY);
    };

    auto frameValue = [&] (int f, int i)
    {
        const int idx = juce::jmin (Osc::frameSize - 1, i * (Osc::frameSize - 1) / (pts - 1));
        return s.frames[(size_t) f * (size_t) Osc::frameSize + (size_t) idx];
    };

    for (int k = show - 1; k >= 0; --k)
    {
        const float t = show > 1 ? (float) k / (float) (show - 1) : 0.0f;
        const int   f = show > 1 ? juce::roundToInt (t * (float) (s.numFrames - 1)) : 0;
        const auto  o = originFor (t);

        juce::Path line;
        for (int i = 0; i < pts; ++i)
        {
            const float x = o.x + (float) i / (float) (pts - 1) * waveW;
            const float y = o.y - frameValue (f, i) * ampH * 0.9f;
            if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }

        juce::Path hide (line);                       // hides the lines further back
        hide.lineTo (o.x + waveW, o.y + ampH);
        hide.lineTo (o.x, o.y + ampH);
        hide.closeSubPath();
        g.setColour (Theme::scope);
        g.fillPath (hide);

        g.setColour (accent.withAlpha (0.25f + 0.55f * (1.0f - t)));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // highlighted frame at the current (possibly modulated) position
    const float tp = juce::jlimit (0.0f, 1.0f, pos);
    const auto  o  = originFor (tp);

    juce::Path line;
    for (int i = 0; i < pts; ++i)
    {
        const float ph = (float) i / (float) (pts - 1);
        const float v  = Osc::wavetableSample (s, ph, tp);
        const float x  = o.x + ph * waveW;
        const float y  = o.y - v * ampH * 0.9f;
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }

    juce::Path fill (line);
    fill.lineTo (o.x + waveW, o.y);
    fill.lineTo (o.x, o.y);
    fill.closeSubPath();
    g.setColour (accent.withAlpha (0.22f));
    g.fillPath (fill);
    g.setColour (accent.brighter (0.7f));
    g.strokePath (line, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace

//==============================================================================
// Look and feel
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Label::textColourId,               Theme::text);
    setColour (juce::Slider::textBoxTextColourId,       Theme::text);
    setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId,      Theme::scope);
    setColour (juce::ComboBox::textColourId,            Theme::text);
    setColour (juce::ComboBox::outlineColourId,         Theme::grid);
    setColour (juce::ComboBox::arrowColourId,           Theme::dim);
    setColour (juce::PopupMenu::backgroundColourId,     Theme::panel);
    setColour (juce::PopupMenu::textColourId,           Theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::grid);
    setColour (juce::PopupMenu::highlightedTextColourId, Theme::text);
    setColour (juce::TextButton::buttonColourId,        Theme::scope);
    setColour (juce::TextButton::textColourOffId,       Theme::text);
}

juce::Font KnobLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return font (12.5f);
}

juce::Font KnobLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (14.5f); }
juce::Font KnobLookAndFeel::getPopupMenuFont()           { return font (13.0f); }
juce::Font KnobLookAndFeel::getAlertWindowTitleFont()    { return font (16.0f, true); }
juce::Font KnobLookAndFeel::getAlertWindowMessageFont()  { return font (13.5f); }
juce::Font KnobLookAndFeel::getAlertWindowFont()         { return font (13.0f); }

juce::Font KnobLookAndFeel::getLabelFont (juce::Label& l)
{
    return dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr ? font (13.0f) : l.getFont();
}

// a slim arrow, so long names fit
void KnobLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    const float x = (float) w - 11.0f, y = (float) h * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath (x - 4.5f, y - 2.0f);
    arrow.lineTo (x, y + 2.5f);
    arrow.lineTo (x + 4.5f, y - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 0.9f : 0.2f));
    g.strokePath (arrow, juce::PathStrokeType (1.8f));
}

void KnobLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setFont (getComboBoxFont (box));
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  c      = bounds.getCentre();
    const float angle  = startAngle + pos * (endAngle - startAngle);
    const float arcR   = radius - 3.0f;
    const juce::PathStrokeType stroke (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Theme::grid);
    g.strokePath (track, stroke);

    // bipolar knobs (amounts, detune) fill outwards from the zero point
    float fromAngle = startAngle;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

    juce::Path value;
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f,
                         juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (value, stroke);

    if (s.getProperties().contains ("goal"))          // lesson: where this knob should end up
    {
        const double goal = juce::jlimit (s.getMinimum(), s.getMaximum(), (double) s.getProperties()["goal"]);
        const float ga = startAngle + (float) s.valueToProportionOfLength (goal) * (endAngle - startAngle);
        const juce::Line<float> tick (c.getPointOnCircumference (arcR - 5.0f, ga), c.getPointOnCircumference (arcR + 5.0f, ga));
        g.setColour (juce::Colours::black);
        g.drawLine (tick, 6.0f);
        g.setColour (juce::Colour (0xffffca28));
        g.drawLine (tick, 3.5f);
    }

    const float bodyR = radius - 10.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f4d), c.x, c.y - bodyR,
                                             juce::Colour (0xff1c1f27), c.x, c.y + bodyR, false));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 2.0f, 3.0f, bodyR * 0.5f, 1.5f);
    g.setColour (Theme::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
// Wavetable / oscillator view
void WaveView::paint (juce::Graphics& g)
{
    const auto accent = index == 0 ? Theme::osc1 : index == 1 ? Theme::osc2 : Theme::osc3;
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);

    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const int   waveRaw = juce::jlimit (0, Builtin::firstIndex + Builtin::count - 1, (int) P (index == 0 ? "wave" : index == 1 ? "wave2" : "wave3"));
    const int   wave    = Builtin::effective (waveRaw);          // built-in tables draw like the "Wavetable" source
    const float knobPos = P (index == 0 ? "pos1" : index == 1 ? "pos2" : "pos3");
    const bool  live    = proc.viz.active.load();
    const float livePos = (index == 0 ? proc.viz.pos1 : index == 1 ? proc.viz.pos2 : proc.viz.pos3).load();
    const auto  loaded  = proc.getSource (index);
    const OscSource* src = waveRaw >= Builtin::firstIndex ? Builtin::get (waveRaw) : loaded.get();

    static const juce::StringArray waveNames = Builtin::waveChoices();
    const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");

    // header
    auto head = getLocalBounds().reduced (12, 0).withTrimmedTop (8).removeFromTop (16);
    juce::String title = Lang::t ("OSC " + juce::String (index + 1)) + dot + Lang::t (waveNames[waveRaw]);
    if (wave >= 4 && waveRaw < Builtin::firstIndex && src != nullptr)
        title += dot + src->name;

    g.setFont (font (12.0f, true));
    g.setColour (accent);
    g.drawText (title, head, juce::Justification::left);

    auto area = b.reduced (12.0f, 0.0f);
    area.removeFromTop (30.0f);
    area.removeFromBottom (10.0f);

    auto hint = [&] (const juce::String& text)
    {
        g.setColour (Theme::dim);
        g.setFont (font (12.0f));
        g.drawText (Lang::t (text), area, juce::Justification::centred);
    };

    const float cy = area.getCentreY();
    const float ampH = area.getHeight() * 0.5f;

    // ---- wavetable: stacked frames + position bar ----
    if (wave == 4)
    {
        if (src == nullptr || src->numFrames < 1)
        {
            hint ("Load an audio file to build a wavetable");
            return;
        }

        const float shownPos = live ? livePos : knobPos;
        const int   frame    = juce::roundToInt (shownPos * (float) (src->numFrames - 1)) + 1;

        g.setFont (font (12.0f, true));
        g.setColour (Theme::dim);
        g.drawText (Lang::t ("Frame") + " " + juce::String (frame) + " / " + juce::String (src->numFrames) + dot
                        + juce::String (juce::roundToInt (shownPos * 100.0f)) + " %",
                    head, juce::Justification::right);

        auto bar = area.removeFromRight (14.0f);
        area.removeFromRight (10.0f);

        drawWavetableStack (g, area, *src, accent, shownPos);

        g.setColour (Theme::grid);
        g.fillRoundedRectangle (bar, 4.0f);
        const float ky = bar.getBottom() - knobPos * bar.getHeight();
        g.setColour (accent.withAlpha (0.55f));
        g.fillRoundedRectangle (bar.withTop (ky), 4.0f);          // Position knob
        if (live)
        {
            const float ly = bar.getBottom() - livePos * bar.getHeight();
            g.setColour (juce::Colours::white);                   // where modulation has moved it
            g.fillEllipse (bar.getCentreX() - 5.0f, ly - 5.0f, 10.0f, 10.0f);
        }
        return;
    }

    // ---- basic shapes: two cycles ----
    g.setColour (Theme::grid);
    g.drawHorizontalLine ((int) cy, area.getX(), area.getRight());

    if (wave < 4)
    {
        const int n = juce::jmax (2, (int) area.getWidth());
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float t  = (float) i / (float) (n - 1);
            const float tt = juce::jmin (t * 2.0f, 1.9999f);
            float ph = tt - std::floor (tt) + P (index == 0 ? "phase1" : index == 1 ? "phase2" : "phase3");
            ph -= std::floor (ph);
            const float v  = Osc::sample (wave, ph, 0.01f);
            const float x  = area.getX() + t * area.getWidth();
            const float y  = cy - v * ampH * 0.85f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }

        juce::Path fill (p);
        fill.lineTo (area.getRight(), cy);
        fill.lineTo (area.getX(), cy);
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.15f));
        g.fillPath (fill);
        g.setColour (accent);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    // ---- sample: whole-file overview ----
    if (src == nullptr || (int) src->overview.size() != Osc::overviewSize)
    {
        hint ("Load an audio file to play it as a sample");
        return;
    }

    g.setFont (font (12.0f, true));
    g.setColour (Theme::dim);
    g.drawText (juce::String ((double) src->sample.size() / src->sampleRate, 2) + " s", head, juce::Justification::right);

    const int cols = juce::jmax (2, (int) area.getWidth());
    g.setColour (accent.withAlpha (0.8f));
    for (int i = 0; i < cols; ++i)
    {
        const float fi = (float) i / (float) (cols - 1) * (float) (Osc::overviewSize - 1);
        const int   i0 = (int) fi;
        const int   i1 = juce::jmin (i0 + 1, Osc::overviewSize - 1);
        const float v  = src->overview[(size_t) i0] + (fi - (float) i0) * (src->overview[(size_t) i1] - src->overview[(size_t) i0]);
        const float h  = std::abs (v) * ampH * 0.9f;
        g.fillRect (area.getX() + (float) i, cy - h, 1.0f, juce::jmax (1.0f, 2.0f * h));
    }
}

//==============================================================================
// LFO scope
LfoScope::LfoScope (ModSynthAudioProcessor& p, int whichLfo) : proc (p), which (whichLfo)
{
    lastTime = nowSeconds();
    startTimerHz (30);
}

void LfoScope::timerCallback()
{
    const double now  = nowSeconds();
    const bool second = which == 2;
    const double rate = (double) Sync::lfoHz ((int) proc.apvts.getRawParameterValue (second ? "lfo2Sync" : "lfoSync")->load(),
                                                  proc.apvts.getRawParameterValue (second ? "lfo2Rate" : "lfoRate")->load(),
                                                  proc.viz.bpm.load());
    phase += rate * (now - lastTime);
    phase -= std::floor (phase);
    lastTime = now;
    repaint();
}

void LfoScope::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);

    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool second = which == 2;
    const int   shape  = second ? juce::jlimit (0, 5, (int) P ("lfo2Shape")) : juce::jlimit (0, 6, (int) P ("lfoShape"));
    const int   syncIdx = (int) P (second ? "lfo2Sync" : "lfoSync");
    const float rate   = Sync::lfoHz (syncIdx, P (second ? "lfo2Rate" : "lfoRate"), proc.viz.bpm.load());
    int   t1 = 0, t2 = 0;
    float a1 = 0.0f, a2 = 0.0f;
    if (! second)
    {
        t1 = (int) P ("lfoTarget1");  t2 = (int) P ("lfoTarget2");
        a1 = P ("lfoAmt1");           a2 = P ("lfoAmt2");
    }
    else
    {
        // LFO 2 has no routes of its own: show the first matrix slot that uses it (source 2 = LFO 2);
        // the panel is narrow, so one read-out is all that fits (the matrix itself lists the rest)
        int found = 0;
        for (int n = 1; n <= 6 && found < 1; ++n)
        {
            const juce::String base = "mx" + juce::String (n);
            if ((int) P ((base + "Src").toRawUTF8()) != 2)
                continue;
            const int   dst = (int) P ((base + "Dst").toRawUTF8());
            const float amt = P ((base + "Amt").toRawUTF8());
            if (dst == 0 || amt == 0.0f)
                continue;
            (found == 0 ? t1 : t2) = dst;
            (found == 0 ? a1 : a2) = amt;
            ++found;
        }
    }
    const float cutoff = P ("cutoff"), res = P ("resonance");
    const float pos1   = P ("pos1"),   pos2 = P ("pos2");
    const float noiseLvl = P ("noiseLevel");

    const bool  live = proc.viz.active.load();
    const float ph   = live ? (second ? proc.viz.lfo2Phase.load() : proc.viz.lfoPhase.load()) : (float) phase;
    const auto  tbl  = second ? decltype (proc.getLfo()) {} : proc.getLfo();

    auto shapeAt = [&] (float t)          // t in 0..2 (two cycles)
    {
        const int   cyc = (int) t;
        const float p   = t - (float) cyc;
        return Osc::lfoShapeValue (shape, p, tbl.get(), randomHeld (cyc));
    };

    const bool useA = t1 != 0 && a1 != 0.0f;
    const bool useB = t2 != 0 && a2 != 0.0f;

    auto area = b.reduced (12.0f, 0.0f);
    area.removeFromTop (40.0f);
    area.removeFromBottom (8.0f);
    auto Y = [&] (float v) { return area.getCentreY() - v * area.getHeight() * 0.5f; };

    g.setColour (Theme::grid);
    g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());
    for (int i = 0; i <= 4; ++i)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 4.0f), area.getY(), area.getBottom());

    if (shape == 6 && tbl == nullptr)
    {
        g.setColour (Theme::dim);
        g.setFont (font (12.0f));
        g.drawText (Lang::t ("Load an audio file to use it as the LFO shape"), area, juce::Justification::centred);
    }
    else
    {
        const int n = juce::jmax (2, (int) area.getWidth());
        juce::Path full, pa, pb;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float v = shapeAt (juce::jmin (t * 2.0f, 1.9999f));
            const float x = area.getX() + t * area.getWidth();
            auto add = [&] (juce::Path& p, float val) { if (i == 0) p.startNewSubPath (x, Y (val)); else p.lineTo (x, Y (val)); };
            add (full, v);
            add (pa, v * a1);
            add (pb, v * a2);
        }

        const juce::PathStrokeType thin (1.0f);
        const juce::PathStrokeType bold (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        g.setColour (Theme::lfo.withAlpha (useA || useB ? 0.22f : 0.9f));
        g.strokePath (full, useA || useB ? thin : bold);
        if (useA) { g.setColour (Theme::lfo);  g.strokePath (pa, bold); }
        if (useB) { g.setColour (Theme::lfo2); g.strokePath (pb, bold); }

        // playheads (one per displayed cycle)
        auto dots = [&] (float amt, juce::Colour col)
        {
            for (int cyc = 0; cyc < 2; ++cyc)
            {
                const float v = shapeAt (juce::jmin (ph + (float) cyc, 1.9999f));
                const float x = area.getX() + (ph + (float) cyc) * area.getWidth() * 0.5f;
                const float y = Y (v * amt);
                g.setColour (col.withAlpha (cyc == 0 ? 0.9f : 0.35f));
                g.drawVerticalLine ((int) x, juce::jmin (y, area.getCentreY()), juce::jmax (y, area.getCentreY()));
                g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
            }
        };
        if (useA) dots (a1, Theme::lfo);
        if (useB) dots (a2, Theme::lfo2);
        if (! useA && ! useB) dots (1.0f, Theme::lfo);
    }

    // header + live read-outs
    const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    const float vNow = live ? (second ? proc.viz.lfo2Value.load() : proc.viz.lfoValue.load())
                            : shapeAt (juce::jmin (ph, 1.9999f));
    const float uNow = 0.5f + 0.5f * vNow;

    juce::String shapeName = Lang::t (lfoShapeNames[shape]);
    if (shape == 6 && tbl != nullptr)
        shapeName += ": " + tbl->name;

    auto top   = getLocalBounds().reduced (12, 0);
    auto line1 = top.withY (8).withHeight (14);
    auto line2 = top.withY (22).withHeight (14);
    const juce::String arrow = juce::String::fromUTF8 ("\xe2\x86\x92 ");

    g.setFont (font (11.5f, true));
    g.setColour (Theme::dim);
    const juce::String rateText = syncIdx > 0
            ? Lang::t (Sync::names()[syncIdx]) + " @ " + juce::String (proc.viz.bpm.load(), 1) + " BPM (" + juce::String (rate, 2) + " Hz)"
            : juce::String (rate, 2) + " Hz";
    g.drawText (juce::String (second ? "LFO 2  " : "LFO  ") + rateText + dot + shapeName, line1, juce::Justification::left);

    if (useA)
    {
        g.setColour (Theme::lfo);
        g.drawText ((second ? "M " : "A ") + arrow + describeMod (t1, a1, vNow, uNow, cutoff, res, pos1, pos2, P ("pos3"), noiseLvl),
                    second ? line2 : line1, juce::Justification::right);
    }
    if (useB)
    {
        g.setColour (Theme::lfo2);
        g.drawText ("B " + arrow + describeMod (t2, a2, vNow, uNow, cutoff, res, pos1, pos2, P ("pos3"), noiseLvl), line2, juce::Justification::right);
    }
    if (! useA && ! useB)
    {
        g.setColour (Theme::dim);
        g.drawText (Lang::t (second ? "not used in the matrix" : "no routing set"), second ? line2 : line1, juce::Justification::right);
    }
}

//==============================================================================
// Combined output view
void MixView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);

    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const int   maxWave = Builtin::firstIndex + Builtin::count - 1;
    const int   w1Raw = juce::jlimit (0, maxWave, (int) P ("wave")), w2Raw = juce::jlimit (0, maxWave, (int) P ("wave2"));
    const int   w1 = Builtin::effective (w1Raw), w2 = Builtin::effective (w2Raw);
    const bool  live = proc.viz.active.load();
    const float pos1 = live ? proc.viz.pos1.load() : P ("pos1");
    const float pos2 = live ? proc.viz.pos2.load() : P ("pos2");
    const float mix  = P ("mix");
    const float noiseLvl  = P ("noiseLevel");
    const int   noiseType = (int) P ("noiseType");
    const double off1 = (double) P ("phase1"), off2 = (double) P ("phase2");
    const double ratio = std::pow (2.0, (double) P ("octave2") + (double) P ("detune") / 1200.0);
    const auto l1 = proc.getSource (0);
    const auto l2 = proc.getSource (1);
    const auto l3 = proc.getSource (2);
    const int  w3Raw = juce::jlimit (0, maxWave, (int) P ("wave3"));
    const int  w3 = Builtin::effective (w3Raw);
    const OscSource* s3 = w3Raw >= Builtin::firstIndex ? Builtin::get (w3Raw) : l3.get();
    const float pos3 = live ? proc.viz.pos3.load() : P ("pos3");
    const float lvl3 = P ("level3");
    const double off3 = (double) P ("phase3");
    const double ratio3 = std::pow (2.0, (double) P ("octave3") + (double) P ("detune3") / 1200.0);
    const OscSource* s1 = w1Raw >= Builtin::firstIndex ? Builtin::get (w1Raw) : l1.get();
    const OscSource* s2 = w2Raw >= Builtin::firstIndex ? Builtin::get (w2Raw) : l2.get();

    auto area = b.reduced (12.0f, 0.0f);
    area.removeFromTop (28.0f);
    area.removeFromBottom (10.0f);
    const float cy   = area.getCentreY();
    const float ampH = area.getHeight() * 0.5f * 0.9f;
    auto Y = [&] (float v) { return juce::jlimit (area.getY(), area.getBottom(), cy - v * ampH); };

    g.setColour (Theme::grid);
    g.drawHorizontalLine ((int) cy, area.getX(), area.getRight());
    for (int i = 0; i <= 6; ++i)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 6.0f), area.getY(), area.getBottom());

    // value of one oscillator at display position t (0..1) with cycle phase ph
    auto valueAt = [] (int wave, const OscSource* src, float ph, float pos, float t) -> float
    {
        if (wave < 4)
            return Osc::sample (wave, ph, 0.01f);
        if (src == nullptr)
            return 0.0f;
        if (wave == 4)
            return src->numFrames > 0 ? Osc::wavetableSample (*src, ph, pos) : 0.0f;
        if ((int) src->overview.size() != Osc::overviewSize)
            return 0.0f;
        const float fi = t * (float) (Osc::overviewSize - 1);
        const int i0 = (int) fi;
        const int i1 = juce::jmin (i0 + 1, Osc::overviewSize - 1);
        return src->overview[(size_t) i0] + (fi - (float) i0) * (src->overview[(size_t) i1] - src->overview[(size_t) i0]);
    };

    constexpr double cycles = 3.0;
    const double scroll = nowSeconds() * 0.2;       // slow drift so the picture feels alive
    const int n = juce::jmax (2, (int) area.getWidth());

    // display noise: white, or smoothed to look like pink / brown (unit variance after smoothing)
    juce::Random rng ((juce::int64) (nowSeconds() * 30.0));
    const float a    = noiseType == 1 ? 0.6f : (noiseType == 2 ? 0.9f : 0.0f);
    const float norm = std::sqrt ((1.0f + a) / (1.0f - a)) * 0.6f;
    float nf = 0.0f;

    juce::Path p1, p2, p3, ps, pn;
    for (int i = 0; i < n; ++i)
    {
        const double t    = (double) i / (double) (n - 1);
        const double base = t * cycles + scroll;
        const float  ph1  = (float) std::fmod (base + off1, 1.0);
        const float  ph2  = (float) std::fmod (base * ratio + off2, 1.0);
        const float  o1   = valueAt (w1, s1, ph1, pos1, (float) t);
        const float  o2   = valueAt (w2, s2, ph2, pos2, (float) t);
        const float  ph3  = (float) std::fmod (base * ratio3 + off3, 1.0);
        const float  o3   = lvl3 > 0.0f ? lvl3 * valueAt (w3, s3, ph3, pos3, (float) t) : 0.0f;
        const float  mixed = (1.0f - mix) * o1 + mix * o2 + o3;
        const float  x    = area.getX() + (float) t * area.getWidth();

        nf = a * nf + (1.0f - a) * (rng.nextFloat() * 2.0f - 1.0f);

        auto add = [&] (juce::Path& p, float v) { if (i == 0) p.startNewSubPath (x, Y (v)); else p.lineTo (x, Y (v)); };
        add (p1, o1);
        add (p2, o2);
        add (p3, o3);
        add (ps, mixed);
        add (pn, mixed + nf * norm * noiseLvl);
    }

    if (noiseLvl > 0.001f)
    {
        g.setColour (Theme::noise.withAlpha (0.75f));
        g.strokePath (pn, juce::PathStrokeType (1.0f));
    }
    g.setColour (Theme::osc1.withAlpha (0.45f));
    g.strokePath (p1, juce::PathStrokeType (1.2f));
    g.setColour (Theme::osc2.withAlpha (0.45f));
    g.strokePath (p2, juce::PathStrokeType (1.2f));
    if (lvl3 > 0.0f)
    {
        g.setColour (Theme::osc3.withAlpha (0.45f));
        g.strokePath (p3, juce::PathStrokeType (1.2f));
    }
    g.setColour (juce::Colours::white);
    g.strokePath (ps, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // header + legend
    auto head = getLocalBounds().reduced (12, 0).withTrimmedTop (8).removeFromTop (16);
    g.setFont (font (11.0f, true));
    g.setColour (Theme::dim);
    g.drawText (Lang::t ("OUTPUT MIX"), head, juce::Justification::left);
    auto legend = head.removeFromRight (218);
    g.setColour (Theme::osc1);          g.drawText (Lang::t ("OSC 1"), legend.removeFromLeft (42), juce::Justification::left);
    g.setColour (Theme::osc2);          g.drawText (Lang::t ("OSC 2"), legend.removeFromLeft (42), juce::Justification::left);
    g.setColour (Theme::osc3);          g.drawText (Lang::t ("OSC 3"), legend.removeFromLeft (42), juce::Justification::left);
    g.setColour (juce::Colours::white); g.drawText (Lang::t ("MIX"),   legend.removeFromLeft (34), juce::Justification::left);
    g.setColour (Theme::noise);         g.drawText (Lang::t ("NOISE"), legend,                      juce::Justification::left);
}

//==============================================================================
// Filter response view
void FilterView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);

    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float fc = P ("cutoff");
    const float q  = P ("resonance");
    const int   fType  = juce::jlimit (0, 4, (int) P ("fType"));
    const int   f2Type = juce::jlimit (0, 4, (int) P ("f2Type"));
    const float f2c = P ("f2Cutoff"), f2q = P ("f2Res");

    auto area = b.reduced (12.0f, 0.0f);
    area.removeFromTop (28.0f);
    area.removeFromBottom (14.0f);

    auto X  = [&] (float f)  { return area.getX() + std::log10 (f / 20.0f) / 3.0f * area.getWidth(); };
    auto Yd = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 30.0f) / 50.0f) * area.getHeight(); };

    g.setFont (font (9.0f));
    const struct { float f; const char* txt; } marks[] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
    for (auto& m : marks)
    {
        g.setColour (Theme::grid);
        g.drawVerticalLine ((int) X (m.f), area.getY(), area.getBottom());
        g.setColour (Theme::dim);
        g.drawText (m.txt, juce::Rectangle<float> (X (m.f) - 14.0f, area.getBottom() + 1.0f, 28.0f, 13.0f),
                    juce::Justification::centred);
    }
    g.setColour (Theme::grid);
    g.drawHorizontalLine ((int) Yd (0.0f), area.getX(), area.getRight());      // 0 dB

    const int n = juce::jmax (2, (int) area.getWidth());
    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float f = 20.0f * std::pow (1000.0f, t);
        float mag = fType == 1 ? FilterMath::magnitude (0, f, fc, q) * FilterMath::magnitude (0, f, fc, 0.7071f)
                               : FilterMath::magnitude (FilterMath::mode1 (fType), f, fc, q);
        if (f2Type > 0)
            mag *= FilterMath::magnitude (FilterMath::mode2 (f2Type), f, f2c, f2q);
        const float db  = 20.0f * std::log10 (juce::jmax (mag, 1.0e-5f));
        const float px  = area.getX() + t * area.getWidth();
        if (i == 0) p.startNewSubPath (px, Yd (db)); else p.lineTo (px, Yd (db));
    }

    juce::Path fill (p);
    fill.lineTo (area.getRight(), area.getBottom());
    fill.lineTo (area.getX(), area.getBottom());
    fill.closeSubPath();
    g.setColour (Theme::filter.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (Theme::filter);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // cutoff marker
    const float cx = juce::jlimit (area.getX(), area.getRight(), X (fc));
    g.setColour (Theme::filter.withAlpha (0.5f));
    g.drawVerticalLine ((int) cx, area.getY(), area.getBottom());
    const float cyDot = Yd (fType == 0 || fType == 1 ? 20.0f * std::log10 (q) : 0.0f);
    if (f2Type > 0)
    {
        const float c2x = juce::jlimit (area.getX(), area.getRight(), X (f2c));
        g.setColour (Theme::filter.withAlpha (0.35f));
        g.drawVerticalLine ((int) c2x, area.getY(), area.getBottom());
    }
    g.setColour (juce::Colours::white);
    g.fillEllipse (cx - 4.0f, cyDot - 4.0f, 8.0f, 8.0f);

    auto head = getLocalBounds().reduced (12, 0).withTrimmedTop (8).removeFromTop (16);
    g.setFont (font (11.0f, true));
    g.setColour (Theme::dim);
    static const char* const typeNames[] = { "LOW-PASS 12", "LOW-PASS 24", "HIGH-PASS", "BAND-PASS", "NOTCH" };
    g.drawText (Lang::t (typeNames[fType]) + (f2Type > 0 ? "  +  " + Lang::t ("FILTER 2") : juce::String()), head, juce::Justification::left);
    g.setColour (Theme::filter);
    g.drawText (fc >= 1000.0f ? juce::String (fc / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (fc)) + " Hz",
                head, juce::Justification::right);
}

//==============================================================================
// Envelope scope
void EnvScope::paint (juce::Graphics& g)
{
    const auto accent = kind == Amp ? Theme::env : kind == Mod ? Theme::mod : Theme::lfo2;
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);

    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float a = P (kind == Amp ? "attack"  : kind == Mod ? "mAttack"  : "e2Attack");
    const float d = P (kind == Amp ? "decay"   : kind == Mod ? "mDecay"   : "e2Decay");
    const float s = P (kind == Amp ? "sustain" : kind == Mod ? "mSustain" : "e2Sustain");
    const float r = P (kind == Amp ? "release" : kind == Mod ? "mRelease" : "e2Release");

    auto area = b.reduced (14.0f, 0.0f);
    area.removeFromTop (26.0f);
    area.removeFromBottom (16.0f);

    // The time axis is compressed (square root) so very short stages stay visible.
    const float wa = std::sqrt (a), wd = std::sqrt (d), ws = 0.6f, wr = std::sqrt (r);
    const float scale = area.getWidth() / (wa + wd + ws + wr);
    const float x0 = area.getX();
    const float x1 = x0 + wa * scale;
    const float x2 = x1 + wd * scale;
    const float x3 = x2 + ws * scale;
    const float x4 = area.getRight();
    auto Y = [&] (float level) { return area.getBottom() - level * area.getHeight(); };

    // stage dividers + letters
    const float dashes[] = { 3.0f, 3.0f };
    g.setColour (Theme::grid);
    for (float x : { x1, x2, x3 })
        g.drawDashedLine (juce::Line<float> (x, area.getY(), x, area.getBottom()), dashes, 2, 1.0f);
    g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());

    g.setFont (font (10.0f, true));
    g.setColour (Theme::dim);
    const float xs[] = { x0, x1, x2, x3, x4 };
    const char* letters[] = { "A", "D", "S", "R" };
    for (int i = 0; i < 4; ++i)
        g.drawText (letters[i], juce::Rectangle<float> (xs[i], area.getBottom() + 2.0f, xs[i + 1] - xs[i], 12.0f),
                    juce::Justification::centred);

    // the ADSR shape
    juce::Path p;
    p.startNewSubPath (x0, Y (0.0f));
    p.lineTo (x1, Y (1.0f));
    p.lineTo (x2, Y (s));
    p.lineTo (x3, Y (s));
    p.lineTo (x4, Y (0.0f));

    juce::Path fill (p);
    fill.closeSubPath();
    g.setColour (accent.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (accent);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

    // live dot while a note is playing
    const bool live  = proc.viz.active.load();
    const int  stage = kind == Amp ? proc.viz.ampStage.load() : kind == Mod ? proc.viz.modStage.load() : proc.viz.e2Stage.load();
    const float lvl  = kind == Amp ? proc.viz.ampLevel.load() : kind == Mod ? proc.viz.modLevel.load() : proc.viz.e2Level.load();
    const float prog = kind == Amp ? proc.viz.ampProgress.load() : kind == Mod ? proc.viz.modProgress.load()
                                                                               : proc.viz.e2Progress.load();

    if (live && stage != 0)
    {
        float x = x0;
        switch (stage)
        {
            case 1: x = x0 + prog * (x1 - x0); break;
            case 2: x = x1 + prog * (x2 - x1); break;
            case 3: x = x2 + prog * (x3 - x2); break;
            default: x = x3 + prog * (x4 - x3); break;
        }
        const float y = Y (lvl);
        g.setColour (accent.withAlpha (0.35f));
        g.fillEllipse (x - 8.0f, y - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f);
    }

    // header: times on the left, routing on the right (mod envelope)
    auto top   = getLocalBounds().reduced (12, 0);
    auto line1 = top.withY (8).withHeight (14);

    g.setFont (font (11.5f, true));
    g.setColour (Theme::dim);
    g.drawText ("A " + fmtTime (a) + "   D " + fmtTime (d) + "   S " + juce::String (juce::roundToInt (s * 100.0f))
                    + " %   R " + fmtTime (r), line1, juce::Justification::left);

    if (kind != Amp)
    {
        int   mt = 0;
        float ma = 0.0f;
        if (kind == Mod)
        {
            mt = (int) P ("mTarget");
            ma = P ("mAmt");
        }
        else
        {
            // Env 2 is routed only through the matrix (source 4): show the first slot that uses it
            for (int n = 1; n <= 6; ++n)
            {
                const juce::String base = "mx" + juce::String (n);
                const int   dst = (int) P ((base + "Dst").toRawUTF8());
                const float amt = P ((base + "Amt").toRawUTF8());
                if ((int) P ((base + "Src").toRawUTF8()) == 4 && dst != 0 && amt != 0.0f)
                {
                    mt = dst;
                    ma = amt;
                    break;
                }
            }
        }
        const juce::String arrow = juce::String::fromUTF8 ("\xe2\x86\x92 ");

        if (mt == 0 || ma == 0.0f)
        {
            g.setColour (Theme::dim);
            g.drawText (Lang::t ("no routing set"), line1, juce::Justification::right);
        }
        else
        {
            g.setColour (accent);
            if (live && stage != 0)
                g.drawText (arrow + describeMod (mt, ma, lvl, lvl, P ("cutoff"), P ("resonance"), P ("pos1"), P ("pos2"), P ("pos3"), P ("noiseLevel")),
                            line1, juce::Justification::right);
            else
                g.drawText (arrow + Lang::t (targetNames[mt]) + "  " + (ma > 0.0f ? "+" : "")
                                + juce::String (juce::roundToInt (ma * 100.0f)) + " %",
                            line1, juce::Justification::right);
        }
    }
}

//==============================================================================
// Effect graphs
void FxView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);
    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    auto area = b.reduced (12.0f, 10.0f);

    if (kind == Kind::Distortion)
    {
        const int   type  = juce::jlimit (0, 2, (int) P ("dsType"));
        const float drive = P ("dsDrive"), mixv = P ("dsMix");
        const float gn    = Fx::driveGain (drive) * Fx::preGain;
        const float side  = juce::jmin (area.getWidth(), area.getHeight());
        auto sq = area.withSizeKeepingCentre (side, side);

        g.setColour (Theme::grid);
        g.drawRect (sq, 1.0f);
        g.drawHorizontalLine ((int) sq.getCentreY(), sq.getX(), sq.getRight());
        g.drawVerticalLine ((int) sq.getCentreX(), sq.getY(), sq.getBottom());

        // dry diagonal for reference
        g.setColour (Theme::dim.withAlpha (0.5f));
        g.drawLine (sq.getX(), sq.getBottom(), sq.getRight(), sq.getY(), 1.0f);

        juce::Path curve;
        for (int i = 0; i <= 120; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 120.0f;
            const float y = x * (1.0f - mixv) + Fx::shape (type, x * gn) * Fx::wetScale * mixv * 2.5f;   // x2.5: shown at full scale
            const float px = sq.getX() + (x * 0.5f + 0.5f) * sq.getWidth();
            const float py = sq.getBottom() - (juce::jlimit (-1.0f, 1.0f, y) * 0.5f + 0.5f) * sq.getHeight();
            if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
        }
        g.setColour (Theme::osc2);
        g.strokePath (curve, juce::PathStrokeType (2.2f));
    }
    else if (kind == Kind::Delay)
    {
        const int   idx = (int) P ("dlSync");
        const float bpm = proc.viz.bpm.load();
        const float ms  = idx > 0 ? Sync::beats (idx) * 60000.0f / juce::jmax (20.0f, bpm) : P ("dlTime");
        const float fb  = P ("dlFeedback"), mixv = P ("dlMix");
        const float dt  = juce::jmax (1.0f, ms);
        const float span = juce::jmax (1200.0f, dt * 6.5f);

        g.setColour (Theme::grid);
        g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());

        // input hit at t = 0
        g.setColour (Theme::text);
        g.fillRect (area.getX(), area.getY(), 3.0f, area.getHeight());

        // taps alternate left/right (ping-pong); every second tap is one more trip through the feedback
        for (int n = 1; n < 40; ++n)
        {
            const float t = dt * (float) n;
            if (t > span) break;
            const float amp = std::pow (fb, (float) ((n - 1) / 2)) * (0.15f + 0.85f * mixv);
            const float x = area.getX() + t / span * area.getWidth();
            const float h = amp * area.getHeight();
            g.setColour ((n % 2 ? Theme::osc1 : Theme::osc2).withAlpha (0.9f));
            g.fillRect (x - 1.5f, area.getBottom() - h, 3.0f, h);
        }

        g.setColour (Theme::dim);
        g.setFont (font (11.0f));
        g.drawText (juce::String (juce::roundToInt (dt)) + " ms", area.toNearestInt(), juce::Justification::topRight);
    }
    else if (kind == Kind::Chorus)
    {
        g.setColour (Theme::dim);
        g.setFont (font (11.0f));
        g.drawText (Lang::t ("L / R delay modulation"), area.toNearestInt(), juce::Justification::topRight);
        area.removeFromTop (18.0f);              // the curves stay below the words
        const float rate = P ("chRate"), depth = P ("chDepth"), mixv = P ("chMix");
        const auto t = (double) juce::Time::getMillisecondCounterHiRes() * 0.001;
        g.setColour (Theme::grid);
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

        juce::Path a, c;
        const int n = juce::jmax (2, (int) area.getWidth());
        for (int i = 0; i < n; ++i)
        {
            const float x = (float) i / (float) (n - 1);
            const float ph = x * 2.0f * rate * 0.8f + (float) (t * rate);
            const float ya = area.getCentreY() - 0.9f * std::sin (juce::MathConstants<float>::twoPi * ph) * depth * area.getHeight() * 0.45f;
            const float yb = area.getCentreY() - 0.9f * std::sin (juce::MathConstants<float>::twoPi * (ph + 0.25f)) * depth * area.getHeight() * 0.45f;
            if (i == 0) { a.startNewSubPath (area.getX(), ya); c.startNewSubPath (area.getX(), yb); }
            else        { a.lineTo (area.getX() + x * area.getWidth(), ya); c.lineTo (area.getX() + x * area.getWidth(), yb); }
        }
        g.setColour (Theme::osc1.withAlpha (0.4f + 0.6f * mixv));
        g.strokePath (a, juce::PathStrokeType (2.0f));
        g.setColour (Theme::osc2.withAlpha (0.4f + 0.6f * mixv));
        g.strokePath (c, juce::PathStrokeType (2.0f));
    }
    else if (kind == Kind::Phaser)
    {
        g.setColour (Theme::dim);
        g.setFont (font (11.0f));
        g.drawText (Lang::t ("notches sweep between the faint curves"), area.toNearestInt(), juce::Justification::topRight);
        area.removeFromTop (18.0f);              // the curves stay below the words
        const float depth = P ("phDepth"), mixv = P ("phMix"), fbk = P ("phFeedback");
        const float sr = 44100.0f;
        auto X  = [&] (float f)  { return area.getX() + std::log10 (f / 20.0f) / 3.0f * area.getWidth(); };
        auto Yd = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 30.0f) / 36.0f) * area.getHeight(); };

        g.setColour (Theme::grid);
        g.drawHorizontalLine ((int) Yd (0.0f), area.getX(), area.getRight());

        const float sweep[3] = { 0.0f, 0.5f, 1.0f };
        for (int k = 0; k < 3; ++k)
        {
            const float centre = PhaserFx::centreHz (sweep[k], depth);
            const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (centre, 0.45f * sr) / sr);
            const float a = (t - 1.0f) / (t + 1.0f);

            juce::Path p;
            const int n = juce::jmax (2, (int) area.getWidth());
            for (int i = 0; i < n; ++i)
            {
                const float f = 20.0f * std::pow (1000.0f, (float) i / (float) (n - 1));
                const float w = juce::MathConstants<float>::twoPi * f / sr;
                const std::complex<float> z1 = std::polar (1.0f, -w);
                const std::complex<float> ap = (a + z1) / (1.0f + a * z1);
                std::complex<float> all = ap * ap;
                all = all * all;
                all = all / (1.0f - fbk * 0.5f * all);                              // rough feedback colouring
                const std::complex<float> h = (1.0f - 0.5f * mixv) + 0.5f * mixv * all;
                const float db = 20.0f * std::log10 (juce::jmax (std::abs (h), 1.0e-4f));
                if (i == 0) p.startNewSubPath (area.getX(), Yd (db)); else p.lineTo (area.getX() + (float) i / (float) (n - 1) * area.getWidth(), Yd (db));
            }
            g.setColour (Theme::lfo.withAlpha (k == 1 ? 1.0f : 0.35f));
            g.strokePath (p, juce::PathStrokeType (k == 1 ? 2.2f : 1.2f));
        }
        (void) X;
    }
    else if (kind == Kind::Eq)
    {
        const float sr = 44100.0f;
        const float lo = P ("eqLow"), mi = P ("eqMid"), mf = P ("eqMidFreq"), hi = P ("eqHigh");
        auto Yd = [&] (float db) { return area.getCentreY() - juce::jlimit (-1.0f, 1.0f, db / 15.0f) * area.getHeight() * 0.5f; };

        g.setColour (Theme::grid);
        for (float db : { -12.0f, 0.0f, 12.0f })
            g.drawHorizontalLine ((int) Yd (db), area.getX(), area.getRight());
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.drawVerticalLine ((int) (area.getX() + std::log10 (f / 20.0f) / 3.0f * area.getWidth()), area.getY(), area.getBottom());

        const auto cl = EqFx::makeLow (sr, lo);
        const auto cm = EqFx::makeMid (sr, mf, mi);
        const auto ch = EqFx::makeHigh (sr, hi);

        juce::Path p;
        const int n = juce::jmax (2, (int) area.getWidth());
        for (int i = 0; i < n; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / (float) (n - 1));
            const double m = cl->getMagnitudeForFrequency (f, sr) * cm->getMagnitudeForFrequency (f, sr)
                           * ch->getMagnitudeForFrequency (f, sr);
            const float db = 20.0f * std::log10 (juce::jmax ((float) m, 1.0e-4f));
            const float x = area.getX() + (float) i / (float) (n - 1) * area.getWidth();
            if (i == 0) p.startNewSubPath (x, Yd (db)); else p.lineTo (x, Yd (db));
        }
        juce::Path fill (p);
        fill.lineTo (area.getRight(), Yd (0.0f));
        fill.lineTo (area.getX(), Yd (0.0f));
        fill.closeSubPath();
        g.setColour (Theme::filter.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (Theme::filter);
        g.strokePath (p, juce::PathStrokeType (2.2f));
    }
    else
    {
        const float size = P ("rvSize"), damp = P ("rvDamp"), mixv = P ("rvMix");
        const float tau = 0.25f + 2.2f * size * (1.0f - 0.55f * damp);        // illustrative decay time
        g.setColour (Theme::grid);
        g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());

        juce::Path env;
        env.startNewSubPath (area.getX(), area.getBottom());
        const int bars = 70;
        for (int i = 0; i < bars; ++i)
        {
            const float t = (float) i / (float) bars;                         // 0..1 of 3 s
            const float e = std::exp (-t * 3.0f / tau) * (0.2f + 0.8f * mixv);
            const float jitter = 0.55f + 0.45f * std::sin ((float) i * 12.9898f) * std::sin ((float) i * 4.1414f);
            const float x = area.getX() + t * area.getWidth();
            g.setColour (Theme::lfo.withAlpha (0.55f));
            g.fillRect (x, area.getBottom() - e * jitter * area.getHeight(), 2.0f, e * jitter * area.getHeight());
            env.lineTo (x, area.getBottom() - e * area.getHeight());
        }
        g.setColour (Theme::lfo);
        g.strokePath (env, juce::PathStrokeType (2.0f));
        g.setColour (Theme::dim);
        g.setFont (font (11.0f));
        g.drawText (Lang::f ("tail ~ %1 s", { juce::String (tau, 1) }), area.toNearestInt(), juce::Justification::topRight);
    }
}

//==============================================================================
// Wheels
WheelComp::WheelComp (std::atomic<float>& v, bool bi, const juce::String& n, juce::Colour c)
    : value (v), bipolar (bi), name (n), accent (c)
{
    startTimerHz (30);
}

juce::Rectangle<float> WheelComp::track() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom (24.0f);
    return b.reduced (6.0f, 4.0f);
}

void WheelComp::setFromMouse (const juce::MouseEvent& e)
{
    auto t = track();
    const float u = juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - t.getY()) / t.getHeight());
    value.store (bipolar ? u * 2.0f - 1.0f : u);
}

void WheelComp::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    if (bipolar)
        value.store (0.0f);               // pitch wheel springs back
}

void WheelComp::paint (juce::Graphics& g)
{
    auto t = track();
    g.setColour (Theme::scope);
    g.fillRoundedRectangle (t, 6.0f);
    g.setColour (Theme::grid);
    g.drawRoundedRectangle (t, 6.0f, 1.0f);

    const float v = value.load();
    const float u = bipolar ? v * 0.5f + 0.5f : v;
    const float y = t.getBottom() - u * t.getHeight();

    if (bipolar)
        g.drawHorizontalLine ((int) t.getCentreY(), t.getX() + 3.0f, t.getRight() - 3.0f);

    // fill from rest position to the thumb
    const float y0 = bipolar ? t.getCentreY() : t.getBottom();
    g.setColour (accent.withAlpha (0.35f));
    g.fillRect (t.getX() + 3.0f, juce::jmin (y, y0), t.getWidth() - 6.0f, std::abs (y - y0));

    auto thumb = juce::Rectangle<float> (t.getX() + 2.0f, y - 7.0f, t.getWidth() - 4.0f, 14.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine ((int) y, thumb.getX() + 4.0f, thumb.getRight() - 4.0f);

    g.setColour (Theme::dim);
    g.setFont (font (11.0f, true));
    g.drawText (Lang::t (Lang::korean() && name == "MOD" ? juce::String ("WHEEL") : name), getLocalBounds().removeFromBottom (18), juce::Justification::centred);
}

//==============================================================================
// Controls
KnobComp::KnobComp (juce::AudioProcessorValueTreeState& apvts, const juce::String& id,
                    const juce::String& name, juce::Colour accent)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
      attachment (apvts, id, slider)
{
    setComponentID (id);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);

    const auto english = slider.textFromValueFunction;          // set by the attachment
    if (english != nullptr)
        slider.textFromValueFunction = [english] (double v) { return Lang::t (english (v)); };
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 21);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (12.0f, true));
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setColour (juce::Label::textColourId, Theme::dim);
}

void KnobComp::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (20));
    slider.setBounds (b);
}

ChoiceComp::ChoiceComp (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& name)
{
    setComponentID (id);
    addAndMakeVisible (label);
    addAndMakeVisible (box);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        box.addItemList (choice->choices, 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, box);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (12.0f, true));
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setColour (juce::Label::textColourId, Theme::dim);
}

void ChoiceComp::resized()
{
    auto b = getLocalBounds().reduced (4, 0);
    auto block = b.withSizeKeepingCentre (b.getWidth(), 46);
    label.setBounds (block.removeFromTop (18));
    box.setBounds (block.removeFromTop (26));
}

//==============================================================================
// Source selector (oscillator source or LFO shape)
SourceComp::SourceComp (ModSynthAudioProcessor& p, Kind k, int oscIndex,
                        const juce::String& waveIdToUse, const juce::String& titleText)
    : proc (p), kind (k), index (oscIndex), waveId (waveIdToUse)
{
    setComponentID (waveId);
    addAndMakeVisible (title);
    addAndMakeVisible (box);
    addAndMakeVisible (loadButton);
    addAndMakeVisible (fileLabel);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (waveId)))
        box.addItemList (choice->choices, 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, waveId, box);

    title.setText (titleText, juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    title.setFont (font (12.0f, true));
    title.setColour (juce::Label::textColourId, Theme::dim);

    fileLabel.setJustificationType (juce::Justification::centred);
    fileLabel.setFont (font (11.0f));
    fileLabel.setMinimumHorizontalScale (1.0f);
    fileLabel.setBorderSize (juce::BorderSize<int> (0));
    fileLabel.setColour (juce::Label::textColourId, Theme::dim);
    Lang::dynamic (fileLabel);
    fileLabel.setText (Lang::t ("or drop a file"), juce::dontSendNotification);
    shownName = Lang::t ("or drop a file");

    loadButton.onClick = [this] { chooseFile(); };
    startTimerHz (4);
}

void SourceComp::resized()
{
    auto b = getLocalBounds().reduced (6, 0);
    auto block = b.withSizeKeepingCentre (b.getWidth(), 98);
    title.setBounds (block.removeFromTop (18));
    box.setBounds (block.removeFromTop (26));
    block.removeFromTop (4);
    loadButton.setBounds (block.removeFromTop (24));
    block.removeFromTop (2);
    fileLabel.setBounds (block);
}

void SourceComp::paint (juce::Graphics& g)
{
    if (dragging)
    {
        g.setColour (Theme::lfo.withAlpha (0.25f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 6.0f);
        g.setColour (Theme::lfo);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 6.0f, 1.5f);
    }
}

void SourceComp::timerCallback()
{
    // keeps the file name in sync when a preset / DAW project loads a different file
    juce::String name;
    if (kind == Kind::Oscillator)
    {
        if ((int) proc.apvts.getRawParameterValue (waveId)->load() >= Builtin::firstIndex)
            name = Lang::t ("built-in wavetable");
        else if (auto s = proc.getSource (index))
            name = s->name;
    }
    else if (auto l = proc.getLfo())
    {
        name = l->name;
    }

    if (name.isEmpty())
        name = Lang::t ("or drop a file");
    if (name != shownName)
    {
        shownName = name;
        fileLabel.setText (name, juce::dontSendNotification);
    }
}

bool SourceComp::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (audioExtensions))
            return true;
    return false;
}

void SourceComp::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    repaint();
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (audioExtensions))
        {
            loadFile (juce::File (f));
            break;
        }
}

void SourceComp::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> (Lang::t ("Load audio file"), juce::File(),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<SourceComp> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (safe != nullptr && f.existsAsFile())
                                  safe->loadFile (f);
                          });
}

void SourceComp::loadFile (const juce::File& f)
{
    const bool ok = (kind == Kind::Oscillator) ? proc.loadSource (index, f) : proc.loadLfo (f);

    if (! ok)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, Lang::t ("Couldn't load file"),
                                                Lang::t ("Unsupported, silent or empty audio file:") + "\n" + f.getFileName());
        return;
    }

    // oscillators: switch to the wavetable view of the new file; LFO: switch to the Custom shape
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (waveId)))
    {
        if (kind == Kind::Oscillator && (choice->getIndex() < 4 || choice->getIndex() >= Builtin::firstIndex))
            *choice = 4;
        else if (kind == Kind::LfoShape)
            *choice = 6;
    }

    timerCallback();
}

//==============================================================================
// Toggle
ToggleComp::ToggleComp (juce::AudioProcessorValueTreeState& apvts, const juce::String& id,
                        const juce::String& text, juce::Colour accent)
    : attachment (apvts, id, button)
{
    setComponentID (id);
    button.setButtonText (text);
    button.setClickingTogglesState (true);
    button.setColour (juce::TextButton::buttonOnColourId, accent.darker (0.35f));
    button.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible (button);
}

void ToggleComp::resized()
{
    button.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth() - 8, 104), 30));
}

//==============================================================================
// Modulation matrix
MatrixPanel::MatrixPanel (juce::AudioProcessorValueTreeState& apvts)
{
    for (int i = 1; i <= 6; ++i)
    {
        const auto n = juce::String (i);
        auto r = std::make_unique<Row>();

        auto fill = [&apvts] (juce::ComboBox& box, const juce::String& id)
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
                box.addItemList (c->choices, 1);
        };
        fill (r->src, "mx" + n + "Src");
        fill (r->dst, "mx" + n + "Dst");

        r->aSrc = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "mx" + n + "Src", r->src);
        r->aDst = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "mx" + n + "Dst", r->dst);
        r->aAmt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "mx" + n + "Amt", r->amount);

        r->amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
        r->amount.setColour (juce::Slider::trackColourId, Theme::mod);
        r->amount.setColour (juce::Slider::thumbColourId, Theme::text);

        r->src.setComponentID ("mx" + n + "Src");
        r->dst.setComponentID ("mx" + n + "Dst");
        r->amount.setComponentID ("mx" + n + "Amt");
        addAndMakeVisible (r->src);
        addAndMakeVisible (r->dst);
        addAndMakeVisible (r->amount);
        rows.push_back (std::move (r));
    }
}

void MatrixPanel::paint (juce::Graphics& g)
{
    g.setColour (Theme::dim);
    g.setFont (font (11.0f, true));
    auto b = getLocalBounds().removeFromTop (16);
    const int w = getWidth();
    g.drawText (Lang::t ("SOURCE"), juce::Rectangle<int> (4, b.getY(), w * 28 / 100, 16), juce::Justification::left);
    g.drawText (Lang::t ("TARGET"), juce::Rectangle<int> (w * 28 / 100 + 4, b.getY(), w * 34 / 100, 16), juce::Justification::left);
    g.drawText (Lang::t ("AMOUNT"), juce::Rectangle<int> (w * 62 / 100 + 4, b.getY(), w * 38 / 100, 16), juce::Justification::left);
}

void MatrixPanel::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (18);
    const int rowH = b.getHeight() / (int) rows.size();
    for (auto& r : rows)
    {
        auto row = b.removeFromTop (rowH).reduced (0, 3);
        const int w = row.getWidth();
        r->src.setBounds (row.removeFromLeft (w * 28 / 100).reduced (2, 0));
        r->dst.setBounds (row.removeFromLeft (w * 34 / 100).reduced (2, 0));
        r->amount.setBounds (row.reduced (2, 0));
    }
}

//==============================================================================
// Sequencer view
SeqView::SeqView (ModSynthAudioProcessor& p) : proc (p)
{
    startTimerHz (30);
}

juce::Rectangle<float> SeqView::barArea() const
{
    auto b = getLocalBounds().toFloat().reduced (12.0f, 10.0f);
    b.removeFromBottom (26.0f);
    return b;
}

juce::Rectangle<int> SeqView::stepBounds (int step, bool dot) const
{
    const auto a = barArea();
    const float w = a.getWidth() / 16.0f;
    const auto column = juce::Rectangle<float> (a.getX() + (float) step * w, a.getY(), w, a.getHeight());
    return (dot ? column.withY (a.getBottom() + 2.0f).withHeight (28.0f) : column).toNearestInt();
}

int SeqView::stepAt (float x) const
{
    const auto a = barArea();
    return juce::jlimit (0, 15, (int) std::floor ((x - a.getX()) / a.getWidth() * 16.0f));
}

void SeqView::setPitchFromY (int step, float y)
{
    const auto a = barArea();
    const float st = (a.getCentreY() - y) / (a.getHeight() * 0.5f) * 24.0f;
    if (auto* prm = proc.apvts.getParameter ("seqPitch" + juce::String (step + 1)))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) juce::jlimit (-24, 24, juce::roundToInt (st))));
        prm->endChangeGesture();
    }
}

void SeqView::mouseDown (const juce::MouseEvent& e)
{
    const auto a = barArea();
    if (e.position.y > a.getBottom())                              // dot row: mute / unmute
    {
        if (auto* prm = proc.apvts.getParameter ("seqOn" + juce::String (stepAt (e.position.x) + 1)))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
        dragStep = -1;
        return;
    }
    dragStep = stepAt (e.position.x);
    setPitchFromY (dragStep, e.position.y);
}

void SeqView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStep < 0)
        return;
    dragStep = stepAt (e.position.x);                              // paint across several steps
    setPitchFromY (dragStep, e.position.y);
}

void SeqView::mouseUp (const juce::MouseEvent&) { dragStep = -1; }

void SeqView::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    auto P = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };

    const auto a = barArea();
    const float colW = a.getWidth() / 16.0f;
    const float zeroY = a.getCentreY();
    auto Y = [&] (float st) { return zeroY - st / 24.0f * a.getHeight() * 0.5f; };

    const int len = juce::jlimit (1, 16, (int) P ("seqLen"));
    const bool seqMode = (int) P ("arpMode") == 6;
    const int cur = proc.arp.currentStep.load();

    g.setFont (font (9.5f));
    for (int st : { -24, -12, 0, 12, 24 })
    {
        g.setColour (st == 0 ? Theme::dim.withAlpha (0.6f) : Theme::grid);
        g.drawHorizontalLine ((int) Y ((float) st), a.getX(), a.getRight());
        g.setColour (Theme::dim);
        g.drawText ((st > 0 ? "+" : "") + juce::String (st), (int) a.getX() - 10, juce::jmax (1, (int) Y ((float) st) - 12), 30, 13, juce::Justification::left);
    }

    for (int i = 0; i < 16; ++i)
    {
        const juce::String n (i + 1);
        const bool on = P ("seqOn" + n) > 0.5f;
        const int pitch = juce::roundToInt (P ("seqPitch" + n));
        const bool inRange = i < len;
        const float x = a.getX() + (float) i * colW;

        const float y = Y ((float) pitch);
        const float top = juce::jmin (y, zeroY - 2.0f), bottom = juce::jmax (y, zeroY + 2.0f);
        auto bar = juce::Rectangle<float> (x + 3.0f, top, colW - 6.0f, bottom - top);

        auto col = on ? (seqMode ? Theme::osc1 : Theme::hint) : Theme::grid;
        if (i == cur && seqMode)
            col = Theme::env;
        g.setColour (col.withAlpha (inRange ? 0.95f : 0.25f));
        g.fillRoundedRectangle (bar, 3.0f);

        g.setColour (Theme::text.withAlpha (inRange ? 0.9f : 0.3f));
        g.setFont (font (10.0f));
        g.drawText (juce::MidiMessage::getMidiNoteName (60 + pitch, true, true, 3), (int) x, (int) a.getBottom() - 14, (int) colW, 12,
                    juce::Justification::centred);

        // step dot
        const float cx = x + colW * 0.5f, cy = a.getBottom() + 16.0f;
        g.setColour ((on ? Theme::osc1 : Theme::grid).withAlpha (inRange ? 1.0f : 0.3f));
        if (on) g.fillEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
        else    g.drawEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f, 1.5f);
    }

    const auto line = getLocalBounds().reduced (12, 3).removeFromTop (16);
    g.setFont (font (11.0f));
    {
        // keeps the +24 line from running through the words
        const auto text = Lang::t (seqMode ? "Playing from the lowest held key.  Drag bars for pitch, click dots to mute."
                                           : "Set Arp mode to Sequencer to play this pattern.  Drag bars for pitch, click dots to mute.");
        g.setColour (Theme::scope);
        g.fillRect (line.withLeft (line.getRight() - juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text)) - 6));
        g.setColour (Theme::dim);
        g.drawText (text, line, juce::Justification::right);
    }
}

//==============================================================================
// Effects chain strip
FxChainBar::FxChainBar (ModSynthAudioProcessor& p) : proc (p)
{
    startTimerHz (10);
}

juce::Rectangle<int> FxChainBar::blockBounds (int fx) const
{
    const auto area = getLocalBounds().toFloat().reduced (10.0f, 4.0f);
    const float bw = (area.getWidth() - 5.0f * 22.0f) / 6.0f;
    const auto order = proc.getFxOrder();
    for (int slot = 0; slot < 6; ++slot)
        if (order[(size_t) slot] == fx)
            return juce::Rectangle<float> (area.getX() + (float) slot * (bw + 22.0f), area.getY(), bw, area.getHeight()).toNearestInt();
    return {};
}

int FxChainBar::slotAt (float x) const
{
    const float w = (float) getWidth() - 20.0f;
    return juce::jlimit (0, 5, (int) std::floor ((x - 10.0f) / (w / 6.0f)));
}

void FxChainBar::mouseDown (const juce::MouseEvent& e)
{
    dragSlot = slotAt (e.position.x);
    startX = dragX = e.position.x;
    moved = false;
}

void FxChainBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSlot < 0)
        return;
    if (std::abs (e.position.x - startX) > 6.0f)
        moved = true;
    dragX = e.position.x;
    repaint();
}

void FxChainBar::mouseUp (const juce::MouseEvent& e)
{
    if (dragSlot < 0)
        return;

    auto order = proc.getFxOrder();
    if (! moved)
    {
        if (auto* prm = proc.apvts.getParameter (FxInfo::onIds[order[(size_t) dragSlot]]))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
    }
    else
    {
        const int target = slotAt (e.position.x);
        std::vector<int> v (order.begin(), order.end());
        const int moving = v[(size_t) dragSlot];
        v.erase (v.begin() + dragSlot);
        v.insert (v.begin() + target, moving);
        std::array<int, 6> o {};
        for (size_t i = 0; i < 6; ++i) o[i] = v[i];
        proc.setFxOrder (o);
    }
    dragSlot = -1;
    repaint();
}

void FxChainBar::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (10.0f, 4.0f);
    const float gap = 22.0f;
    const float bw = (area.getWidth() - 5.0f * gap) / 6.0f;
    const auto order = proc.getFxOrder();
    const juce::String arrow = juce::String::fromUTF8 ("\xe2\x86\x92");

    auto drawBlock = [&] (juce::Rectangle<float> r, int fx, bool lifted)
    {
        const bool on = proc.apvts.getRawParameterValue (FxInfo::onIds[fx])->load() > 0.5f;
        g.setColour (lifted ? Theme::grid : Theme::scope);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? Theme::filter : Theme::grid);
        g.drawRoundedRectangle (r, 6.0f, lifted ? 2.5f : 1.5f);
        g.setColour (on ? Theme::text : Theme::hint);
        g.setFont (font (13.0f, true));
        g.drawText (Lang::t (FxInfo::names[fx]), r, juce::Justification::centred);
        g.setColour (on ? Theme::filter : Theme::grid);
        g.fillEllipse (r.getX() + 8.0f, r.getY() + 8.0f, 7.0f, 7.0f);
    };

    for (int slot = 0; slot < 6; ++slot)
    {
        const float x = area.getX() + (float) slot * (bw + gap);
        if (! (moved && slot == dragSlot))
            drawBlock ({ x, area.getY(), bw, area.getHeight() }, order[(size_t) slot], false);
        if (slot < 5)
        {
            g.setColour (Theme::dim);
            g.setFont (font (14.0f));
            g.drawText (arrow, juce::Rectangle<float> (x + bw, area.getY(), gap, area.getHeight()), juce::Justification::centred);
        }
    }

    if (moved && dragSlot >= 0)
        drawBlock (juce::Rectangle<float> (bw, area.getHeight()).withCentre ({ dragX, area.getCentreY() }),
                   order[(size_t) dragSlot], true);

}

//==============================================================================
// Output analyzer
AnalyzerView::AnalyzerView (ModSynthAudioProcessor& p) : proc (p)
{
    smooth.fill (-100.0f);
    startTimerHz (30);
}

void AnalyzerView::timerCallback()
{
    if (! isShowing())
        return;

    if (! scopeMode)
    {
        proc.copyScope (fftData.data(), fftSize);
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        for (int i = 0; i < fftSize / 2; ++i)
        {
            const float mag = fftData[(size_t) i] / ((float) fftSize * 0.25f);
            const float db = 20.0f * std::log10 (mag + 1.0e-6f);
            smooth[(size_t) i] = juce::jmax (db, smooth[(size_t) i] - 1.5f);
        }
    }
    else
    {
        std::array<float, 2048> tmp {};
        proc.copyScope (tmp.data(), 2048);
        int start = 0;
        for (int i = 0; i < 1024; ++i)
            if (tmp[(size_t) i] <= 0.0f && tmp[(size_t) i + 1] > 0.0f) { start = i; break; }
        for (size_t i = 0; i < wave.size(); ++i)
            wave[i] = tmp[(size_t) start + i];
    }
    repaint();
}

void AnalyzerView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b);
    auto area = b.reduced (12.0f, 0.0f);
    area.removeFromTop (26.0f);
    area.removeFromBottom (16.0f);

    g.setFont (font (11.0f, true));
    g.setColour (Theme::dim);
    g.drawText (Lang::t (scopeMode ? "OUTPUT WAVEFORM" : "OUTPUT SPECTRUM"), getLocalBounds().reduced (12, 8).removeFromTop (14), juce::Justification::left);
    g.drawText (Lang::t ("click to switch view"), getLocalBounds().reduced (12, 8).removeFromTop (14), juce::Justification::right);

    if (! scopeMode)
    {
        const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 44100.0;
        auto X  = [&] (float f)  { return area.getX() + std::log10 (f / 20.0f) / 3.0f * area.getWidth(); };
        auto Yd = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f) * area.getHeight(); };

        g.setFont (font (9.0f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            g.setColour (Theme::grid);
            g.drawVerticalLine ((int) X (f), area.getY(), area.getBottom());
            g.setColour (Theme::dim);
            g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                        juce::Rectangle<float> (X (f) - 14.0f, area.getBottom() + 2.0f, 28.0f, 12.0f), juce::Justification::centred);
        }
        for (float db : { -20.0f, -40.0f, -60.0f })
        {
            g.setColour (Theme::grid);
            g.drawHorizontalLine ((int) Yd (db), area.getX(), area.getRight());
        }

        juce::Path p;
        const int n = juce::jmax (2, (int) area.getWidth());
        for (int i = 0; i < n; ++i)
        {
            const float f0 = 20.0f * std::pow (1000.0f, (float) i / (float) n);
            const float f1 = 20.0f * std::pow (1000.0f, (float) (i + 1) / (float) n);
            const int b0 = juce::jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 / (float) sr * (float) fftSize));
            const int b1 = juce::jlimit (b0, fftSize / 2 - 1, (int) std::ceil (f1 / (float) sr * (float) fftSize));
            float m = -100.0f;
            for (int k = b0; k <= b1; ++k)
                m = juce::jmax (m, smooth[(size_t) k]);
            const float x = area.getX() + (float) i;
            if (i == 0) p.startNewSubPath (x, Yd (m)); else p.lineTo (x, Yd (m));
        }
        juce::Path fill (p);
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setColour (Theme::osc1.withAlpha (0.2f));
        g.fillPath (fill);
        g.setColour (Theme::osc1);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }
    else
    {
        g.setColour (Theme::grid);
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

        float peak = 0.0f;
        for (float v : wave) peak = juce::jmax (peak, std::abs (v));
        const float scale = peak > 0.001f ? juce::jmin (20.0f, 0.9f / peak) : 1.0f;

        juce::Path p;
        for (size_t i = 0; i < wave.size(); ++i)
        {
            const float x = area.getX() + (float) i / (float) (wave.size() - 1) * area.getWidth();
            const float y = area.getCentreY() - wave[i] * scale * area.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (Theme::osc1);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        g.setColour (Theme::dim);
        g.setFont (font (10.0f));
        g.drawText (Lang::f ("auto-scaled x%1", { juce::String (scale, 1) }), area.toNearestInt(), juce::Justification::bottomRight);
    }
}

//==============================================================================
// Content (fixed-size canvas)
ModSynthContent::ModSynthContent (ModSynthAudioProcessor& p)
    : proc (p),
      view1 (p, 0), view2 (p, 1), view3 (p, 2),
      mixView (p), filterView (p),
      lfoScope (p, 1), lfo2Scope (p, 2),
      ampScope (p, EnvScope::Amp), modScope (p, EnvScope::Mod), env2Scope (p, EnvScope::Env2),
      distView (p, FxView::Kind::Distortion), chorusView (p, FxView::Kind::Chorus),
      phaserView (p, FxView::Kind::Phaser), eqView (p, FxView::Kind::Eq),
      delayView (p, FxView::Kind::Delay), reverbView (p, FxView::Kind::Reverb),
      analyzer (p), seqView (p), fxChain (p), matrix (p.apvts),
      src1 (p, SourceComp::Kind::Oscillator, 0, "wave",  "Source"),
      src2 (p, SourceComp::Kind::Oscillator, 1, "wave2", "Source"),
      src3 (p, SourceComp::Kind::Oscillator, 2, "wave3", "Source"),
      lfoShape (p, SourceComp::Kind::LfoShape, 0, "lfoShape", "Shape"),
      pos1 (p.apvts, "pos1", "Position", Theme::osc1),
      root1 (p.apvts, "root1", "Root Note", Theme::osc1),
      phase1 (p.apvts, "phase1", "Phase", Theme::osc1),
      pos2 (p.apvts, "pos2", "Position", Theme::osc2),
      root2 (p.apvts, "root2", "Root Note", Theme::osc2),
      phase2 (p.apvts, "phase2", "Phase", Theme::osc2),
      octave2 (p.apvts, "octave2", "Octave", Theme::osc2),
      detune (p.apvts, "detune", "Detune", Theme::osc2),
      pos3 (p.apvts, "pos3", "Position", Theme::osc3),
      root3 (p.apvts, "root3", "Root Note", Theme::osc3),
      phase3 (p.apvts, "phase3", "Phase", Theme::osc3),
      octave3 (p.apvts, "octave3", "Octave", Theme::osc3),
      detune3 (p.apvts, "detune3", "Detune", Theme::osc3),
      level3 (p.apvts, "level3", "Level", Theme::osc3),
      fType (p.apvts, "fType", "Type"),
      cutoff (p.apvts, "cutoff", "Cutoff", Theme::filter),
      resonance (p.apvts, "resonance", "Resonance", Theme::filter),
      keyTrack (p.apvts, "keyTrack", "Key Track", Theme::filter),
      lfoTarget1 (p.apvts, "lfoTarget1", "Route A"),
      lfoTarget2 (p.apvts, "lfoTarget2", "Route B"),
      lfoSync (p.apvts, "lfoSync", "Sync"),
      lfoRate (p.apvts, "lfoRate", "Rate", Theme::lfo),
      lfoAmt1 (p.apvts, "lfoAmt1", "Amount A", Theme::lfo),
      lfoAmt2 (p.apvts, "lfoAmt2", "Amount B", Theme::lfo2),
      attack (p.apvts, "attack", "Attack", Theme::env),
      decay (p.apvts, "decay", "Decay", Theme::env),
      sustain (p.apvts, "sustain", "Sustain", Theme::env),
      release (p.apvts, "release", "Release", Theme::env),
      mAttack (p.apvts, "mAttack", "Attack", Theme::mod),
      mDecay (p.apvts, "mDecay", "Decay", Theme::mod),
      mSustain (p.apvts, "mSustain", "Sustain", Theme::mod),
      mRelease (p.apvts, "mRelease", "Release", Theme::mod),
      mTarget (p.apvts, "mTarget", "Target"),
      noiseType (p.apvts, "noiseType", "Noise Type"),
      mAmt (p.apvts, "mAmt", "Amount", Theme::mod),
      mix (p.apvts, "mix", "Osc Mix", juce::Colours::white),
      noiseLevel (p.apvts, "noiseLevel", "Noise", Theme::noise),
      gain (p.apvts, "gain", "Gain", Theme::text),
      uniVoices (p.apvts, "uniVoices", "Voices", Theme::osc1),
      uniDetune (p.apvts, "uniDetune", "Detune", Theme::osc1),
      uniSpread (p.apvts, "uniSpread", "Spread", Theme::osc1),
      voiceMode (p.apvts, "voiceMode", "Mode"),
      glide (p.apvts, "glide", "Glide", Theme::env),
      tune (p.apvts, "tune", "Master Tune", Theme::env),
      f2Type (p.apvts, "f2Type", "Type"),
      f2Cutoff (p.apvts, "f2Cutoff", "Cutoff", Theme::filter),
      f2Res (p.apvts, "f2Res", "Resonance", Theme::filter),
      lfo2Shape (p.apvts, "lfo2Shape", "Shape"),
      lfo2Sync (p.apvts, "lfo2Sync", "Sync"),
      lfo2Rate (p.apvts, "lfo2Rate", "Rate", Theme::lfo2),
      e2Attack (p.apvts, "e2Attack", "Attack", Theme::mod),
      e2Decay (p.apvts, "e2Decay", "Decay", Theme::mod),
      e2Sustain (p.apvts, "e2Sustain", "Sustain", Theme::mod),
      e2Release (p.apvts, "e2Release", "Release", Theme::mod),
      mwTarget (p.apvts, "mwTarget", "Mod Wheel Target"),
      mwAmt (p.apvts, "mwAmt", "Mod Wheel Amt", Theme::mod),
      bendRange (p.apvts, "bendRange", "Bend Range", Theme::env),
      mpeRange (p.apvts, "mpeRange", "MPE Range", Theme::env),
      mpe (p.apvts, "mpe", "MPE", Theme::mod),
      dsType (p.apvts, "dsType", "Type"),
      dlSync (p.apvts, "dlSync", "Sync"),
      dsDrive (p.apvts, "dsDrive", "Drive", Theme::osc2),
      dsMix (p.apvts, "dsMix", "Mix", Theme::osc2),
      chRate (p.apvts, "chRate", "Rate", Theme::osc1),
      chDepth (p.apvts, "chDepth", "Depth", Theme::osc1),
      chMix (p.apvts, "chMix", "Mix", Theme::osc1),
      phRate (p.apvts, "phRate", "Rate", Theme::lfo),
      phDepth (p.apvts, "phDepth", "Depth", Theme::lfo),
      phFeedback (p.apvts, "phFeedback", "Feedback", Theme::lfo),
      phMix (p.apvts, "phMix", "Mix", Theme::lfo),
      eqLow (p.apvts, "eqLow", "Low", Theme::filter),
      eqMid (p.apvts, "eqMid", "Mid", Theme::filter),
      eqMidFreq (p.apvts, "eqMidFreq", "Mid Freq", Theme::filter),
      eqHigh (p.apvts, "eqHigh", "High", Theme::filter),
      dlTime (p.apvts, "dlTime", "Time", Theme::osc1),
      dlFeedback (p.apvts, "dlFeedback", "Feedback", Theme::osc1),
      dlMix (p.apvts, "dlMix", "Mix", Theme::osc1),
      rvSize (p.apvts, "rvSize", "Size", Theme::lfo),
      rvDamp (p.apvts, "rvDamp", "Damping", Theme::lfo),
      rvMix (p.apvts, "rvMix", "Mix", Theme::lfo),
      arpMode (p.apvts, "arpMode", "Mode"),
      arpRate (p.apvts, "arpRate", "Rate"),
      arpGate (p.apvts, "arpGate", "Gate", Theme::env),
      arpOct (p.apvts, "arpOct", "Octaves", Theme::env),
      arpSwing (p.apvts, "arpSwing", "Swing", Theme::env),
      seqLen (p.apvts, "seqLen", "Seq Length", Theme::osc1),
      arpLatch (p.apvts, "arpLatch", "Latch", Theme::env),
      tempoAttachment (p.apvts, "tempo", tempoSlider),
      pitchWheel (p.viz.pitchBend, true,  "PITCH", Theme::osc1),
      modWheel   (p.viz.modWheel,  false, "MOD",   Theme::mod),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    Lang::load (UserPresets::languageFile());
    for (juce::Component* c : { (juce::Component*) &presetBox, (juce::Component*) &tempoLabel, (juce::Component*) &status, (juce::Component*) &languageButton })
        Lang::dynamic (*c);
    for (auto& tab : tabs)
        Lang::dynamic (tab);

    groups = {
        // page 0: sound
        { "OSCILLATOR 1",   { &src1, &pos1, &root1, &phase1 },  9, {}, &view1, 0 },
        { "OSCILLATOR 2",   { &src2, &pos2, &root2, &phase2, &octave2, &detune },  12, {}, &view2, 0 },
        { "OSCILLATOR 3",   { &src3, &pos3, &root3, &phase3, &octave3, &detune3, &level3 },  14, {}, &view3, 0 },
        { "LFO 1",          { &lfoShape, &lfoRate, &lfoSync, &lfoTarget1, &lfoAmt1, &lfoTarget2, &lfoAmt2 }, 9, {}, &lfoScope, 0 },
        { "MIXER",          { &mix, &noiseType, &noiseLevel, &gain },                  4, {}, &mixView, 0 },
        { "FILTER 1",       { &fType, &cutoff, &resonance, &keyTrack },                5, {}, &filterView, 0 },
        { "AMP ENVELOPE",   { &attack, &decay, &sustain, &release },                   4, {}, &ampScope, 0 },
        { "MOD ENVELOPE",   { &mAttack, &mDecay, &mSustain, &mRelease, &mTarget, &mAmt }, 6, {}, &modScope, 0 },
        { "UNISON",         { &uniVoices, &uniDetune, &uniSpread },                    3, {}, nullptr, 0 },
        { "VOICE",          { &voiceMode, &glide, &tune },                             3, {}, nullptr, 0 },
        { "FILTER 2",       { &f2Type, &f2Cutoff, &f2Res },                            3, {}, nullptr, 0 },
        // page 1: modulation
        { "MOD MATRIX",     {},                                                        7, {}, &matrix, 1 },
        { "LFO 2",          { &lfo2Shape, &lfo2Rate, &lfo2Sync },                      3, {}, &lfo2Scope, 1 },
        { "ENVELOPE 2",     { &e2Attack, &e2Decay, &e2Sustain, &e2Release },           4, {}, &env2Scope, 1 },
        { "WHEELS AND MPE", { &mwTarget, &mwAmt, &bendRange, &mpe, &mpeRange },        5, {}, nullptr, 1 },
        // page 2: effects
        { "EFFECTS CHAIN",  {},                                                        1, {}, &fxChain, 2 },
        { "DISTORTION",     { &dsType, &dsDrive, &dsMix },                             3, {}, &distView, 2 },
        { "CHORUS",         { &chRate, &chDepth, &chMix },                             3, {}, &chorusView, 2 },
        { "PHASER",         { &phRate, &phDepth, &phFeedback, &phMix },                4, {}, &phaserView, 2 },
        { "EQ",             { &eqLow, &eqMid, &eqMidFreq, &eqHigh },                   4, {}, &eqView, 2 },
        { "DELAY",          { &dlSync, &dlTime, &dlFeedback, &dlMix },                 4, {}, &delayView, 2 },
        { "REVERB",         { &rvSize, &rvDamp, &rvMix },                              3, {}, &reverbView, 2 },
        { "OUTPUT",         {},                                                        1, {}, &analyzer, 2 },
        // page 3: arpeggiator and sequencer
        { "ARPEGGIATOR",    { &arpMode, &arpRate, &arpGate, &arpOct, &arpSwing, &arpLatch, &seqLen }, 7, {}, nullptr, 3 },
        { "STEP SEQUENCER", {},                                                        1, {}, &seqView, 3 },
    };

    for (auto& grp : groups)
    {
        if (grp.top != nullptr)
            addAndMakeVisible (*grp.top);
        for (auto* c : grp.items)
            addAndMakeVisible (c);
    }

    // tabs
    const char* tabNames[] = { "SOUND", "MOD", "FX", "ARP / SEQ" };
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        auto& t = tabs[i];
        t.setButtonText (tabNames[i]);
        t.setClickingTogglesState (true);
        t.setRadioGroupId (4711);
        t.setColour (juce::TextButton::buttonOnColourId, Theme::grid);
        t.onClick = [this, i] { setPage ((int) i); };
        addAndMakeVisible (t);
    }
    tabs[0].setToggleState (true, juce::dontSendNotification);

    // preset browser
    for (auto* b : { &prevButton, &nextButton, &saveButton, &starButton, &favsButton, &diceButton, &mutateButton })
        addAndMakeVisible (*b);
    addAndMakeVisible (presetBox);
    favsButton.setClickingTogglesState (true);

    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            selectEntry (id - 1);
    };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (+1); };
    saveButton.onClick = [this] { showSaveDialog(); };
    starButton.onClick = [this]
    {
        const auto key = currentKey();
        if (key.isNotEmpty())
        {
            UserPresets::setFavourite (key, ! UserPresets::favourites().contains (key));
            rebuildPresetList();
        }
    };
    favsButton.onClick = [this] { favsOnly = favsButton.getToggleState(); rebuildPresetList(); };
    diceButton.onClick = [this]
    {
        endLesson();
        forgetSound();
        captureUndo();
        proc.randomize (false, 1.0f);
        setStatus ("Random sound. Undo (right of the AI bar) brings the old one back.");
    };
    mutateButton.onClick = [this]
    {
        endLesson();
        captureUndo();
        proc.randomize (true, 0.25f);
        setStatus ("Mutated the current sound a little. Press again for more, Undo to go back.");
    };

    selectedKey = "F:" + juce::String (proc.getProgramName (proc.getCurrentProgram()));
    shownProgram = proc.getCurrentProgram();
    rebuildPresetList();

    // tempo (used for sync when the host does not provide one)
    tempoLabel.setText ("Tempo", juce::dontSendNotification);
    tempoLabel.setFont (font (12.0f, true));
    tempoLabel.setColour (juce::Label::textColourId, Theme::dim);
    tempoLabel.setJustificationType (juce::Justification::centredRight);
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 20);
    tempoSlider.setColour (juce::Slider::trackColourId, Theme::lfo);
    tempoSlider.setColour (juce::Slider::thumbColourId, Theme::text);
    addAndMakeVisible (tempoLabel);
    addAndMakeVisible (tempoSlider);

    // AI bar
    promptBox.setMultiLine (false);
    promptBox.setReturnKeyStartsNewLine (false);
    promptBox.setTextToShowWhenEmpty ("Describe a new sound, or a change to this one", Theme::hint);
    promptBox.setColour (juce::TextEditor::backgroundColourId, Theme::scope);
    promptBox.setColour (juce::TextEditor::textColourId, Theme::text);
    promptBox.setColour (juce::TextEditor::outlineColourId, Theme::grid);
    promptBox.setColour (juce::TextEditor::focusedOutlineColourId, Theme::lfo);
    promptBox.setFont (font (15.0f));
    newButton.setTooltip ("Claude builds a new sound from your description and applies it.");
    suggestButton.setTooltip ("Claude shows you which controls to move, and why, to change the current sound.");
    addAndMakeVisible (promptBox);
    addAndMakeVisible (newButton);
    addAndMakeVisible (suggestButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (keyButton);
    addAndMakeVisible (status);
    status.setFont (font (12.0f));
    status.setJustificationType (juce::Justification::centredRight);
    status.setColour (juce::Label::textColourId, Theme::dim);

    newButton.onClick     = [this] { aiGenerate(); };
    suggestButton.onClick = [this] { aiSuggest(); };
    undoButton.onClick    = [this] { restoreUndo(); };
   #if MODSYNTH_AI_API
    keyButton.onClick     = [this] { showKeyDialog(); };
   #else
    keyButton.setButtonText ("Paste reply");
    keyButton.setTooltip ("Applies the reply you copied from Claude: a new sound, or a lesson.");
    keyButton.onClick     = [this] { usePastedReply (juce::SystemClipboard::getTextFromClipboard()); };
    newButton.setTooltip ("Copies a prompt for a new sound. Paste it into Claude, copy the reply, then press Paste reply.");
    suggestButton.setTooltip ("Copies a prompt asking how to change the current sound. Paste it into Claude, copy the reply, then press Paste reply.");
   #endif
    // Return: the first request builds a sound, later ones ask about it (a suggestion never overwrites anything)
    promptBox.onReturnKey = [this] { if (soundDescription.isEmpty()) aiGenerate(); else aiSuggest(); };

    // performance controls
    addAndMakeVisible (pitchWheel);
    addAndMakeVisible (modWheel);
    keyboard.setAvailableRange (36, 96);                         // C2 .. C7
    keyboard.setLowestVisibleKey (36);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, Theme::osc1.withAlpha (0.8f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, Theme::osc1.withAlpha (0.35f));
    addAndMakeVisible (keyboard);

    lesson.findAnchor = [this] (const juce::String& id) { return findAnchor (id); };
    lesson.getPage    = [this] { return currentPage; };
    lesson.showPage   = [this] (int page) { setPage (page); };
    lesson.onProgress = [this] { showLessonProgress(); };
    lesson.onEnd      = [this] { endLesson(); setStatus ("Lesson ended. Undo brings back the sound from before it."); };
    addChildComponent (lesson);

    addAndMakeVisible (languageButton);
    languageButton.onClick = [this]
    {
        Lang::set (! Lang::korean(), UserPresets::languageFile());
        applyLanguage();
    };

    setSize (kWidth, kHeight);
    setPage (0);
    applyLanguage();
    startTimerHz (10);
}

ModSynthContent::~ModSynthContent()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ModSynthContent::setPage (int page)
{
    currentPage = page;
    tabs[(size_t) page].setToggleState (true, juce::dontSendNotification);
    for (auto& grp : groups)
    {
        const bool show = grp.page == page;
        if (grp.top != nullptr)
            grp.top->setVisible (show);
        for (auto* c : grp.items)
            c->setVisible (show);
    }
    lesson.pageChanged();
    repaint();
}

//==============================================================================
// Presets
juce::String ModSynthContent::currentKey() const { return selectedKey; }

void ModSynthContent::rebuildPresetList()
{
    entries.clear();
    presetBox.clear (juce::dontSendNotification);
    const auto favs = UserPresets::favourites();
    const juce::String star = juce::String::fromUTF8 ("\xe2\x98\x85 ");

    auto add = [&] (bool user, const juce::String& name, int factoryIndex)
    {
        const auto key = (user ? "U:" : "F:") + name;
        const bool isFav = favs.contains (key);
        if (favsOnly && ! isFav && key != selectedKey)
            return;
        entries.push_back ({ user, name, factoryIndex });
        presetBox.addItem ((isFav ? star : juce::String()) + (user ? name : Lang::t (name)), (int) entries.size());
    };

    presetBox.addSectionHeading (Lang::t ("Factory"));
    const auto& list = presetList();
    for (size_t i = 0; i < list.size(); ++i)
        add (false, list[i].name, (int) i);

    const auto users = UserPresets::list();
    if (! users.isEmpty())
    {
        presetBox.addSectionHeading (Lang::t ("User"));
        for (const auto& u : users)
            add (true, u, -1);
    }

    for (size_t i = 0; i < entries.size(); ++i)
        if (((entries[i].user ? "U:" : "F:") + entries[i].name) == selectedKey)
            presetBox.setSelectedId ((int) i + 1, juce::dontSendNotification);
}

void ModSynthContent::selectEntry (int index)
{
    if (index < 0 || index >= (int) entries.size())
        return;

    endLesson();
    forgetSound();
    const auto& e = entries[(size_t) index];
    selectedKey = (e.user ? "U:" : "F:") + e.name;

    if (! e.user)
    {
        proc.loadPreset (e.factoryIndex);
    }
    else if (! UserPresets::load (proc, e.name))
    {
        setStatus (Lang::f ("Could not load preset \"%1\"", { e.name }), true);
        return;
    }
    shownProgram = proc.getCurrentProgram();
    presetBox.setSelectedId (index + 1, juce::dontSendNotification);
}

void ModSynthContent::stepPreset (int delta)
{
    if (entries.empty())
        return;
    int cur = 0;
    for (size_t i = 0; i < entries.size(); ++i)
        if (((entries[i].user ? "U:" : "F:") + entries[i].name) == selectedKey)
            cur = (int) i;
    const int n = (int) entries.size();
    selectEntry ((cur + delta + n) % n);
}

void ModSynthContent::showSaveDialog()
{
    saveDialog = std::make_unique<juce::AlertWindow> (Lang::t ("Save preset"), Lang::t ("Name for your preset:"), juce::MessageBoxIconType::NoIcon);
    saveDialog->setLookAndFeel (&lnf);
    saveDialog->addTextEditor ("name", {}, {});
    saveDialog->addButton (Lang::t ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton (Lang::t ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->centreAroundComponent (this, saveDialog->getWidth(), saveDialog->getHeight());

    juce::Component::SafePointer<ModSynthContent> safe (this);
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr)
            return;
        if (result == 1 && safe->saveDialog != nullptr)
        {
            const auto name = safe->saveDialog->getTextEditorContents ("name").trim();
            if (name.isNotEmpty() && UserPresets::save (safe->proc, name))
            {
                safe->selectedKey = "U:" + name;
                safe->rebuildPresetList();
                safe->setStatus (Lang::f ("Saved preset \"%1\"", { name }));
            }
            else
                safe->setStatus ("Could not save the preset.", true);
        }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->saveDialog.reset(); });
    }), false);
}

//==============================================================================
// AI preset bar
void ModSynthContent::setStatus (const juce::String& text, bool error)
{
    status.setText (Lang::t (text), juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, error ? juce::Colour (0xffef9a9a) : Theme::dim);
}

void ModSynthContent::captureUndo()
{
    undoState.reset();
    proc.getStateInformation (undoState);
    undoAvailable = true;
}

void ModSynthContent::restoreUndo()
{
    if (! undoAvailable)
    {
        setStatus ("Nothing to undo yet.", true);
        return;
    }
    endLesson();
    proc.setStateInformation (undoState.getData(), (int) undoState.getSize());
    setStatus ("Restored the previous sound.");
}

bool ModSynthContent::applyReply (const juce::String& text, const juce::String& description)
{
    captureUndo();
    juce::String name, message;
    if (! AiPreset::applyJson (proc, text, true, name, message))
    {
        proc.setStateInformation (undoState.getData(), (int) undoState.getSize());
        setStatus (message, true);
        return false;
    }
    soundDescription = description;
    earlierRequests.clear();
    promptBox.clear();
    setStatus (message + ". " + Lang::t ("Play it, then ask for a change."));
    return true;
}

void ModSynthContent::setBusy (bool busy)
{
    newButton.setEnabled (! busy);
    suggestButton.setEnabled (! busy);
}

//==============================================================================
void ModSynthContent::applyLanguage()
{
    shownLanguage = Lang::generation().load();
    Lang::apply (*this);
    for (auto* s : { &src1, &src2, &src3, &lfoShape })
        s->refreshText();
    languageButton.setButtonText (Lang::korean() ? "English" : juce::String::fromUTF8 ("\xed\x95\x9c\xea\xb5\xad\xec\x96\xb4"));
    status.setFont (font (12.0f));
    tempoLabel.setFont (font (12.0f, true));
    tempoLabel.setText (Lang::t (tempoSlider.isEnabled() ? "Tempo" : "Host tempo"), juce::dontSendNotification);
    promptBox.setTextToShowWhenEmpty (Lang::t ("Describe a new sound, or a change to this one"), Theme::hint);
    promptBox.setIndents (8, 8);
    promptBox.repaint();
    status.setText ({}, juce::dontSendNotification);
    rebuildPresetList();
    showLessonProgress();
    lesson.pageChanged();
    repaint();
}

//==============================================================================
// Lessons
void ModSynthContent::forgetSound()
{
    soundDescription.clear();
    earlierRequests.clear();
}

// Where a parameter's control is, in canvas coordinates, and which page it lives on.
LessonOverlay::Anchor ModSynthContent::findAnchor (const juce::String& id)
{
    auto areaOf = [this] (juce::Component& c, juce::Rectangle<int> local) { return getLocalArea (&c, local); };

    for (int i = 0; i < 6; ++i)
        if (id == FxInfo::onIds[i])
            return { areaOf (fxChain, fxChain.blockBounds (i)), 2 };

    if (id.startsWith ("seqPitch") || (id.startsWith ("seqOn")))
    {
        const int step = id.getTrailingIntValue() - 1;
        if (step >= 0 && step < 16)
            return { areaOf (seqView, seqView.stepBounds (step, id.startsWith ("seqOn"))), 3 };
    }

    for (auto& grp : groups)
    {
        for (auto* c : grp.items)
            if (c->getComponentID() == id)
                return { areaOf (*c, c->getLocalBounds()), grp.page };
        if (grp.top != nullptr)
            if (auto* c = grp.top->findChildWithID (id))
                return { areaOf (*c, c->getLocalBounds()), grp.page };
    }
    return {};
}

// Draws (or clears) the yellow goal tick on a knob.
void ModSynthContent::setGoalMark (const juce::String& id, bool on, float goal)
{
    for (auto& grp : groups)
        for (auto* c : grp.items)
            if (c->getComponentID() == id)
                for (auto* child : c->getChildren())
                    if (auto* s = dynamic_cast<juce::Slider*> (child))
                    {
                        if (on) s->getProperties().set ("goal", (double) goal);
                        else    s->getProperties().remove ("goal");
                        s->repaint();
                    }
}

bool ModSynthContent::startLesson (const juce::String& reply)
{
    Lesson::Plan plan;
    juce::String message;
    if (! Lesson::parse (proc, reply, plan, message))
    {
        setStatus (message, true);
        return false;
    }
    endLesson();
    captureUndo();                                    // Undo returns to the sound before the lesson
    for (const auto& s : plan.steps)
    {
        setGoalMark (s.id, true, s.prm->convertFrom0to1 (s.goal));
        goalMarks.add (s.id);
    }
    lesson.start (std::move (plan));
    return true;
}

void ModSynthContent::endLesson()
{
    ++lessonEpoch;
    for (const auto& id : goalMarks)
        setGoalMark (id, false);
    goalMarks.clear();
    if (lesson.isRunning())
    {
        lesson.stop();
        setStatus ({});                               // no stale "2 of 4 done"
    }
}

void ModSynthContent::showLessonProgress()
{
    static const char* const names[] = { "SOUND", "MOD", "FX", "ARP / SEQ" };
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        const int n = lesson.isRunning() ? lesson.pendingOnPage ((int) i) : 0;
        tabs[i].setButtonText (Lang::t (names[i]) + (n > 0 ? " (" + juce::String (n) + ")" : juce::String()));
    }
    if (lesson.isRunning())
    {
        const auto& p = lesson.getPlan();
        setStatus (Lang::f ("%1 of %2 done.", { juce::String (p.doneCount()), juce::String ((int) p.steps.size()) }) + "  " + p.summary.get());
    }
}

#if MODSYNTH_AI_API
bool ModSynthContent::readyToAsk (juce::String& text)
{
    text = promptBox.getText().trim();
    if (client.busy())
        return false;
    if (text.isEmpty())
    {
        setStatus ("Type a description first.", true);
        return false;
    }
    if (AiPreset::Settings::load().apiKey.isEmpty())
    {
        setStatus ("Add your Anthropic API key first.", true);
        showKeyDialog();
        return false;
    }
    return true;
}

void ModSynthContent::aiGenerate()
{
    juce::String text;
    if (! readyToAsk (text))
        return;

    endLesson();
    const auto settings = AiPreset::Settings::load();
    setStatus ("Claude is building your sound...");
    setBusy (true);

    juce::Component::SafePointer<ModSynthContent> safe (this);
    client.request (settings.apiKey, settings.model,
                    AiPreset::systemText (proc.apvts), AiPreset::userText (proc.apvts, text, false),
                    [safe, text] (AiPreset::AiClient::Result r)
                    {
                        if (safe == nullptr)
                            return;
                        safe->setBusy (false);
                        if (! r.ok)
                        {
                            safe->setStatus (r.error, true);
                            return;
                        }
                        safe->endLesson();
                        safe->applyReply (r.text, text);
                    });
}

void ModSynthContent::aiSuggest()
{
    juce::String text;
    if (! readyToAsk (text))
        return;

    endLesson();
    const int epoch = lessonEpoch;
    const auto settings = AiPreset::Settings::load();
    setStatus ("Claude is working out which controls to move...");
    setBusy (true);

    juce::Component::SafePointer<ModSynthContent> safe (this);
    client.request (settings.apiKey, settings.model, Lesson::systemText (proc.apvts),
                    Lesson::userText (proc.apvts, soundDescription, earlierRequests, text),
                    [safe, text, epoch] (AiPreset::AiClient::Result r)
                    {
                        if (safe == nullptr)
                            return;
                        safe->setBusy (false);
                        if (! r.ok)
                            safe->setStatus (r.error, true);
                        else if (safe->lessonEpoch != epoch)
                            safe->setStatus ("The sound changed while Claude was thinking. Ask again for the new sound.", true);
                        else if (safe->startLesson (r.text))
                        {
                            safe->earlierRequests.add (text);
                            safe->promptBox.clear();
                        }
                    });
}

void ModSynthContent::showKeyDialog()
{
    const auto settings = AiPreset::Settings::load();
    keyDialog = std::make_unique<juce::AlertWindow> (Lang::t ("Anthropic API key"),
                    UiFont::wrapped (Lang::t ("Create a key at console.anthropic.com. It is stored as plain text in settings.xml in your user folder "
                             "and is only sent to api.anthropic.com."), lnf.getAlertWindowMessageFont(), 270.0f),
                    juce::MessageBoxIconType::NoIcon);
    keyDialog->setLookAndFeel (&lnf);
    keyDialog->addTextEditor ("key", settings.apiKey, Lang::t ("API key"), true);
    keyDialog->addTextEditor ("model", settings.model, Lang::t ("Model"));
    keyDialog->addButton (Lang::t ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    keyDialog->addButton (Lang::t ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    keyDialog->centreAroundComponent (this, keyDialog->getWidth(), keyDialog->getHeight());

    juce::Component::SafePointer<ModSynthContent> safe (this);
    keyDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr)
            return;
        if (result == 1 && safe->keyDialog != nullptr)
        {
            AiPreset::Settings s;
            s.apiKey = safe->keyDialog->getTextEditorContents ("key").trim();
            const auto m = safe->keyDialog->getTextEditorContents ("model").trim();
            if (m.isNotEmpty())
                s.model = m;
            s.save();
            safe->setStatus (s.apiKey.isEmpty() ? "API key cleared." : "API key saved.");
        }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->keyDialog.reset(); });
    }), false);
}
#else
// Copy / paste build: the prompt goes to the clipboard, Claude's reply comes back from it.
bool ModSynthContent::readyToAsk (juce::String& text)
{
    text = promptBox.getText().trim();
    if (text.isEmpty())
        setStatus ("Type a description first.", true);
    return text.isNotEmpty();
}

juce::String ModSynthContent::makePrompt (const juce::String& request, bool suggestion)
{
    waiting = suggestion ? Waiting::Suggestion : Waiting::Sound;
    waitingText = request;
    waitingEpoch = lessonEpoch;
    lastPrompt = suggestion ? Lesson::fullPrompt (proc.apvts, soundDescription, earlierRequests, request)
                            : AiPreset::fullPrompt (proc.apvts, request, false);
    return lastPrompt;
}

void ModSynthContent::copyPrompt (bool suggestion)
{
    juce::String text;
    if (! readyToAsk (text))
        return;
    juce::SystemClipboard::copyTextToClipboard (makePrompt (text, suggestion));
    setStatus ("Prompt copied. Paste it into Claude, copy the reply, then press Paste reply.");
}

void ModSynthContent::aiGenerate() { copyPrompt (false); }
void ModSynthContent::aiSuggest()  { copyPrompt (true); }

bool ModSynthContent::usePastedReply (const juce::String& text)
{
    const auto trimmed = text.trim();
    const auto normal = [] (const juce::String& s) { return s.removeCharacters ("\r").trim(); };
    if (trimmed.isEmpty())
    {
        setStatus ("The clipboard is empty. Copy Claude's reply first.", true);
        return false;
    }
    if (lastPrompt.isNotEmpty() && normal (trimmed) == normal (lastPrompt))
    {
        setStatus ("That is the prompt itself. Paste it into Claude, then copy Claude's reply.", true);
        return false;
    }

    if (Lesson::looksLikeLesson (trimmed))
    {
        // goals only make sense for the sound they were worked out from
        if (waiting == Waiting::Suggestion && waitingEpoch != lessonEpoch)
        {
            setStatus ("The sound was replaced since you copied the prompt. Press Suggest a change again.", true);
            return false;
        }
        if (! startLesson (trimmed))
            return false;
        if (waiting == Waiting::Suggestion)
        {
            earlierRequests.add (waitingText);
            promptBox.clear();
        }
        waiting = Waiting::Nothing;
        return true;
    }

    const int a = trimmed.indexOfChar ('{');
    const int b = trimmed.lastIndexOfChar ('}');
    if (a < 0 || b <= a || ! juce::JSON::parse (trimmed.substring (a, b + 1)).isObject())
    {
        setStatus ("No sound or lesson found on the clipboard. Copy Claude's whole reply.", true);
        return false;
    }

    endLesson();
    const bool asked = waiting == Waiting::Sound;
    if (! applyReply (trimmed, asked ? waitingText : juce::String()))
        return false;
    waiting = Waiting::Nothing;
    return true;
}

void ModSynthContent::showKeyDialog() {}
#endif

//==============================================================================
void ModSynthContent::timerCallback()
{
    if (shownLanguage != Lang::generation().load())          // switched in another open window
        applyLanguage();

    // follow program changes made by the host
    if (proc.getCurrentProgram() != shownProgram)
    {
        endLesson();
        forgetSound();
        shownProgram = proc.getCurrentProgram();
        selectedKey = "F:" + juce::String (proc.getProgramName (shownProgram));
        rebuildPresetList();
    }

    // grey out the tempo slider when the host sets the tempo
    const bool host = proc.viz.hostTempo.load();
    if (tempoSlider.isEnabled() == host)
    {
        tempoSlider.setEnabled (! host);
        tempoLabel.setText (Lang::t (host ? "Host tempo" : "Tempo"), juce::dontSendNotification);
    }
}

void ModSynthContent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    g.setColour (Theme::text);
    g.setFont (font (20.0f, true));
    g.drawText (Lang::t ("MODSYNTH"), 14, 8, 120, 34, juce::Justification::left);
    g.setColour (Theme::dim);
    g.setFont (font (11.0f, true));
    g.drawText (Lang::t ("ASK CLAUDE"), 14, 50, 84, 40, juce::Justification::left);

    for (auto& grp : groups)
    {
        if (grp.page != currentPage)
            continue;
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (grp.bounds.toFloat(), 8.0f);
        g.setColour (Theme::dim);
        g.setFont (font (12.0f, true));
        g.drawText (Lang::t (grp.title), grp.bounds.getX() + 12, grp.bounds.getY() + 6, grp.bounds.getWidth() - 24, 18,
                    juce::Justification::left);
        if (grp.top == &fxChain)
        {
            g.setFont (font (10.5f));
            g.drawText (Lang::t ("drag to reorder  |  click to switch on / off"), grp.bounds.getX() + 12, grp.bounds.getY() + 6,
                        grp.bounds.getWidth() - 24, 18, juce::Justification::right);
        }
    }
}

void ModSynthContent::layoutRow (juce::Rectangle<int> row, int first, int last)
{
    constexpr int gap = 8;
    constexpr int knobH = 104;

    int total = 0;
    for (int i = first; i <= last; ++i) total += groups[(size_t) i].weight;
    const float unit = (float) (row.getWidth() - gap * (last - first)) / (float) total;

    int x = row.getX();
    for (int i = first; i <= last; ++i)
    {
        auto& grp = groups[(size_t) i];
        const int w = (i == last) ? row.getRight() - x : juce::roundToInt (unit * (float) grp.weight);
        grp.bounds = { x, row.getY(), w, row.getHeight() };

        auto inner = grp.bounds.withTrimmedTop (26).reduced (4, 2);

        if (grp.top != nullptr)
        {
            if (grp.items.empty())
            {
                grp.top->setBounds (inner.reduced (2, 0));
            }
            else
            {
                auto graph = inner.removeFromTop (juce::jmax (60, inner.getHeight() - knobH - 4));
                grp.top->setBounds (graph.reduced (2, 0));
                inner.removeFromTop (4);
            }
        }

        if (! grp.items.empty())
        {
            // source selectors (dropdown + file button) get wider cells than the knobs
            auto cellWeight = [] (juce::Component* c) { return dynamic_cast<SourceComp*> (c) != nullptr ? 1.9f : dynamic_cast<ChoiceComp*> (c) != nullptr ? 1.35f : 1.0f; };
            float cells = 0.0f;
            for (auto* c : grp.items) cells += cellWeight (c);
            float cx = (float) inner.getX();
            for (auto* c : grp.items)
            {
                const float cw = (float) inner.getWidth() * cellWeight (c) / cells;
                c->setBounds (juce::roundToInt (cx), inner.getY(), juce::roundToInt (cw), inner.getHeight());
                cx += cw;
            }
        }

        x += w + gap;
    }
}

void ModSynthContent::resized()
{
    auto area = getLocalBounds().reduced (12);

    // header: title | preset browser | dice | tempo
    auto head = area.removeFromTop (34);
    head.removeFromLeft (128);
    auto tempoArea = head.removeFromRight (250);
    tempoLabel.setBounds (tempoArea.removeFromLeft (80).withTrimmedTop (5).withTrimmedBottom (5));
    tempoSlider.setBounds (tempoArea.withTrimmedTop (5).withTrimmedBottom (5));
    head = head.withTrimmedTop (4).withTrimmedBottom (4);
    prevButton.setBounds (head.removeFromLeft (28));
    head.removeFromLeft (3);
    presetBox.setBounds (head.removeFromLeft (230));
    head.removeFromLeft (3);
    nextButton.setBounds (head.removeFromLeft (28));
    head.removeFromLeft (10);
    saveButton.setBounds (head.removeFromLeft (46));
    head.removeFromLeft (4);
    starButton.setBounds (head.removeFromLeft (28));
    head.removeFromLeft (4);
    favsButton.setBounds (head.removeFromLeft (72));
    head.removeFromLeft (10);
    diceButton.setBounds (head.removeFromLeft (46));
    head.removeFromLeft (4);
    mutateButton.setBounds (head.removeFromLeft (58));
    head.removeFromLeft (14);
    languageButton.setBounds (head.removeFromLeft (70));

    area.removeFromTop (4);

    // AI bar
    auto ai = area.removeFromTop (40);
    ai.removeFromLeft (98);
    keyButton.setBounds (ai.removeFromRight (MODSYNTH_AI_API ? 64 : 100).reduced (0, 2));
    ai.removeFromRight (4);
    undoButton.setBounds (ai.removeFromRight (84).reduced (0, 2));
    ai.removeFromRight (4);
    suggestButton.setBounds (ai.removeFromRight (140).reduced (0, 2));
    ai.removeFromRight (4);
    newButton.setBounds (ai.removeFromRight (100).reduced (0, 2));
    ai.removeFromRight (8);
    promptBox.setBounds (ai.reduced (0, 2));

    area.removeFromTop (4);

    // tabs + status line
    auto tabRow = area.removeFromTop (26);
    for (auto& t : tabs)
    {
        t.setBounds (tabRow.removeFromLeft (148).reduced (0, 1));
        tabRow.removeFromLeft (4);
    }
    status.setBounds (tabRow);

    area.removeFromTop (6);

    // bottom: pitch wheel, mod wheel, keyboard
    auto kb = area.removeFromBottom (92);
    area.removeFromBottom (8);
    pitchWheel.setBounds (kb.removeFromLeft (44));
    kb.removeFromLeft (4);
    modWheel.setBounds (kb.removeFromLeft (44));
    kb.removeFromLeft (8);
    keyboard.setKeyWidth (kb.getWidth() / 36.0f);                // 5 octaves = 36 white keys
    keyboard.setBounds (kb);

    // pages share the same area
    auto next = [&area] (int h) { auto r = area.removeFromTop (h); area.removeFromTop (8); return r; };

    {   // sound
        auto a = area;
        auto take = [&a] (int h) { auto r = a.removeFromTop (h); a.removeFromTop (8); return r; };
        layoutRow (take (256), 0, 2);
        layoutRow (take (258), 3, 4);
        layoutRow (take (228), 5, 7);
        layoutRow (take (148), 8, 10);
    }
    {   // modulation
        auto a = area;
        auto take = [&a] (int h) { auto r = a.removeFromTop (h); a.removeFromTop (8); return r; };
        layoutRow (take (300), 11, 12);
        layoutRow (take (250), 13, 14);
    }
    {   // effects
        auto a = area;
        auto take = [&a] (int h) { auto r = a.removeFromTop (h); a.removeFromTop (8); return r; };
        layoutRow (take (84), 15, 15);
        layoutRow (take (224), 16, 18);
        layoutRow (take (224), 19, 21);
        layoutRow (take (200), 22, 22);
    }
    {   // arp / sequencer
        auto a = area;
        auto take = [&a] (int h) { auto r = a.removeFromTop (h); a.removeFromTop (8); return r; };
        layoutRow (take (190), 23, 23);
        layoutRow (take (320), 24, 24);
    }
    (void) next;
    lesson.setBounds (getLocalBounds());
}

//==============================================================================
// Window wrapper: resizable, keeps the aspect ratio, scales the content to fit
ModSynthAudioProcessorEditor::ModSynthAudioProcessorEditor (ModSynthAudioProcessor& p)
    : AudioProcessorEditor (&p), content (p)
{
    addAndMakeVisible (content);

    const double aspect = (double) ModSynthContent::kWidth / (double) ModSynthContent::kHeight;
    setResizable (true, true);
    setResizeLimits (760, juce::roundToInt (760 / aspect), 2100, juce::roundToInt (2100 / aspect));
    getConstrainer()->setFixedAspectRatio (aspect);
    setSize (1024, juce::roundToInt (1024 / aspect));
}

void ModSynthAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) ModSynthContent::kWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, ModSynthContent::kWidth, ModSynthContent::kHeight);
}
