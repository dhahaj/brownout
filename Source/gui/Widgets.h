#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LookAndFeel.h"
#include <array>

namespace brn::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Amp knob with its name printed above. The exact value shows underneath while you hover or turn it. */
class Knob : public juce::Component
{
public:
    Knob (APVTS& state, const juce::String& paramID, const juce::String& caption, bool bipolar = false);

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { updateHover(); }
    void mouseExit (const juce::MouseEvent&) override   { updateHover(); }
    void mouseUp (const juce::MouseEvent&) override     { updateHover(); }

    juce::Slider slider;

private:
    void updateHover();

    juce::String caption;
    bool showValue = false;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** Chrome bat-handle toggle switch bound to a bool (or two-choice) parameter. */
class ToggleSwitch : public juce::Button
{
public:
    /** onIsUp: whether the parameter's "on" state puts the handle up. */
    ToggleSwitch (APVTS& state, const juce::String& paramID, const juce::String& caption,
                  const juce::String& upLabel, const juce::String& downLabel, bool onIsUp = true);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String caption, upLabel, downLabel;
    bool onIsUp;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Lit push button bound to a bool parameter (header controls). */
class Toggle : public juce::TextButton
{
public:
    Toggle (APVTS& state, const juce::String& paramID, const juce::String& label, juce::Colour lamp);

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** A rotary switch with a pointer knob and its positions printed round it, bound to a choice parameter.
    Click a position to jump to it, click the knob to turn it a notch, or drag or scroll. */
class RotarySelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    RotarySelector (APVTS& state, const juce::String& paramID, const juce::String& caption);
    ~RotarySelector() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int getIndex() const noexcept { return current; }

private:
    juce::Point<float> hub() const;
    float hubRadius() const;
    float angleFor (int index) const;
    juce::Rectangle<float> legendBounds (int index) const;

    juce::String caption;
    juce::StringArray legends;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int current = 0, dragStart = 0;
    bool dragged = false;
    float wheel = 0.0f;
};

/** Four channel buttons with jewel lamps, bound to the Channel parameter. */
class ChannelSelector : public juce::Component
{
public:
    ChannelSelector (APVTS& state, const juce::String& paramID);
    ~ChannelSelector() override;

    void resized() override;
    int getChannel() const noexcept { return current; }
    /** One line per channel, shown when you hover over its lamp. */
    void setDescriptions (const juce::StringArray&);

private:
    class Lamp : public juce::Button
    {
    public:
        Lamp (const juce::String& name, int index);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        int index;
    };

    juce::OwnedArray<Lamp> lamps;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int current = 2;
};

/** Small vertical LED peak meter. */
class LedMeter : public juce::Component
{
public:
    /** Feed the linear peak since the last call (from the editor's timer). */
    void push (float peak);
    void paint (juce::Graphics&) override;

private:
    float level = 0.0f, hold = 0.0f;
    int holdTicks = 0;
};

/** A pilot lamp. */
class JewelLamp : public juce::Component
{
public:
    explicit JewelLamp (juce::Colour c) : colour (c) {}
    void setLit (float amount);
    void paint (juce::Graphics&) override;

private:
    juce::Colour colour;
    float lit = 1.0f;
};

/** What the valve bay shows, read from the engine's meters. */
struct BayState
{
    std::array<float, 4> stage {};   // preamp triode activity
    int numStages = 2;
    float drive = 0.0f;              // power section drive
    float heat = 0.0f;               // power valve plate dissipation (slow), 1 = a normal idle
    float supply = 1.0f;             // B+ relative to nominal
    bool standby = false, silicon = false, hotBias = false;
    juce::String powerType { "EL34" };
};

/** The view through the back of the chassis: preamp valves, phase inverter, power valves and
    rectifier, all glowing with what they are doing. Plates turn red when you push hot valves hard. */
class ValveBay : public juce::Component
{
public:
    void setState (const BayState&);
    void paint (juce::Graphics&) override;
    void resized() override { backPanel = {}; }

private:
    struct Glow { float heater = 0.0f, a = 0.0f, b = 0.0f, red = 0.0f; };
    void paintValve (juce::Graphics&, juce::Rectangle<float> r, const Glow&, bool isPower, bool dual,
                     const juce::String& label, const juce::String& type) const;
    void paintDiodes (juce::Graphics&, juce::Rectangle<float> r) const;
    void paintTransformer (juce::Graphics&, juce::Rectangle<float> r, const juce::String& name, const juce::String& rating) const;
    void paintCapacitor (juce::Graphics&, juce::Rectangle<float> r) const;

    BayState st;
    Glow v1, v2, inverter, power, rect;
    juce::Image backPanel;
    juce::Random rng;
};

/** Needle meter for the B+ supply, in volts. Sags while you play and dives in standby. */
class BPlusMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setSupply (float relative);
    void paint (juce::Graphics&) override;

private:
    float volts = nominalVolts;
    static constexpr float nominalVolts = 460.0f;
};
} // namespace brn::ui
