#include "PluginEditor.h"

namespace
{
const juce::Colour bubbleBack { 0xff2b3040 };
const juce::Colour todoColour { 0xffffca28 };
const juce::Colour doneColour { 0xff66bb6a };
constexpr int bubbleW = 400, pad = 14, buttonH = 28, rowGap = 6, tail = 14, topLimit = 112;

// one row when the lesson is complete, otherwise two: this step / the whole lesson
int buttonArea (bool allDone) { return allDone ? buttonH : 2 * buttonH + rowGap; }

juce::Font textFont (float size, bool bold = false) { return UiFont::get (size, bold); }

juce::TextLayout makeLayout (const juce::String& text, float size, bool bold, juce::Colour colour, float width)
{
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const auto font = textFont (size, bold);
    a.append (UiFont::wrapped (text, font, width), font, colour);
    juce::TextLayout l;
    l.createLayout (a, width);
    return l;
}

// Everything written in the bubble, measured once so size and drawing always agree.
struct BubbleText
{
    juce::TextLayout title, action, values, why;
    float height = 0.0f;

    BubbleText (const Lesson::Plan& plan, int index, bool allDone)
    {
        const float w = (float) (bubbleW - 2 * pad);
        if (allDone)
        {
            title  = makeLayout (Lang::t ("Lesson complete"), 13.0f, true, doneColour, w);
            action = makeLayout (Lang::t ("Play a few notes and listen to the difference."), 16.0f, true, Theme::text, w);
            why    = makeLayout (plan.summary.get() + (plan.summary.get().isEmpty() ? "" : "\n")
                                 + Lang::t ("Ask for another change whenever you like, or press Undo to hear the sound you started from."),
                                 14.0f, false, Theme::text, w);
        }
        else
        {
            const auto& s = plan.steps[(size_t) index];
            const bool done = s.isDone();
            title  = makeLayout (Lang::f ("Step %1 of %2", { juce::String (index + 1), juce::String ((int) plan.steps.size()) })
                                 + juce::String::fromUTF8 ("  \xc2\xb7  ") + Lang::t (s.prm->getName (64)),
                                 13.0f, true, done ? doneColour : todoColour, w);
            action = makeLayout (done ? Lang::t ("Well done, that's it!") : s.instruction(), 17.0f, true, juce::Colours::white, w);
            values = makeLayout (Lang::f ("Now %1     Goal %2", { s.textFor (s.prm->getValue()), s.textFor (s.goal) }), 13.0f, true, Theme::dim, w);
            why    = makeLayout (s.why.get(), 14.0f, false, Theme::text, w);
        }
        height = title.getHeight() + action.getHeight() + values.getHeight() + why.getHeight() + 30.0f;
    }

    void draw (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        auto put = [&] (const juce::TextLayout& l, float gap)
        {
            l.draw (g, area.removeFromTop (l.getHeight()));
            area.removeFromTop (gap);
        };
        put (title, 5.0f);
        put (action, 5.0f);
        put (values, 8.0f);
        put (why, 0.0f);
    }
};
} // namespace

//==============================================================================
LessonOverlay::LessonOverlay()
{
    for (auto* b : { &prevButton, &nextButton, &doButton, &allButton, &endButton })
    {
        addChildComponent (b);
        b->setWantsKeyboardFocus (false);
    }
    prevButton.onClick = [this] { select (current - 1); };
    nextButton.onClick = [this] { select (current + 1); };
    doButton.onClick   = [this] { doItForMe(); };
    allButton.onClick  = [this] { applyAll(); };
    endButton.onClick  = [this] { stop(); if (onEnd) onEnd(); };
    setWantsKeyboardFocus (false);
    setVisible (false);
}

void LessonOverlay::start (Lesson::Plan p)
{
    plan = std::move (p);
    anchors.clear();
    for (const auto& s : plan.steps)
        anchors.push_back (findAnchor ? findAnchor (s.id) : Anchor());

    lastDone = -1;
    waitTicks = 0;
    allDone = false;
    setVisible (true);
    toFront (false);
    select (0);
    startTimerHz (30);
}

void LessonOverlay::stop()
{
    stopTimer();
    plan = {};
    anchors.clear();
    bubble = {};
    setVisible (false);
    if (onProgress) onProgress();
}

void LessonOverlay::select (int step)
{
    if (plan.empty())
        return;
    current = juce::jlimit (0, (int) plan.steps.size() - 1, step);
    allDone = false;
    waitTicks = 0;
    const int page = anchors[(size_t) current].page;
    if (page >= 0 && getPage && showPage && getPage() != page)
        showPage (page);
    refresh();
}

void LessonOverlay::pageChanged()
{
    if (isRunning())
        refresh();
}

