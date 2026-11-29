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

    /** The cabinet: everything is laid out at the design size inside this, then scaled as a whole.
        The vinyl, panels and printing are rendered once for the screen's pixel density and kept. */
    struct Content : public juce::Component, private juce::Timer
    {
        Content();
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;

        float logoGlow = 1.0f;          // the badge is backlit from the B+, so it browns out too
        juce::Rectangle<int> logoArea;  // the badge and its halo

    private:
        void render (float pixelsPerUnit);
        void timerCallback() override;

        juce::Path letters;                    // the badge lettering, in design units
        juce::Image tolex, plate, strip;       // textures, generated once at twice the design size
        juce::Image background, halo, badge;   // rendered at 'renderedScale' pixels per design unit
        float renderedScale = 0.0f;
        bool renderNow = false;
    };

    BrownoutProcessor& proc;
    brn::ui::BrownoutLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    Content content;

    // Control strip
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::ComboBox presetBox;
    brn::ui::Toggle hq, bypass;

    // Through the back of the chassis
    brn::ui::ValveBay bay;
    brn::ui::BPlusMeter bplus;

    // Faceplate
    brn::ui::ChannelSelector channel;
    brn::ui::ToggleSwitch bright, tight, rectifier, standby;
    brn::ui::RotarySelector valves;
    brn::ui::Knob inTrim, gain, bass, mid, treble, presence, depth, master, bias, outGain;
    brn::ui::LedMeter inMeter, outMeter;
    brn::ui::JewelLamp pilot;

    bool constructed = false;
    int lastProgram = -1, lastChannel = -1;
    float supplyShown = 1.0f, logoTarget = 1.0f;
    juce::Random flicker;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrownoutEditor)
};
