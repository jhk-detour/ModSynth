#pragma once
#include "PluginProcessor.h"
#include "Presets.h"
#include "FxDsp.h"
#include "UserPresets.h"
#include "Lang.h"
#include <functional>

#ifndef MODSYNTH_AI_API
 #define MODSYNTH_AI_API 0
#endif

// Text-to-preset: builds the instructions Claude needs (parameter list with ranges, signal flow, examples),
// and applies the JSON patch that comes back.
//   * the API build sends the prompt to the Anthropic API itself
//   * the paste build copies the prompt to the clipboard and applies JSON pasted back from the clipboard
namespace AiPreset
{
// parameters that are not part of a "sound" (never sent to Claude, never changed by it)
inline bool isExcluded (const juce::String& id)
{
    static const juce::StringArray skip { "tempo", "gain", "mpe", "mpeRange", "bendRange" };
    return skip.contains (id);
}

inline juce::String unitHint (const juce::String& id)
{
    if (id == "cutoff" || id == "f2Cutoff" || id == "eqMidFreq")                      return " [Hz]";
    if (id == "lfoRate" || id == "lfo2Rate" || id == "chRate" || id == "phRate")      return " [Hz, used when its sync is Free]";
    static const juce::StringArray seconds { "attack", "decay", "release", "mAttack", "mDecay", "mRelease",
                                             "e2Attack", "e2Decay", "e2Release" };
    if (seconds.contains (id))                                                        return " [seconds]";
    if (id == "detune" || id == "detune3" || id == "uniDetune" || id == "tune")                          return " [cents]";
    if (id == "dlTime" || id == "glide")                                              return " [ms]";
    if (id.startsWith ("eq") && id != "eqMidFreq")                                    return " [dB]";
    if (id == "resonance" || id == "f2Res")                                           return " [Q]";
    if (id == "root1" || id == "root2" || id == "root3")                                               return " [MIDI note]";
    return {};
}

inline juce::String fmtNumber (double v)
{
    return juce::String (v, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
}

inline juce::String jsonText (const juce::var& v)
{
    if (auto* o = v.getDynamicObject())
    {
        juce::String t = "{";
        bool first = true;
        for (const auto& nv : o->getProperties())
        {
            t << (first ? "" : ", ") << "\"" << juce::JSON::escapeString (nv.name.toString()) << "\": " << jsonText (nv.value);
            first = false;
        }
        return t + "}";
    }
    if (auto* arr = v.getArray())
    {
        juce::String t = "[";
        for (int i = 0; i < arr->size(); ++i)
            t << (i ? ", " : "") << jsonText ((*arr)[i]);
        return t + "]";
    }
    if (v.isBool())   return (bool) v ? "true" : "false";
    if (v.isInt() || v.isInt64()) return juce::String ((juce::int64) v);
    if (v.isDouble()) return fmtNumber ((double) v);
    if (v.isString()) return "\"" + juce::JSON::escapeString (v.toString()) + "\"";
    return "null";
}

inline juce::String buildSchema (juce::AudioProcessorValueTreeState& apvts)
{
    juce::String out;
    bool seqDone = false;

    for (auto* prm : apvts.processor.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (r == nullptr)
            continue;

        const juce::String id = r->getParameterID();
        if (isExcluded (id))
            continue;

        if (id.startsWith ("seqOn") || id.startsWith ("seqPitch"))
        {
            if (! seqDone)
            {
                out << "seqOn1..seqOn16 | sequencer step on (true) / rest (false) | bool, default true\n"
                    << "seqPitch1..seqPitch16 | sequencer step pitch in semitones | int -24..24, default 0 "
                       "(only used when arpMode is Sequencer)\n";
                seqDone = true;
            }
            continue;
        }

        out << id << " | " << r->getName (64) << " | ";

        const auto range = r->getNormalisableRange();
        const double def = r->convertFrom0to1 (r->getDefaultValue());

        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (r))
        {
            out << "choice, default " << (int) def << ": ";
            for (int i = 0; i < c->choices.size(); ++i)
                out << (i ? ", " : "") << i << "=" << c->choices[i];
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (r) != nullptr)
        {
            out << "bool, default " << (def > 0.5 ? "true" : "false");
        }
        else if (dynamic_cast<juce::AudioParameterInt*> (r) != nullptr)
        {
            out << "int " << (int) range.start << ".." << (int) range.end << ", default " << (int) def << unitHint (id);
        }
        else
        {
            out << "float " << fmtNumber (range.start) << ".." << fmtNumber (range.end)
                << ", default " << fmtNumber (def) << unitHint (id);
        }
        out << "\n";
    }
    return out;
}

inline juce::var presetToJson (const PresetDef& d)
{
    auto* params = new juce::DynamicObject();
    for (const auto& kv : d.values)
        if (! isExcluded (juce::String (kv.first)))          // e.g. "gain": not in the schema, so not in the examples
            params->setProperty (kv.first, (double) kv.second);
    auto* root = new juce::DynamicObject();
    root->setProperty ("name", juce::String (d.name));
    root->setProperty ("params", juce::var (params));
    return juce::var (root);
}

// How the synth works plus the parameter list: shared by preset generation and lessons.
inline juce::String synthGuide (juce::AudioProcessorValueTreeState& apvts)
{
    juce::String t;
    t << "HOW THE SYNTH WORKS\n"
         "Signal flow: three oscillators (wave/wave2/wave3: Sine, Saw, Square, Triangle, or one of the built-in wavetables \"WT ...\" "
         "(choice index 7 and up); never use Wavetable, Sample or One-shot, which need loaded files, nor LFO shape Custom, which needs a drawn shape) "
         "+ noise -> unison stack (uniVoices detuned copies) -> filter 1 (fType) -> optional filter 2 (f2Type) -> amp envelope "
         "(attack/decay/sustain/release) -> effects chain (Distortion, Chorus, Phaser, EQ, Delay, Reverb; each is silent while its mix is 0) -> output.\n"
         "- Osc 2 is tuned by octave2 and detune relative to osc 1; mix balances them (0 = only osc 1, 1 = only osc 2). "
         "Osc 3 is added on top of that blend at level3 (0 = silent, the default), with its own octave3 and detune3: "
         "use it as a sub, an extra octave, a third layer or a contrasting texture whenever it helps.\n"
         "- Built-in wavetables have 32 frames; pos1/pos2/pos3 (0..1) picks the frame, and modulating it (targets 3, 4 and 16: an LFO, the mod "
         "envelope or the matrix) morphs the timbre over time. Use them for variety instead of always picking Saw/Square. What they sound like, "
         "frame 0 -> last frame: WT Saw Sweep (sine -> bright saw), WT Resonant Peak (a resonant peak sweeping up, acid/growl), "
         "WT Pulse Width (square -> thin pulse), WT Square-Saw (hollow -> full), WT Vowels (a, e, i, o, u formants: choir, talking), "
         "WT Organ (drawbar registrations: sine -> full organ), WT Reed (clarinet -> oboe), WT Glass Bell (shimmering partials, bells, glass), "
         "WT FM Electric (clean -> bright tines, e-piano, mallets), WT FM Metal (clean -> clangorous metal), WT Hard Sync (classic sync sweep lead), "
         "WT Wavefold (sine -> heavily folded, west-coast), WT Digital Grit (random harsh spectra, noisy/industrial), "
         "WT Moving Partial (sine plus a partial that climbs, ghostly), WT Comb (full -> hollow spaced harmonics), WT Crushed (bit-crushed sine -> clean). "
         "The brightest ones (Hard Sync, FM Metal, Wavefold, Digital Grit) can alias on very high notes, so pair them with a low-pass filter.\n"
         "- Cutoff is in Hz and strongly skewed: 200-800 is dark, 1000-3000 mellow, 5000+ bright. Resonance (Q) above ~4 is squelchy.\n"
         "- LFO 1 has two routes (lfoTarget1/lfoAmt1 and lfoTarget2/lfoAmt2); the mod envelope has one route (mTarget/mAmt); "
         "LFO 2 and Env 2 are only used through the 6-slot modulation matrix (mx1Src/mx1Dst/mx1Amt ... mx6...). "
         "Target numbers: 0 Off, 1 Osc1 Pitch, 2 Osc2 Pitch, 3 Osc1 WT Pos, 4 Osc2 WT Pos, 5 Osc1 Level, 6 Osc2 Level, 7 Cutoff, 8 Resonance, 9 Amp, "
         "10 Noise Level, 11 Filter2 Cutoff, 12 Unison Detune, 13 Pitch (all), 14 Pan, 15 Osc3 Pitch, 16 Osc3 WT Pos, 17 Osc3 Level "
         "(mwTarget has its own numbering: give its option text). Amounts are -1..1; pitch routes are +/-1 octave at 100% "
         "(vibrato needs tiny amounts such as 0.02), cutoff routes are +/-4 octaves at 100%.\n"
         "- LFO and delay sync: 0 = free running (uses the rate / time parameter); other values lock to the tempo.\n"
         "- The mod wheel (mwTarget/mwAmt) and the matrix are good for expressive sounds; velocity can drive cutoff.\n"
         "- Use the arpeggiator/sequencer (arpMode) only when the user asks for an arp, sequence or pattern.\n"
         "- Keep levels sensible: keep reverb/delay mixes below ~0.5 unless the sound is meant to be washed out, "
         "and use sustain > 0 for sounds that should hold while a key is down.\n"
         "- Make bold choices that match the description (timbre, movement, space), not a generic default patch.\n\n"
         "PARAMETERS (id | name | type, range, default)\n"
      << buildSchema (apvts);
    return t;
}

inline juce::String systemText (juce::AudioProcessorValueTreeState& apvts)
{
    juce::String t;
    t << "You are the sound designer built into a synthesizer plugin called ModSynth. The user describes a sound in words; "
         "you answer with ONE JSON object that sets the synth's parameters. Reply with the JSON only: no prose, no explanation. "
         "The description may be in any language; always answer in English JSON with an English preset name.\n\n"
         "OUTPUT FORMAT\n"
         "{\"name\": \"<short preset name>\", \"params\": {\"<id>\": <value>, ...}, \"fxOrder\": [\"Distortion\", \"Chorus\", ...]}\n"
         "- Use only the ids listed below. Values must stay inside the stated ranges.\n"
         "- Choice parameters: give the option text (for example \"LP 24\") or its index number.\n"
         "- Bool parameters: true or false. Parameters you leave out are set to their default (the patch starts from the init sound), "
         "unless the request says it is an edit of the current patch.\n"
         "- \"fxOrder\" is optional: the order of the effect chain (Distortion, Chorus, Phaser, EQ, Delay, Reverb). Effects you leave out "
         "keep their default order after the ones you list.\n\n"
         "\n"
      << synthGuide (apvts)
      << "\nEXAMPLES of valid output\n";


    for (const char* wanted : { "Bass - Acid", "Pad - Supersaw" })
        for (const auto& d : presetList())
            if (juce::String (d.name) == wanted)
                t << jsonText (presetToJson (d)) << "\n";

    return t;
}

// The current patch as JSON, for "edit the current sound" requests.
inline juce::String currentPatchJson (juce::AudioProcessorValueTreeState& apvts)
{
    auto* params = new juce::DynamicObject();
    for (auto* prm : apvts.processor.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (r == nullptr || isExcluded (r->getParameterID()))
            continue;

        const juce::String id = r->getParameterID();
        const double real = r->convertFrom0to1 (r->getValue());

        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (r))
            params->setProperty (id, c->choices[juce::jlimit (0, c->choices.size() - 1, (int) std::lround (real))]);
        else if (dynamic_cast<juce::AudioParameterBool*> (r) != nullptr)
            params->setProperty (id, real > 0.5);
        else if (dynamic_cast<juce::AudioParameterInt*> (r) != nullptr)
            params->setProperty (id, (int) std::lround (real));
        else
            params->setProperty (id, std::round (real * 1000.0) / 1000.0);
    }
    return jsonText (juce::var (params));
}