int LessonOverlay::pendingOnPage (int page) const
{
    int n = 0;
    for (size_t i = 0; i < plan.steps.size(); ++i)
        if (anchors[i].page == page && ! plan.steps[i].isDone())
            ++n;
    return n;
}

int LessonOverlay::nextPending (int from) const
{
    const int n = (int) plan.steps.size();
    for (int k = 1; k <= n; ++k)
        if (! plan.steps[(size_t) ((from + k) % n)].isDone())
            return (from + k) % n;
    return -1;
}

// The learner can ask to see the move; only this one step's parameter changes.
void LessonOverlay::doItForMe()
{
    if (plan.empty() || allDone)
        return;
    const auto& s = plan.steps[(size_t) current];
    s.prm->beginChangeGesture();
    s.prm->setValueNotifyingHost (s.goal);
    s.prm->endChangeGesture();
    refresh();
}

void LessonOverlay::applyAll()
{
    if (plan.empty() || allDone)
        return;
    for (const auto& s : plan.steps)
    {
        if (s.isDone())
            continue;
        s.prm->beginChangeGesture();
        s.prm->setValueNotifyingHost (s.goal);
        s.prm->endChangeGesture();
    }
    allDone = true;                           // straight to "lesson complete"; the highlights stay to show what moved
    refresh();
}

void LessonOverlay::refresh()
{
    if (plan.empty())
        return;

    // After a step is finished (and the mouse released), pause briefly on "well done", then move on.
    const bool held = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
    if (! allDone && plan.steps[(size_t) current].isDone() && ! held)
    {
        if (++waitTicks > 40)
        {
            const int next = nextPending (current);
            waitTicks = 0;
            if (next < 0)
                allDone = true;
            else
            {
                select (next);
                return;
            }
        }
    }
    else
    {
        waitTicks = 0;
    }
    if (allDone && plan.doneCount() < (int) plan.steps.size())          // moved a knob away again
        allDone = false;

    const int done = plan.doneCount();
    if (done != lastDone)
    {
        lastDone = done;
        if (onProgress) onProgress();
    }
    layoutBubble();
    repaint();
}

juce::Rectangle<int> LessonOverlay::badgeFor (juce::Rectangle<int> a) const
{
    return juce::Rectangle<int> (24, 24).withCentre (a.getTopLeft().translated (5, a.getWidth() > 75 ? 12 : 1));      // inside wide controls, clear of the graph above
}

// Puts the bubble beside its control, where it hides as little of the other lesson controls as possible.
void LessonOverlay::layoutBubble()
{
    const int page = getPage ? getPage() : 0;
    const auto& anchor = anchors[(size_t) current];
    const bool show = allDone || anchor.page == page;
    for (auto* b : { &prevButton, &nextButton, &doButton, &allButton, &endButton })
        b->setVisible (show);
    if (! show)
    {
        bubble = {};
        return;
    }

    const BubbleText text (plan, current, allDone);
    const int h = (int) std::ceil (text.height) + 2 * pad + buttonArea (allDone);
    bubbleAnchor = anchor.page == page ? anchor.bounds : juce::Rectangle<int>();
    const auto area = getLocalBounds().reduced (6).withTrimmedTop (topLimit);

    if (allDone || bubbleAnchor.isEmpty())
    {
        bubbleAnchor = {};
        bubble = juce::Rectangle<int> (bubbleW, h).withCentre (area.getCentre());
    }
    else
    {
        const auto ac = bubbleAnchor.getCentre();
        const juce::Rectangle<int> options[] = {
            { ac.x - bubbleW / 2, bubbleAnchor.getBottom() + tail, bubbleW, h },
            { ac.x - bubbleW / 2, bubbleAnchor.getY() - tail - h, bubbleW, h },
            { bubbleAnchor.getRight() + tail, ac.y - h / 2, bubbleW, h },
            { bubbleAnchor.getX() - tail - bubbleW, ac.y - h / 2, bubbleW, h },
        };
        juce::int64 best = std::numeric_limits<juce::int64>::max();
        for (const auto& o : options)
        {
            const auto r = o.constrainedWithin (area);
            auto overlap = [&r] (juce::Rectangle<int> other)
            {
                const auto i = r.getIntersection (other);
                return (juce::int64) i.getWidth() * i.getHeight();
            };
            juce::int64 cost = overlap (bubbleAnchor.expanded (4)) * 100;
            for (size_t i = 0; i < anchors.size(); ++i)
                if ((int) i != current && anchors[i].page == page)
                    cost += overlap (anchors[i].bounds) * 4;
            if (cost < best) { best = cost; bubble = r; }
        }
    }

    const auto& s = plan.steps[(size_t) current];
    auto row = bubble.reduced (pad).removeFromBottom (buttonH);
    if (allDone)
    {
        prevButton.setVisible (false);
        nextButton.setVisible (false);
        doButton.setVisible (false);
        allButton.setVisible (false);
        endButton.setBounds (row.removeFromRight (100));
    }
    else
    {
        auto step = row.translated (0, -(buttonH + rowGap));
        prevButton.setBounds (step.removeFromLeft (64));   step.removeFromLeft (4);
        nextButton.setBounds (step.removeFromLeft (64));   step.removeFromLeft (4);
        doButton.setBounds (step);
        endButton.setBounds (row.removeFromRight (100));   row.removeFromRight (4);
        allButton.setBounds (row);
        allButton.setEnabled (plan.doneCount() < (int) plan.steps.size());
        prevButton.setEnabled (current > 0);
        nextButton.setEnabled (current + 1 < (int) plan.steps.size());
        doButton.setEnabled (! s.isDone());
    }
}

