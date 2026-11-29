#include "LookAndFeel.h"
#include "Hardware.h"

namespace brn::ui
{
juce::Colour colours::channel (int index)
{
    static const juce::Colour c[] = { juce::Colour (0xff8fd3ff),    // Clean: cool blue
                                      juce::Colour (0xffffd36a),    // Chime: gold
                                      juce::Colour (0xffff9a3c),    // Crunch: amber
                                      juce::Colour (0xffff4a3a) };  // Lead: red
    return c[juce::jlimit (0, 3, index)];
}

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

BrownoutLookAndFeel::BrownoutLookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, tolex);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::Slider::textBoxTextColourId, creamDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, amber.withAlpha (0.35f));
    setColour (juce::Slider::rotarySliderFillColourId, amber);
    setColour (juce::Slider::rotarySliderOutlineColourId, track);
    setColour (juce::ComboBox::backgroundColourId, chassis);
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::arrowColourId, creamDim);
    setColour (juce::PopupMenu::backgroundColourId, plate.darker (0.4f));
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, cream);
    setColour (juce::TextButton::buttonColourId, plateHi);
    setColour (juce::TextButton::buttonOnColourId, amber);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, ink);
    setColour (juce::TextEditor::backgroundColourId, chassis);
    setColour (juce::TextEditor::textColourId, cream);
    setColour (juce::TextEditor::highlightColourId, amber.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, amber);
    setColour (juce::TooltipWindow::backgroundColourId, plate.darker (0.5f));
    setColour (juce::TooltipWindow::textColourId, cream);
    setColour (juce::TooltipWindow::outlineColourId, piping.withAlpha (0.6f));
}

void BrownoutLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float R = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = s.isEnabled();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // The scale is screen-printed on the faceplate: 0 to 10 round the dial, ticks for the trims.
    g.setColour (colours::cream.withAlpha (enabled ? 0.88f : 0.35f));
    if (! bipolar)
    {
        g.setFont (font (juce::jlimit (7.5f, 11.5f, R * 0.2f), true));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            g.drawText (juce::String (i), juce::Rectangle<float> (R * 0.4f, R * 0.25f).withCentre (hw::polar (c, a, R * 0.87f)),
                        juce::Justification::centred, false);
        }
    }
    else
    {
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            const bool major = i == 0 || i == 5 || i == 10;
            g.drawLine ({ hw::polar (c, a, R * (major ? 0.8f : 0.85f)), hw::polar (c, a, R * 0.96f) }, major ? 1.6f : 1.0f);
        }
        g.setFont (font (juce::jlimit (7.5f, 11.0f, R * 0.24f), true));
        g.drawText ("-", juce::Rectangle<float> (R * 0.3f, R * 0.3f).withCentre (hw::polar (c, startAngle - 0.32f, R * 0.9f)), juce::Justification::centred, false);
        g.drawText ("+", juce::Rectangle<float> (R * 0.3f, R * 0.3f).withCentre (hw::polar (c, endAngle + 0.32f, R * 0.9f)), juce::Justification::centred, false);
    }

    hw::ampKnob (g, c, R * 0.62f, angle, enabled, s.isMouseOverOrDragging());
}

void BrownoutLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                                bool highlighted, bool down)
{
    hw::buttonCap (g, b.getLocalBounds().toFloat().reduced (1.0f), b.findColour (juce::TextButton::buttonOnColourId),
                   b.getToggleState(), down, highlighted);
}

void BrownoutLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (5.0f).translated (0.0f, down ? 1.0f : 0.0f);
    const bool on = b.getToggleState();
    const auto ink = on ? colours::ink.withAlpha (0.85f) : colours::cream.withAlpha (b.isEnabled() ? 0.85f : 0.4f);
    const auto text = b.getButtonText();

    if (text == "<" || text == ">")   // step buttons get a printed arrow
    {
        const auto c = r.getCentre();
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.32f, d = text == "<" ? -1.0f : 1.0f;
        juce::Path arrow;
        arrow.addTriangle (c.x + d * s * 0.8f, c.y, c.x - d * s * 0.6f, c.y - s, c.x - d * s * 0.6f, c.y + s);
        g.setColour (ink);
        g.fillPath (arrow);
        return;
    }

    g.setFont (getTextButtonFont (b, b.getHeight()).withExtraKerningFactor (0.08f));
    g.setColour (ink);
    g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1);
}

