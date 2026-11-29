#pragma once

#include "PluginProcessor.h"
#include "gui/LookAndFeel.h"
#include "gui/Widgets.h"

class BrownoutEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BrownoutEditor (BrownoutProcessor&);
    ~BrownoutEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1120;
    static constexpr int designHeight = 540;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void refreshChannelInfo (int channel);

    /** Everything is laid out at the design size inside this, then scaled as a whole. */
    struct Content : public juce::Component
    {
        void paint (juce::Graphics&) override;
        void resized() override;

        juce::Image tolex;           // cached vinyl covering texture
        float logoGlow = 1.0f;       // the logo is lit from the B+, so it browns out too
        juce::String blurb;
        juce::Colour lamp;
    };

    BrownoutProcessor& proc;
    brn::ui::BrownoutLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    Content content;

    // Header
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::ComboBox presetBox;
    brn::ui::Toggle hq, bypass;

    // Through the back of the chassis
    brn::ui::ValveBay bay;
    brn::ui::BPlusMeter bplus;

    // Faceplate
    brn::ui::ChannelSelector channel;
    brn::ui::ToggleSwitch bright, tight, rectifier, standby;
    brn::ui::Choice valves;
    brn::ui::Knob inTrim, gain, bass, mid, treble, presence, depth, master, bias, outGain;
    brn::ui::LedMeter inMeter, outMeter;
    brn::ui::JewelLamp pilot;

    bool constructed = false;
    int lastProgram = -1, lastChannel = -1;
    float supplyShown = 1.0f, logoTarget = 1.0f;
    juce::Random flicker;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrownoutEditor)
};
