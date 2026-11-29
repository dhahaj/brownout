#include "Parameters.h"
#include "dsp/Amp.h"

namespace brn
{
using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using FA  = juce::AudioParameterFloatAttributes;
using BA  = juce::AudioParameterBoolAttributes;

juce::StringArray voicingNames()
{
    juce::StringArray s;
    for (int i = 0; i < kNumVoicings; ++i)
        s.add (ampVoicing (i).name);
    return s;
}

juce::StringArray tubeNames()
{
    juce::StringArray s { "Stock" };
    for (int i = 0; i < kNumPowerTubes; ++i)
        s.add (powerTube (i).name);
    return s;
}

namespace
{
    constexpr int version = 1;

    juce::ParameterID id (const char* name) { return { name, version }; }

    // Amp knobs read 0 to 10, like the real thing.
    juce::String dial (float v, int)  { return juce::String (v, 1); }
    juce::String pct (float v, int)   { return juce::String (juce::roundToInt (v)) + "%"; }
    juce::String db (float v, int)
    {
        const auto r = std::abs (v) < 0.05f ? 0.0f : v;
        return (r > 0 ? "+" : "") + juce::String (r, 1) + " dB";
    }

    float parseNumber (const juce::String& text)
    {
        return text.trim().retainCharacters ("0123456789.-+").getFloatValue();
    }

    std::unique_ptr<APF> makeFloat (const char* name, const juce::String& label, juce::NormalisableRange<float> range,
                                    float def, juce::String (*toText) (float, int), const juce::String& unit = {})
    {
        return std::make_unique<APF> (id (name), label, range, def,
                                      FA().withStringFromValueFunction (toText)
                                          .withValueFromStringFunction ([] (const juce::String& t) { return parseNumber (t); })
                                          .withLabel (unit));
    }

    std::unique_ptr<APF> makeDial (const char* name, const juce::String& label, float def)
    {
        return makeFloat (name, label, { 0.0f, 10.0f, 0.01f }, def, dial);
    }

    std::unique_ptr<APB> makeBool (const char* name, const juce::String& label, bool def, bool automatable = true)
    {
        return std::make_unique<APB> (id (name), label, def, BA().withAutomatable (automatable));
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Front panel, in signal-flow order
    layout.add (makeFloat (pid::inTrim, "Input", { -18.0f, 18.0f, 0.01f }, 0.0f, db, "dB"));
    layout.add (std::make_unique<APC> (id (pid::voicing), "Channel", voicingNames(), 2));
    layout.add (makeBool (pid::bright, "Bright", false));
    layout.add (makeBool (pid::tight, "Tight", false));
    layout.add (makeDial (pid::gain, "Gain", 5.0f));
    layout.add (makeDial (pid::bass, "Bass", 5.0f));
    layout.add (makeDial (pid::mid, "Middle", 5.0f));
    layout.add (makeDial (pid::treble, "Treble", 5.0f));
    layout.add (makeDial (pid::presence, "Presence", 5.0f));
    layout.add (makeDial (pid::depth, "Depth", 3.0f));
    layout.add (makeDial (pid::master, "Master", 5.0f));

    // Back panel: the power section
    layout.add (std::make_unique<APC> (id (pid::tube), "Power Valves", tubeNames(), 0));
    layout.add (std::make_unique<APC> (id (pid::rectifier), "Rectifier", juce::StringArray { "Valve", "Silicon" }, 0));
    layout.add (makeFloat (pid::bias, "Bias", { 0.0f, 100.0f, 0.01f }, 50.0f, pct, "%"));

    // Studio side
    layout.add (makeFloat (pid::outGain, "Output", { -24.0f, 24.0f, 0.01f }, 0.0f, db, "dB"));
    layout.add (makeBool (pid::standby, "Standby", false));
    layout.add (makeBool (pid::hq, "HQ Mode", false, false));
    layout.add (makeBool (pid::bypass, "Bypass", false));

    return layout;
}
} // namespace brn