inline juce::String userText (juce::AudioProcessorValueTreeState& apvts, const juce::String& description, bool editCurrent)
{
    juce::String t;
    if (editCurrent)
    {
        t << "EDIT REQUEST. Change the current patch as described. Return ONLY the parameters you want to change "
             "(everything else stays as it is).\nCurrent patch:\n" << currentPatchJson (apvts) << "\n\n";
    }
    t << "Sound description: " << description.trim();
    return t;
}

// Everything in one block of text, for pasting into a Claude conversation.
inline juce::String fullPrompt (juce::AudioProcessorValueTreeState& apvts, const juce::String& description, bool editCurrent)
{
    return systemText (apvts) + "\n----\n" + userText (apvts, description, editCurrent)
         + "\n\nReply with the JSON object only.";
}

//==============================================================================
// Reads one JSON value for a parameter (option text or index, true/false, number) into real units.
inline bool parseValue (juce::RangedAudioParameter& prm, const juce::var& val, double& real)
{
    if (! (val.isString() || val.isBool() || val.isInt() || val.isInt64() || val.isDouble()))
        return false;

    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&prm))
    {
        if (val.isString())
        {
            const auto s = val.toString().trim();
            int idx = c->choices.indexOf (s, true);
            if (idx < 0 && s.isNotEmpty() && s.containsOnly ("0123456789"))
                idx = s.getIntValue();
            real = idx;
        }
        else
            real = (double) val;
        return real >= 0.0 && real < (double) c->choices.size();
    }

    if (dynamic_cast<juce::AudioParameterBool*> (&prm) != nullptr)
    {
        const auto s = val.toString().trim().toLowerCase();
        real = val.isString() ? ((s == "true" || s == "on" || s == "1") ? 1.0 : 0.0)
                              : ((double) val > 0.5 ? 1.0 : 0.0);
        return true;
    }

    if (val.isString() && ! val.toString().containsAnyOf ("0123456789"))
        return false;
    real = val.isString() ? val.toString().trim().getDoubleValue() : (double) val;
    return std::isfinite (real);
}