bool LessonOverlay::hitTest (int x, int y)
{
    if (bubble.contains (x, y))
        return true;
    const int page = getPage ? getPage() : 0;
    for (const auto& a : anchors)
        if (a.page == page && badgeFor (a.bounds).contains (x, y))
            return true;
    return false;
}

void LessonOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (bubble.contains (e.getPosition()))
        return;
    const int page = getPage ? getPage() : 0;
    for (size_t i = 0; i < anchors.size(); ++i)
        if (anchors[i].page == page && badgeFor (anchors[i].bounds).contains (e.getPosition()))
        {
            select ((int) i);
            return;
        }
}

void LessonOverlay::paint (juce::Graphics& g)
{
    if (plan.empty())
        return;

    const int page = getPage ? getPage() : 0;
    const float pulse = 0.5f + 0.5f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.005);

    // rings
    for (size_t i = 0; i < anchors.size(); ++i)
    {
        if (anchors[i].page != page)
            continue;
        const bool done = plan.steps[i].isDone(), active = (int) i == current && ! allDone;
        const auto col = done ? doneColour : todoColour;
        const auto r = anchors[i].bounds.toFloat().reduced (1.0f);
        g.setColour (col.withAlpha (active && ! done ? 0.10f + 0.10f * pulse : 0.06f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (col.withAlpha (active ? 0.65f + 0.35f * pulse : 0.6f));
        g.drawRoundedRectangle (r, 8.0f, active ? 3.0f : 1.6f);
    }

    // bubble
    if (! bubble.isEmpty())
    {
        const auto r = bubble.toFloat();
        const bool done = allDone || plan.steps[(size_t) current].isDone();
        const auto col = done ? doneColour : todoColour;

        juce::Path shape;
        shape.addRoundedRectangle (r, 10.0f);
        if (! bubbleAnchor.isEmpty())
        {
            const auto a = bubbleAnchor.toFloat();
            juce::Path t;
            if (r.getY() >= a.getBottom() || r.getBottom() <= a.getY())
            {
                const bool below = r.getY() >= a.getBottom();
                const float edge = below ? r.getY() + 1.0f : r.getBottom() - 1.0f;
                const float x = juce::jlimit (r.getX() + 22.0f, r.getRight() - 22.0f, a.getCentreX());
                t.addTriangle (x - 11.0f, edge, x + 11.0f, edge, a.getCentreX(), below ? a.getBottom() : a.getY());
            }
            else
            {
                const bool right = r.getX() >= a.getRight();
                const float edge = right ? r.getX() + 1.0f : r.getRight() - 1.0f;
                const float y = juce::jlimit (r.getY() + 22.0f, r.getBottom() - 22.0f, a.getCentreY());
                t.addTriangle (edge, y - 11.0f, edge, y + 11.0f, right ? a.getRight() : a.getX(), a.getCentreY());
            }
            g.setColour (col);
            g.fillPath (t);
        }
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 16, { 0, 4 }).drawForPath (g, shape);
        g.setColour (bubbleBack);
        g.fillPath (shape);
        g.setColour (col);
        g.drawRoundedRectangle (r, 10.0f, 2.0f);

        BubbleText (plan, current, allDone).draw (g, r.reduced ((float) pad).withTrimmedBottom ((float) buttonArea (allDone)));
    }

    // numbers (on top of everything, so they can always be clicked)
    for (size_t i = 0; i < anchors.size(); ++i)
    {
        const auto badge = badgeFor (anchors[i].bounds);
        if (anchors[i].page != page || bubble.intersects (badge))
            continue;
        const bool done = plan.steps[i].isDone();
        g.setColour (done ? doneColour : todoColour);
        g.fillEllipse (badge.toFloat());
        g.setColour (juce::Colours::black);
        g.setFont (textFont (14.0f, true));
        g.drawText (done ? juce::String::fromUTF8 ("\xe2\x9c\x93") : juce::String ((int) i + 1), badge, juce::Justification::centred);
    }
}