juce::Font BrownoutLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (juce::jmin (12.0f, (float) h * 0.46f), true);
}

void BrownoutLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    // A vacuum fluorescent display behind smoked glass, set into a black bezel.
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    juce::Path frame;
    frame.addRoundedRectangle (r.reduced (0.5f), 4.0f);
    juce::ColourGradient bezel (juce::Colour (0xff57524d), 0.0f, 0.0f, juce::Colour (0xff0a0908), 0.0f, (float) h, false);
    g.setGradientFill (bezel);
    g.fillPath (frame);

    const auto glass = r.reduced (3.0f);
    juce::ColourGradient tint (juce::Colour (0xff1d1207), 0.0f, glass.getY(), juce::Colour (0xff070402), 0.0f, glass.getBottom(), false);
    g.setGradientFill (tint);
    g.fillRoundedRectangle (glass, 2.5f);

    g.setColour (juce::Colours::black.withAlpha (0.22f));   // the display's grid
    for (float yy = glass.getY() + 1.0f; yy < glass.getBottom(); yy += 2.0f)
        g.drawHorizontalLine ((int) yy, glass.getX(), glass.getRight());

    juce::Path arrow;
    const float ax = (float) w - 15.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.0f);
    g.setColour (colours::amber.withAlpha (0.25f));
    g.strokePath (arrow, juce::PathStrokeType (2.5f));
    g.setColour (juce::Colour (0xffffc46b));
    g.fillPath (arrow);

    // Reflection on the glass
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.09f), 0.0f, glass.getY(), juce::Colours::white.withAlpha (0.0f), 0.0f, glass.getCentreY(), false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.5f), 2.5f);
}

void BrownoutLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    // The preset name glows on the display.
    if (dynamic_cast<juce::ComboBox*> (label.getParentComponent()) != nullptr && ! label.isBeingEdited())
    {
        const auto text = label.getText().toUpperCase();
        const auto area = label.getLocalBounds().toFloat();
        g.setFont (font (juce::jmin (14.5f, area.getHeight() * 0.6f), true).withExtraKerningFactor (0.1f));
        g.setColour (colours::amber.withAlpha (0.16f));
        for (auto d : { juce::Point<float> (-1.0f, 0.0f), juce::Point<float> (1.0f, 0.0f), juce::Point<float> (0.0f, -1.0f), juce::Point<float> (0.0f, 1.0f) })
            g.drawText (text, area.translated (d.x, d.y), label.getJustificationType(), true);
        g.setColour (juce::Colour (0xffffc46b));
        g.drawText (text, area, label.getJustificationType(), true);
        return;
    }
    LookAndFeel_V4::drawLabel (g, label);
}

juce::Font BrownoutLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font (juce::jmin (14.0f, (float) box.getHeight() * 0.55f), true);
}

void BrownoutLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (10, 3, box.getWidth() - 34, box.getHeight() - 6);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font BrownoutLookAndFeel::getPopupMenuFont()
{
    return font (14.0f);
}

juce::Font BrownoutLookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Label* BrownoutLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.5f));
    l->setColour (juce::Label::textColourId, colours::creamDim);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineWhenEditingColourId, colours::outline);
    l->setColour (juce::TextEditor::backgroundColourId, colours::chassis);
    return l;
}

juce::Slider::SliderLayout BrownoutLookAndFeel::getSliderLayout (juce::Slider& s)
{
    auto layout = LookAndFeel_V4::getSliderLayout (s);
    if (s.getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag && s.getTextBoxPosition() == juce::Slider::TextBoxBelow)
    {
        auto r = s.getLocalBounds();
        layout.textBoxBounds = r.removeFromBottom (16);
        layout.sliderBounds = r;
    }
    return layout;
}
void BrownoutLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
{
    // Three short grooves pressed into the vinyl.
    const bool active = isMouseOver || isMouseDragging;
    const float s = (float) juce::jmin (w, h), fw = (float) w, fh = (float) h;
    for (float k : { 0.3f, 0.6f, 0.9f })
    {
        g.setColour (juce::Colours::black.withAlpha (active ? 0.65f : 0.45f));
        g.drawLine (fw - s * k, fh, fw, fh - s * k, 1.3f);
        g.setColour (colours::piping.withAlpha (active ? 0.4f : 0.2f));
        g.drawLine (fw - s * k + 1.2f, fh, fw, fh - s * k + 1.2f, 0.8f);
    }
}

} // namespace brn::ui
