#pragma once
#include "AiPreset.h"
#include <cmath>
#include <vector>

// Guided lessons: the user asks for a change ("darker, slower attack"), Claude answers with a list of steps
// (parameter, goal, reason) and the USER makes the changes. Nothing here changes a parameter by itself.
namespace Lesson
{
constexpr int maxSteps = 6;

// Text Claude writes in both languages, so a lesson follows the language switch like the rest of the interface.
struct Bilingual
{
    juce::String en, ko;

    juce::String get() const
    {
        const auto& wanted = Lang::korean() ? ko : en;
        return wanted.isNotEmpty() ? wanted : (Lang::korean() ? en : ko);
    }

    // {"en": ..., "ko": ...}, or a plain string (older replies), which is used for both
    static Bilingual from (const juce::var& v)
    {
        auto clean = [] (const juce::var& s) { return s.isString() ? s.toString().trim().substring (0, 320) : juce::String(); };
        if (v.isObject())
            return { clean (v["en"]), clean (v["ko"]) };
        return { clean (v), clean (v) };
    }
};

struct Step
{
    juce::RangedAudioParameter* prm = nullptr;
    juce::String id;
    Bilingual why;
    float start = 0.0f, goal = 0.0f;                  // normalised 0..1

    bool isDiscrete() const
    {
        return dynamic_cast<juce::AudioParameterChoice*> (prm) != nullptr
            || dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr
            || dynamic_cast<juce::AudioParameterInt*> (prm) != nullptr;
    }

    // How close counts as "there". Small moves (a touch of vibrato, say) get a tighter tolerance.
    float tolerance() const { return juce::jmax (0.004f, juce::jmin (0.03f, 0.25f * std::abs (goal - start))); }

    bool isDone() const
    {
        const float now = prm->getValue();
        if (isDiscrete())
            return std::lround (prm->convertFrom0to1 (now)) == std::lround (prm->convertFrom0to1 (goal));
        return std::abs (now - goal) <= tolerance();
    }

    juce::String textFor (float normalised) const
    {
        if (dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr)
            return Lang::t (normalised > 0.5f ? "On" : "Off");
        return Lang::t (prm->getText (normalised, 64));
    }

    bool needsUp() const { return goal > prm->getValue(); }

    // What to do right now, worked out from the live value (so it flips if the user overshoots).
    juce::String instruction() const
    {
        const auto target = textFor (goal);
        if (dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr)
            return Lang::t (goal > 0.5f ? "Switch it on" : "Switch it off");
        if (dynamic_cast<juce::AudioParameterChoice*> (prm) != nullptr)
            return Lang::f ("Change it to \"%1\"", { target });
        return Lang::f (needsUp() ? "Turn it up to %1" : "Turn it down to %1", { target });
    }
};

struct Plan
{
    Bilingual summary;
    std::vector<Step> steps;