// Applies a JSON reply. 'reset' starts from the init sound; false applies on top of the current patch.
inline bool applyJson (ModSynthAudioProcessor& proc, const juce::String& text, bool reset,
                       juce::String& presetName, juce::String& message)
{
    const int a = text.indexOfChar ('{');
    const int b = text.lastIndexOfChar ('}');
    if (a < 0 || b <= a)
    {
        message = "No JSON object found in the text.";
        return false;
    }

    const juce::var v = juce::JSON::parse (text.substring (a, b + 1));
    if (! v.isObject())
    {
        message = "The text is not valid JSON.";
        return false;
    }

    const juce::var params = v.hasProperty ("params") ? v["params"] : v;
    auto* obj = params.getDynamicObject();
    if (obj == nullptr)
    {
        message = "The JSON has no \"params\" object.";
        return false;
    }

    if (reset)
        proc.resetToDefaults();

    int applied = 0, ignored = 0;
    for (const auto& nv : obj->getProperties())
    {
        const juce::String id = nv.name.toString();
        auto* prm = proc.apvts.getParameter (id);
        if (prm == nullptr || isExcluded (id))
        {
            ++ignored;
            continue;
        }

        double real = 0.0;
        if (! parseValue (*prm, nv.value, real))
        {
            ++ignored;
            continue;
        }

        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) real));
        ++applied;
    }

    // effect order
    if (v.hasProperty ("fxOrder") && v["fxOrder"].isArray())
    {
        std::vector<int> order;
        auto* arr = v["fxOrder"].getArray();
        for (const auto& e : *arr)
        {
            int idx = -1;
            if (e.isString())
            {
                for (int i = 0; i < 6; ++i)
                    if (e.toString().trim().equalsIgnoreCase (FxInfo::names[i]))
                        idx = i;
            }
            else if ((int) e >= 0 && (int) e < 6)
                idx = (int) e;

            if (idx >= 0 && std::find (order.begin(), order.end(), idx) == order.end())
                order.push_back (idx);
        }
        for (int i = 0; i < 6; ++i)
            if (std::find (order.begin(), order.end(), i) == order.end())
                order.push_back (i);

        std::array<int, 6> o {};
        for (size_t i = 0; i < 6; ++i)
            o[i] = order[i];
        proc.setFxOrder (o);
    }

    presetName = v["name"].toString().trim();
    const juce::String shownName = presetName.isNotEmpty() ? presetName : juce::String ("-");
    message = ignored > 0 ? Lang::f ("Applied \"%1\" (%2 parameters, %3 ignored)", { shownName, juce::String (applied), juce::String (ignored) })
                          : Lang::f ("Applied \"%1\" (%2 parameters)", { shownName, juce::String (applied) });
    return applied > 0;
}

