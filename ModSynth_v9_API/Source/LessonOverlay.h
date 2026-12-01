#pragma once
#include "Lesson.h"
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

// Sits on top of the whole interface. Highlights every control in the lesson with a ring and a number, and
// attaches a message bubble to the current one. Clicks outside the bubble and the numbers go through to the knobs.
class LessonOverlay : public juce::Component, private juce::Timer
{
public:
    struct Anchor
    {
        juce::Rectangle<int> bounds;          // in this component's coordinates; empty = no such control
        int page = -1;
    };

    LessonOverlay();

    std::function<Anchor (const juce::String& paramId)> findAnchor;
    std::function<int()>     getPage;
    std::function<void (int)> showPage;
    std::function<void()>    onEnd;           // the user closed the lesson
    std::function<void()>    onProgress;      // the number of finished steps changed

    void start (Lesson::Plan);
    void stop();
    void pageChanged();

    bool isRunning() const                    { return ! plan.empty(); }
    const Lesson::Plan& getPlan() const       { return plan; }
    int  getCurrent() const                   { return current; }
    juce::Rectangle<int> getBubble() const    { return bubble; }
    int  pendingOnPage (int page) const;
    void select (int step);
    void doItForMe();
    void applyAll();                          // makes every remaining move at once
    void refresh();                           // re-reads the parameters (also called by the timer)

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override             { refresh(); }
    void layoutBubble();
    juce::Rectangle<int> badgeFor (juce::Rectangle<int> anchor) const;
    int nextPending (int from) const;

    Lesson::Plan plan;
    std::vector<Anchor> anchors;
    int current = 0, lastDone = -1, waitTicks = 0;
    bool allDone = false;
    juce::Rectangle<int> bubble, bubbleAnchor;
    juce::TextButton prevButton { "Back" }, nextButton { "Next" }, doButton { "Do it for me" }, allButton { "Apply all changes for me" }, endButton { "End lesson" };
};