    bool empty() const { return steps.empty(); }
    int doneCount() const
    {
        int n = 0;
        for (const auto& s : steps) n += s.isDone() ? 1 : 0;
        return n;
    }
};

//==============================================================================
inline juce::String systemText (juce::AudioProcessorValueTreeState& apvts)
{
    juce::String t;
    t << "You are a patient sound design teacher built into a synthesizer plugin called ModSynth. The student has a patch and asks "
         "for a change to its sound. Do not make the change for them: plan the few parameter moves that achieve it, and explain each one. "
         "The plugin highlights each control, shows your explanation in a bubble next to it, and the student makes the move. "
         "Reply with ONE JSON object only, no other text.\n\n"
         "OUTPUT FORMAT\n"
         "{\"summary\": {\"en\": \"<one sentence in English: the idea behind this change>\", \"ko\": \"<the same in Korean>\"}, \"steps\": "
         "[{\"param\": \"<id>\", \"to\": <goal value>, "
         "\"why\": {\"en\": \"<explanation in English>\", \"ko\": \"<the same explanation in Korean>\"}}, ...]}\n"
         "- 1 to " << maxSteps << " steps. Use the fewest that clearly achieve the request, the most important first. Each parameter at most once.\n"
         "- \"to\" is the value the parameter should END at, inside its range, and audibly different from its current value. "
         "Choice parameters: the option text. Bool parameters: true or false. Other parameters: a number.\n"
         "- Make sure every step is audible in this patch: if a move only matters when another parameter is on or above zero "
         "(an effect's mix, an amount, level3), include that parameter as a step as well.\n"
         "- \"why\": one or two short sentences, at most 200 characters per language, for a beginner: what this control does, and why moving it this way "
         "gives what they asked for. Plain words; explain any jargon. Do not repeat the numeric value (the plugin shows it).\n"
         "- Every summary and every why must have BOTH \"en\" (English) and \"ko\" (Korean), whatever language the request is in. "
         "Write the Korean naturally for a Korean beginner, in a friendly polite style ending in -yo; do not translate word for word. "
         "Keep ids and option texts exactly as listed, in English.\n\n"
      << AiPreset::synthGuide (apvts);
    return t;
}

inline juce::String userText (juce::AudioProcessorValueTreeState& apvts, const juce::String& soundDescription,
                              const juce::StringArray& earlierRequests, const juce::String& request)
{
    juce::String t;
    if (soundDescription.isNotEmpty())
        t << "The patch was made from this description: " << soundDescription << "\n";
    if (! earlierRequests.isEmpty())
        t << "Earlier changes the student worked on, oldest first: " << earlierRequests.joinIntoString ("; ") << "\n";
    t << "Current patch:\n" << AiPreset::currentPatchJson (apvts) << "\n\nThe student asks: " << request.trim()
      << "\n\nRemember: both \"en\" and \"ko\" for summary and for every why.";
    return t;
}

// Everything in one block of text, for pasting into a Claude conversation.
inline juce::String fullPrompt (juce::AudioProcessorValueTreeState& apvts, const juce::String& soundDescription,
                                const juce::StringArray& earlierRequests, const juce::String& request)
{
    return systemText (apvts) + "\n----\n" + userText (apvts, soundDescription, earlierRequests, request)
         + "\n\nReply with the JSON object only.";
}

// True if the text holds a lesson (a "steps" list) rather than a whole sound.
inline bool looksLikeLesson (const juce::String& text)
{
    const int a = text.indexOfChar ('{');
    const int b = text.lastIndexOfChar ('}');
    return a >= 0 && b > a && juce::JSON::parse (text.substring (a, b + 1)).hasProperty ("steps");
}

// File-based sources cannot be reached with the control alone, so they are never a goal.
inline bool needsLoadedFile (const juce::String& id, double real)
{
    const int v = (int) std::lround (real);
    if (id == "wave" || id == "wave2" || id == "wave3")  return v >= 4 && v <= 6;
    if (id == "lfoShape")                                return v == 6;
    return false;
}

// Reads Claude's reply. Steps that are unknown, out of scope, repeated or already satisfied are left out.
inline bool parse (ModSynthAudioProcessor& proc, const juce::String& text, Plan& plan, juce::String& message)
{
    plan = {};
    const int a = text.indexOfChar ('{');
    const int b = text.lastIndexOfChar ('}');
    const juce::var v = (a >= 0 && b > a) ? juce::JSON::parse (text.substring (a, b + 1)) : juce::var();
    const auto* steps = v.isObject() ? v["steps"].getArray() : nullptr;
    if (steps == nullptr)
    {
        message = "Claude's reply could not be read as a lesson. Please try again.";
        return false;
    }

    plan.summary = Bilingual::from (v["summary"]);
    juce::StringArray seen;

    for (const auto& item : *steps)
    {
        if (! item.isObject() || (int) plan.steps.size() >= maxSteps)
            continue;

        Step s;
        s.id = item["param"].toString().trim();
        s.prm = proc.apvts.getParameter (s.id);
        double real = 0.0;
        if (s.prm == nullptr || AiPreset::isExcluded (s.id) || seen.contains (s.id)
            || ! AiPreset::parseValue (*s.prm, item["to"], real) || needsLoadedFile (s.id, real))
            continue;

        const auto range = s.prm->getNormalisableRange();
        s.goal  = s.prm->convertTo0to1 (juce::jlimit (range.start, range.end, (float) real));
        s.start = s.prm->getValue();
        s.why   = Bilingual::from (item["why"]);
        if (s.isDone())
            continue;

        seen.add (s.id);
        plan.steps.push_back (s);
    }

    if (plan.empty())
    {
        message = "Claude had no changes to suggest for this sound. Try describing the change differently.";
        return false;
    }
    return true;
}
} // namespace Lesson