//==============================================================================
#if MODSYNTH_AI_API
struct Settings
{
    juce::String apiKey;
    juce::String model { "claude-sonnet-5-5" };

    static juce::File file() { return UserPresets::appFolder().getChildFile ("settings.xml"); }

    static Settings load()
    {
        Settings s;
        if (auto xml = juce::XmlDocument::parse (file()))
        {
            s.apiKey = xml->getStringAttribute ("apiKey");
            const auto m = xml->getStringAttribute ("model");
            if (m.isNotEmpty())
                s.model = m;
        }
        return s;
    }

    void save() const
    {
        juce::XmlElement xml ("Settings");
        xml.setAttribute ("apiKey", apiKey);
        xml.setAttribute ("model", model);
        file().replaceWithText (xml.toString());
    }
};

// One request at a time, on a background thread. The callback runs on the message thread.
class AiClient : private juce::Thread
{
public:
    struct Result
    {
        bool ok = false;
        juce::String text, error;
    };

    AiClient() : juce::Thread ("ModSynth AI request") {}
    ~AiClient() override { stopThread (2000); }

    bool busy() const { return isThreadRunning(); }

    void request (const juce::String& key, const juce::String& model, const juce::String& system,
                  const juce::String& user, std::function<void (Result)> done)
    {
        if (isThreadRunning())
            return;
        apiKey = key;
        modelName = model;
        systemPrompt = system;
        userPrompt = user;
        callback = std::move (done);
        startThread();
    }

private:
    void run() override
    {
        const Result r = perform();
        auto cb = callback;
        juce::MessageManager::callAsync ([cb, r] { if (cb) cb (r); });
    }

