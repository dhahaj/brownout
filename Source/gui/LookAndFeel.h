#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace brn::ui
{
/** Brownout palette: brown tolex, a chocolate faceplate with gold piping, cream knobs and
    the orange glow of hot valves. */
namespace colours
{
    const juce::Colour tolex     { 0xff1c1410 };
    const juce::Colour tolexHi   { 0xff2b2019 };
    const juce::Colour plate     { 0xff3b2a1d };
    const juce::Colour plateHi   { 0xff524029 };
    const juce::Colour piping    { 0xffc8a468 };
    const juce::Colour cream     { 0xfff2e4c6 };
    const juce::Colour creamDim  { 0xffb8a07a };
    const juce::Colour ink       { 0xff16100b };
    const juce::Colour chassis   { 0xff0d0a08 };
    const juce::Colour outline   { 0xff5c4632 };
    const juce::Colour track     { 0xff2a2018 };
    const juce::Colour amber     { 0xffffb347 };
    const juce::Colour glow      { 0xffff8a2a };
    const juce::Colour hot       { 0xffff3d2a };
    const juce::Colour meterLow  { 0xff8fd16a };
    const juce::Colour meterMid  { 0xffe8c75a };
    const juce::Colour meterHigh { 0xffff5a4a };

    /** One lamp colour per channel. */
    juce::Colour channel (int index);
}

juce::Font font (float height, bool bold = false);

class BrownoutLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BrownoutLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    void drawLabel (juce::Graphics&, juce::Label&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;
};
} // namespace brn::ui