    Result perform()
    {
        Result r;

        auto* root = new juce::DynamicObject();
        root->setProperty ("model", modelName);
        root->setProperty ("max_tokens", 16000);
        root->setProperty ("system", systemPrompt);
        auto* msg = new juce::DynamicObject();
        msg->setProperty ("role", "user");
        msg->setProperty ("content", userPrompt);
        juce::Array<juce::var> msgs;
        msgs.add (juce::var (msg));
        root->setProperty ("messages", msgs);
        const juce::String body = jsonText (juce::var (root));

        int status = 0;
        const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                 .withExtraHeaders ("x-api-key: " + apiKey + "\nanthropic-version: 2023-06-01\ncontent-type: application/json")
                                 .withConnectionTimeoutMs (300000)
                                 .withHttpRequestCmd ("POST")
                                 .withStatusCode (&status);

        auto stream = juce::URL ("https://api.anthropic.com/v1/messages").withPOSTData (body).createInputStream (options);
        if (stream == nullptr)
        {
            r.error = "Could not reach api.anthropic.com. Check your internet connection.";
            return r;
        }

        const juce::String reply = stream->readEntireStreamAsString();
        const juce::var json = juce::JSON::parse (reply);

        if (status != 200)
        {
            const auto detail = json["error"]["message"].toString();
            r.error = "API error " + juce::String (status) + ": "
                    + (detail.isNotEmpty() ? detail : reply.substring (0, 200));
            return r;
        }

        return parseReply (json);
    }

    // The reply is a list of blocks. Thinking blocks can come before the text, so collect every text block.
    static Result parseReply (const juce::var& json)
    {
        Result r;
        if (const auto* blocks = json["content"].getArray())
            for (const auto& block : *blocks)
                if (block["type"].toString() == "text")
                    r.text << block["text"].toString();

        const auto stop = json["stop_reason"].toString();
        if (stop == "max_tokens")
            r.error = "The reply was cut off before it finished. Try again or simplify the description.";
        else if (stop == "refusal")
            r.error = "Claude declined this request. Try rewording the description.";
        else if (r.text.trim().isEmpty())
            r.error = "The reply contained no text (stop reason: " + (stop.isNotEmpty() ? stop : juce::String ("unknown")) + ").";

        r.ok = r.error.isEmpty();
        return r;
    }

    juce::String apiKey, modelName, systemPrompt, userPrompt;
    std::function<void (Result)> callback;
};
#endif
} // namespace AiPreset
